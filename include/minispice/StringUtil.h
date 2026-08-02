/// \file StringUtil.h
/// \brief Small string helpers shared by the parser and the result reporting.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>

namespace minispice {

/// Returns a lowercased copy of `s` using the C locale.
///
/// SPICE is case-insensitive throughout: node names, device names and keywords.
/// Rather than lowercase in three places and drift apart, everything funnels
/// through here. The `unsigned char` cast is required - passing a negative
/// char to std::tolower is undefined behaviour, and it bites on any input with
/// bytes above 0x7F.
inline std::string toLowerCopy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return s;
}

}  // namespace minispice
