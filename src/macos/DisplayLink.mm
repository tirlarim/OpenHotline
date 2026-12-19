#include "DisplayLink.hpp"

#include "errors/RuntimeError.hpp"

#import <QuartzCore/QuartzCore.h>

@interface OpenHotlineRefreshTarget : NSObject
@end

@implementation OpenHotlineRefreshTarget {
  std::shared_ptr<bool> _refreshed;
}

- (instancetype)initWithFlag:(std::shared_ptr<bool>)refreshed {
  if ((self = [super init])) _refreshed = std::move(refreshed);
  return self;
}

- (void)refresh:(CADisplayLink*)link {
  *_refreshed = true;
}

@end

namespace openhotline {

DisplayLink::DisplayLink(NSView* view) {
  auto* target = [[OpenHotlineRefreshTarget alloc] initWithFlag:refreshed_];
  link_ = [view displayLinkWithTarget:target selector:@selector(refresh:)];
  if (!link_) throw RuntimeError("Could not create a display link");
  [link_ addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

DisplayLink::~DisplayLink() {
  [link_ invalidate];
}

}
