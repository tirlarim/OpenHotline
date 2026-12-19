#include "DisplayLink.hpp"

#include "errors/RuntimeError.hpp"

#import <QuartzCore/QuartzCore.h>

@interface OpenHotlineRefreshTarget : NSObject
@end

@implementation OpenHotlineRefreshTarget {
  std::shared_ptr<bool> _refreshed;
  __weak NSView* _view;
  CFTimeInterval _reported;
}

- (instancetype)initWithFlag:(std::shared_ptr<bool>)refreshed view:(NSView*)view {
  if ((self = [super init])) {
    _refreshed = std::move(refreshed);
    _view = view;
  }
  return self;
}

- (void)refresh:(CADisplayLink*)link {
  // The link also runs at full speed behind other windows. Nobody sees those frames, but a capture of the
  // window should still show the game as it is now.
  constexpr CFTimeInterval coveredInterval = 0.1;
  const bool visible = (_view.window.occlusionState & NSWindowOcclusionStateVisible) != 0;
  if (!visible && link.timestamp - _reported < coveredInterval) return;
  _reported = link.timestamp;
  *_refreshed = true;
  CFRunLoopStop(CFRunLoopGetMain());
}

@end

namespace openhotline {

DisplayLink::DisplayLink(NSView* view) {
  auto* target = [[OpenHotlineRefreshTarget alloc] initWithFlag:refreshed_ view:view];
  link_ = [view displayLinkWithTarget:target selector:@selector(refresh:)];
  if (!link_) throw RuntimeError("Could not create a display link");
  [link_ addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

DisplayLink::~DisplayLink() {
  [link_ invalidate];
}

void DisplayLink::wait(f64 seconds) const {
  if (!*refreshed_) CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, true);
}

}
