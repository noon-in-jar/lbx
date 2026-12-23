#pragma once
#include <lbx/ast.h>
#include <string_view>

namespace lbx {
  /// Stable token category, half-open range and owned source spelling.
  struct Token {
      std::string kind;
      Range range;
      std::string spelling;
  };

  std::vector<Token> tokenize(std::string_view source, const Node& unit);
  /// Print markup tokens with original spelling, keeping native regions opaque.
  /// Pass the same source used to parse the unit.
  std::string dumpTokens(std::string_view source, const Node& unit);
}  // namespace lbx
