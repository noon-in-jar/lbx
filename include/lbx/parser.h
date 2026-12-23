#pragma once
#include <lbx/ast.h>
#include <lbx/diagnostic.h>
#include <string_view>
#include <vector>

namespace lbx {
  /// Parse one file without expanding macros. Optionally defer conditional errors to native
  /// preprocessing.
  Node
  parse(std::string_view source, bool deferConditional = false, Profile profile = Profile::core);

  struct ParseResult {
      Node unit;
      std::vector<Diagnostic> diagnostics;
  };

  /// Recover at logical lines. Error nodes preserve rejected input for tooling.
  ParseResult parseTolerant(std::string_view source, Profile profile = Profile::core);
  /// Check all branches, recovering at line boundaries after malformed markup.
  std::vector<Diagnostic> checkSyntax(std::string_view source, Profile profile = Profile::core);
}  // namespace lbx
