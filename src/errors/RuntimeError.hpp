#pragma once

#include <backtrace/errors/TracedBaseError.hpp>

#include <string>
#include <utility>

namespace openhotline {

// The project's error type. It records a stack trace, which main() logs.
class RuntimeError final : public tlr::TracedBaseError {
public:
  // Use this overload for an existing message from another API.
  explicit RuntimeError(const std::string& message) : TracedBaseError(message) {}

  // Build messages with a format string and separate arguments instead of string concatenation.
  // Example: throw RuntimeError("Missing GMX sprite: {}", name);
  template<typename... Args>
    requires(sizeof...(Args) > 0)
  explicit RuntimeError(fmt::format_string<Args...> format, Args&&... args)
      : TracedBaseError(fmt::format(format, std::forward<Args>(args)...)) {}
};

}
