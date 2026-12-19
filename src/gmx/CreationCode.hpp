#pragma once

#include <types/types.h>

#include <charconv>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace openhotline::gmx {

// Literal assignments from an instance's GML creation code. The views point into that code.
using Assignments = std::map<std::string_view, std::string_view, std::less<>>;

bool identifier(std::string_view value);

// Reads the leading assignments and stops where the code needs a GML runtime.
// The optional result is the code from that point, or nothing after the end of the code.
Assignments creationAssignments(std::string_view code, std::string_view* rest = nullptr);
std::string_view assigned(const Assignments& values, std::string_view key);

template<typename T>
std::optional<T> parseLiteral(std::string_view value) {
  if (value.empty()) return std::nullopt;
  T result{};
  const auto* const end = value.data() + value.size();
  const auto parsed = std::from_chars(value.data(), end, result);
  if (parsed.ec != std::errc{} || parsed.ptr != end) return std::nullopt;
  if constexpr (std::is_floating_point_v<T>) {
    if (!std::isfinite(result)) return std::nullopt;
  }
  return result;
}

template<typename T>
T literal(std::string_view value, T fallback) {
  return parseLiteral<T>(value).value_or(fallback);
}

// Reads a number or a quotient of two numbers, such as "168/16".
f32 scalar(const Assignments& values, std::string_view key, f32 fallback);

// Reads the middle of a random range, such as "170+random(20)". Scenery then looks the same on every visit.
std::optional<f32> middleOfRandom(const Assignments& values, std::string_view key);

}
