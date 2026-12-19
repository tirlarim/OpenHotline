#pragma once

#include <types/types.h>

#import <AppKit/AppKit.h>

#include <memory>
#include <utility>

namespace openhotline {

// Reports each refresh of the display that shows a view. It follows the view to another display.
// While other windows cover the view, it reports ten times per second. A minimized window has no refreshes.
// Callbacks arrive while SDL pumps events and during a wait.
class DisplayLink {
public:
  explicit DisplayLink(NSView* view);
  ~DisplayLink();
  DisplayLink(const DisplayLink&) = delete;
  DisplayLink& operator=(const DisplayLink&) = delete;

  // Returns true once for one or more refreshes since the last call.
  bool takeRefresh() { return std::exchange(*refreshed_, false); }
  // Sleeps until the next refresh, an input event or the end of the time. Returns at once after a refresh
  // that was not taken yet.
  void wait(f64 seconds) const;

private:
  std::shared_ptr<bool> refreshed_ = std::make_shared<bool>(false);
  CADisplayLink* link_;
};

}
