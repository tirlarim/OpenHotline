#include "CreationCode.hpp"

#include <algorithm>
#include <ranges>

namespace openhotline::gmx {
namespace {

std::string_view trim(std::string_view value) {
  constexpr std::string_view whitespace = " \t\r\n";
  const auto first = value.find_first_not_of(whitespace);
  if (first == value.npos) return {};
  return value.substr(first, value.find_last_not_of(whitespace) - first + 1);
}

}

bool identifier(std::string_view value) {
  constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
  constexpr std::string_view digits = "0123456789";
  return !value.empty() && letters.contains(value.front()) &&
         std::ranges::all_of(value, [&](char c) { return letters.contains(c) || digits.contains(c); });
}

Assignments creationAssignments(std::string_view code, std::string_view* rest) {
  Assignments values;
  if (rest) *rest = {};
  for (auto line : code | std::views::split('\n')) {
    auto statement = trim(std::string_view(line.begin(), line.end()));
    statement = trim(statement.substr(0, statement.find("//")));
    if (statement.ends_with(';')) statement = trim(statement.substr(0, statement.size() - 1));
    if (statement.empty()) continue;
    const auto equal = statement.find('=');
    const auto key = trim(statement.substr(0, equal));
    if (equal == statement.npos || !identifier(key) || statement.find_first_of(";{}") != statement.npos) {
      if (rest) *rest = code.substr(static_cast<usize>(line.begin() - code.begin()));
      break;
    }
    values[key] = trim(statement.substr(equal + 1));
  }
  return values;
}

std::string_view assigned(const Assignments& values, std::string_view key) {
  const auto found = values.find(key);
  return found == values.end() ? std::string_view{} : found->second;
}

f32 scalar(const Assignments& values, std::string_view key, f32 fallback) {
  const auto value = assigned(values, key);
  const auto slash = value.find('/');
  if (slash == value.npos) return literal(value, fallback);
  const auto divisor = literal(trim(value.substr(slash + 1)), 0.0F);
  if (divisor == 0) return fallback;
  const auto quotient = literal(trim(value.substr(0, slash)), fallback * divisor) / divisor;
  return std::isfinite(quotient) ? quotient : fallback;
}

std::optional<f32> middleOfRandom(const Assignments& values, std::string_view key) {
  const auto value = assigned(values, key);
  constexpr std::string_view random = "random(";
  const auto call = value.find(random);
  if (call == value.npos || !value.ends_with(')')) return std::nullopt;
  const auto range = literal(trim(value.substr(call + random.size(), value.size() - call - random.size() - 1)), 0.0F);
  const auto plus = value.find('+');
  return (plus < call ? literal(trim(value.substr(0, plus)), 0.0F) : 0.0F) + range * 0.5F;
}

}
