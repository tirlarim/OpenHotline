#include "GpuGate.hpp"
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <unistd.h>
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>

namespace oh {
namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

struct Thread {
  // Microseconds that it has run in the kernel and in the code of the program.
  i64 inKernel = 0;
  i64 outside = 0;
  // Nobody can wake it, so it waits for a lock of the kernel.
  bool held = false;
  // It runs, or it waits for a core.
  bool wantsToRun = false;
};
using Look = std::unordered_map<u64, Thread>;

Look lookAtOthers() {
  Look look;
  thread_act_array_t threads = nullptr;
  mach_msg_type_number_t count = 0;
  if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS) return look;
  const thread_t own = mach_thread_self();
  for (mach_msg_type_number_t index = 0; index < count; ++index) {
    thread_extended_info facts{};
    thread_identifier_info name{};
    mach_msg_type_number_t factsSize = THREAD_EXTENDED_INFO_COUNT;
    mach_msg_type_number_t nameSize = THREAD_IDENTIFIER_INFO_COUNT;
    if (threads[index] != own &&
        thread_info(threads[index], THREAD_EXTENDED_INFO, reinterpret_cast<thread_info_t>(&facts), &factsSize) == KERN_SUCCESS &&
        thread_info(threads[index], THREAD_IDENTIFIER_INFO, reinterpret_cast<thread_info_t>(&name), &nameSize) == KERN_SUCCESS) {
      look[name.thread_id] = {.inKernel = static_cast<i64>(facts.pth_system_time / 1'000),
                              .outside = static_cast<i64>(facts.pth_user_time / 1'000),
                              .held = facts.pth_run_state == TH_STATE_UNINTERRUPTIBLE,
                              .wantsToRun = facts.pth_run_state == TH_STATE_RUNNING};
    }
    mach_port_deallocate(mach_task_self(), threads[index]);
  }
  mach_port_deallocate(mach_task_self(), own);
  vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(threads), count * sizeof(thread_t));
  return look;
}

// Whoever ends the program takes the gate and never gives it back, so nothing new reaches the GPU.
std::timed_mutex gate;
// Submissions without an answer of the GPU.
std::atomic<i32> underWay = 0;

void leaveTheDriver() {
  static std::atomic<bool> left = false;
  if (left.exchange(true)) return;
  static_cast<void>(gate.try_lock_for(5s));
  for (i32 tries = 0; tries < 5'000 && underWay > 0; ++tries) std::this_thread::sleep_for(1ms);
  static_cast<void>(waitUntilOthersLeftTheKernel(5s));
}

// Covers every end except for a crash and SIGKILL.
void endInOrder() {
  static std::once_flag once;
  std::call_once(once, [] {
    std::atexit(leaveTheDriver);
    for (const i32 number : {SIGTERM, SIGINT, SIGHUP}) {
      struct sigaction now{};
      // SDL turns the first two into the event that closes the window.
      if (sigaction(number, nullptr, &now) != 0 || (now.sa_flags & SA_SIGINFO) != 0 || now.sa_handler != SIG_DFL) continue;
      std::signal(number, SIG_IGN);
      // A signal handler must not wait for a lock, so a queue takes the signal.
      const dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, static_cast<uintptr_t>(number), 0,
                                                              dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0));
      static NSMutableArray* const kept = [NSMutableArray new];
      [kept addObject:source];
      dispatch_source_set_event_handler(source, ^{
        leaveTheDriver();
        _exit(128 + number);
      });
      dispatch_resume(source);
    }
  });
}

// The caller holds the gate.
void commit(id<MTL4CommandQueue> queue, id<MTL4CommandBuffer> commands, MTL4CommitFeedbackHandler feedback) {
  auto* options = [MTL4CommitOptions new];
  [options addFeedbackHandler:^(id<MTL4CommitFeedback> result) {
    if (feedback) feedback(result);
    --underWay;
  }];
  ++underWay;
  id<MTL4CommandBuffer> list[] = {commands};
  [queue commit:list count:1 options:options];
}

}

id<MTLDevice> openDevice() {
  endInOrder();
  return MTLCreateSystemDefaultDevice();
}

void keepResident(id<MTL4CommandQueue> queue, id<MTLResidencySet> residency) {
  const std::scoped_lock open(gate);
  [queue addResidencySet:residency];
}

void submit(id<MTL4CommandQueue> queue, id<MTL4CommandBuffer> commands, id<MTLSharedEvent> finished, u64 value, id<MTLDrawable> drawable) {
  const std::scoped_lock open(gate);
  if (drawable) [queue waitForDrawable:drawable];
  commit(queue, commands, nil);
  if (drawable) {
    [queue signalDrawable:drawable];
    [drawable present];
  }
  [queue signalEvent:finished value:value];
}

void submit(id<MTL4CommandQueue> queue, id<MTL4CommandBuffer> commands, MTL4CommitFeedbackHandler feedback) {
  const std::scoped_lock open(gate);
  commit(queue, commands, feedback);
}

bool waitUntilOthersLeftTheKernel(std::chrono::milliseconds longest) {
  constexpr i32 quietLooks = 8;
  // Microseconds in the kernel between two looks. Page faults and the clock need less.
  constexpr i64 allowed = 400;
  const auto until = Clock::now() + longest;
  auto before = lookAtOthers();
  for (i32 quiet = 0; quiet < quietLooks;) {
    if (Clock::now() > until) return false;
    std::this_thread::sleep_for(4ms);
    auto now = lookAtOthers();
    bool busy = false;
    bool unknown = false;
    for (const auto& [name, thread] : now) {
      const auto found = before.find(name);
      const auto was = found == before.end() ? Thread{} : found->second;
      const auto inKernel = thread.inKernel - was.inKernel;
      busy |= thread.held || inKernel > allowed;
      // While all cores are taken, a thread can stand in the kernel for long, and its time there does not grow. Only a
      // thread that has computed in the meantime is outside for sure.
      unknown |= thread.wantsToRun && thread.outside - was.outside <= inKernel;
    }
    if (busy) quiet = 0;
    else if (!unknown) ++quiet;
    before = std::move(now);
  }
  return true;
}

}
