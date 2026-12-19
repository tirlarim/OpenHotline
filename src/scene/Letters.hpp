#pragma once

#include <types/types.h>

#include <array>
#include <bitset>
#include <string_view>

namespace openhotline {

// Sixteen letters are hidden in the chapters. They are numbered by their places in the secret sentence.
inline constexpr usize letterCount = 16;
using FoundLetters = std::bitset<letterCount>;

// scrGetTokenLetter, with the quotes of the message that shows a new letter.
constexpr std::string_view letterMessage(usize letter) {
  constexpr std::array<std::string_view, letterCount> messages{
      "\"I\"", "\"W\"", "\"A\"", "\"S\"", "\"B\"", "\"O\"", "\"R\"", "\"N\"",
      "\"I\"", "\"N\"", "\"T\"", "\"H\"", "\"E\"", "\"U\"", "\"S\"", "\"A\""};
  return messages.at(letter);
}

}
