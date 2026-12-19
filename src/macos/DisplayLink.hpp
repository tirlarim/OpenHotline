#pragma once

#import <AppKit/AppKit.h>

#include <memory>
#include <utility>

namespace openhotline {

// Reports each refresh of the display that shows a view. It follows the view to another display
// and stays silent while the view is hidden. Callbacks arrive while SDL pumps events.
class DisplayLink {
public:
  explicit DisplayLink(NSView* view);
  ~DisplayLink();
  DisplayLink(const DisplayLink&) = delete;
  DisplayLink& operator=(const DisplayLink&) = delete;

  // Returns true once for one or more refreshes since the last call.
  bool takeRefresh() { return std::exchange(*refreshed_, false); }

private:
  std::shared_ptr<bool> refreshed_ = std::make_shared<bool>(false);
  CADisplayLink* link_;
};

}
