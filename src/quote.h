#pragma once
#include <string>
#include <string_view>

namespace lbx::detail {
  inline std::string quote(std::string_view text) {
    std::string out = "\"";
    for (char c : text) {
      switch (c) {
        case '\n':
          out += "\\n";
          break;
        case '\r':
          out += "\\r";
          break;
        case '"':
        case '\\':
          out += '\\';
          [[fallthrough]];
        default:
          out += c;
      }
    }
    return out + '"';
  }

}  // namespace lbx::detail
