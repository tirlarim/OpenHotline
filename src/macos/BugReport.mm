#include "BugReport.hpp"
#include "AboutWindow.hpp"
#include <types/types.h>
#include <logger/Logger.hpp>
#include <algorithm>
#include <array>
#include <sys/sysctl.h>

// Opens the form for the item of the app menu, which does not keep its target.
@interface OpenHotlineBugReportItemTarget : NSObject
- (void)reportBug:(id)sender;
@end

@implementation OpenHotlineBugReportItemTarget

- (void)reportBug:(id)sender {
  NSURL* page = oh::bugReportPage(oh::bugReportFacts());
  if (![NSWorkspace.sharedWorkspace openURL:page]) Logger::warning("Could not open {}", page.absoluteString.UTF8String);
}

@end

namespace oh {
namespace {

// A text that the kernel knows about this Mac. Always in English, unlike the names that NSProcessInfo gives.
NSString* kernelText(const char* name) {
  std::array<char, 256> text{};
  usize size = text.size() - 1;
  if (sysctlbyname(name, text.data(), &size, nullptr, 0) != 0) return @"unknown";
  return @(text.data());
}

}

BugReportFacts bugReportFacts() {
  const auto about = aboutFacts();
  return {
    .version = about.build > 0 ? [NSString stringWithFormat:@"%@ (build %d)", about.version, about.build] : about.version,
    .system = [NSString stringWithFormat:@"macOS %@ (%@)", kernelText("kern.osproductversion"), kernelText("kern.osversion")],
    .device = [NSString stringWithFormat:@"%@, %@", kernelText("hw.model"), kernelText("machdep.cpu.brand_string")],
  };
}

NSURL* bugReportPage(const BugReportFacts& facts) {
  auto* page = [NSURLComponents componentsWithString:[repositoryPage stringByAppendingString:@"/issues/new"]];
  // GitHub fills in the fields of the form by their id.
  page.queryItems = @[
    [NSURLQueryItem queryItemWithName:@"template" value:@"bug_report.yml"],
    [NSURLQueryItem queryItemWithName:@"version" value:facts.version],
    [NSURLQueryItem queryItemWithName:@"system" value:facts.system],
    [NSURLQueryItem queryItemWithName:@"device" value:facts.device],
  ];
  return page.URL;
}

void addBugReportItem(NSMenu* mainMenu) {
  static auto* target = [OpenHotlineBugReportItemTarget new];
  NSMenu* menu = mainMenu.itemArray.firstObject.submenu;
  auto* item = [[NSMenuItem alloc] initWithTitle:@"Report a Bug…" action:@selector(reportBug:) keyEquivalent:@""];
  item.target = target;
  [menu insertItem:item atIndex:std::min<NSInteger>(1, menu.numberOfItems)];
}

}
