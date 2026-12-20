#pragma once

#include <CoreFoundation/CoreFoundation.h>

#include <memory>
#include <type_traits>

namespace oh {

// The types of Core Foundation and Core Graphics, such as CFURLRef, point to structs that Apple declares but never
// defines. This leaves out pointers to all other data, which CFRelease would take as well and then crash.
template<typename T>
concept CoreFoundationObject = std::is_pointer_v<T> && std::is_class_v<std::remove_pointer_t<T>> &&
                               !requires { sizeof(std::remove_pointer_t<T>); };

struct Release {
  template<CoreFoundationObject T>
  void operator()(T object) const { CFRelease(object); }
};

// Releases an object at the end of its scope.
template<CoreFoundationObject T>
using Reference = std::unique_ptr<std::remove_pointer_t<T>, Release>;

}
