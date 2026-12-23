#pragma once
#include <string>
#include <string_view>

namespace lbx::detail {
  inline std::string jsonString(std::string_view value) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value) {
      if (c < 32) {
        result += "\\u00";
        result += digits[c >> 4];
        result += digits[c & 15];
      } else {
        if (c == '\\' || c == '"') {
          result += '\\';
        }
        result += c;
      }
    }
    return result + '"';
  }
}  // namespace lbx::detail
