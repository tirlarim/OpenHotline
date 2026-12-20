#pragma once

#include <CoreFoundation/CoreFoundation.h>

#include <memory>
#include <type_traits>

namespace oh {

struct Release {
  void operator()(const void* object) const { CFRelease(object); }
};

// Releases an object of Core Foundation or Core Graphics at the end of its scope.
template<typename T>
using Reference = std::unique_ptr<std::remove_pointer_t<T>, Release>;

}
