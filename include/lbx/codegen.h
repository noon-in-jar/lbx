#pragma once
#include <lbx/ast.h>
#include <lbx/source_map.h>
#include <string_view>

namespace lbx {
  struct GenerationOptions {
      std::string filename;
      bool lineDirectives = true;
  };

  struct GeneratedSource {
      std::string code;
      SourceMap map;
  };

  GeneratedSource generateMapped(const Node& unit, const GenerationOptions& options = {});
  /// Emit C++ from a parsed unit. An empty filename disables line directives.
  std::string generate(const Node& unit, std::string_view filename = {});
}  // namespace lbx
