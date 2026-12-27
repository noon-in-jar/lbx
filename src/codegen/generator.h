#pragma once
#include <lbx/codegen.h>

#include "quote.h"

namespace lbx::detail {

  struct Generator {
      std::string out;
      std::string file;
      std::size_t line = 1;
      Profile profile = Profile::core;
      bool inScope = false;

      SourceMap* map = nullptr;
      unsigned expressionDepth = 0;
      void write(std::string_view code,
        MappingKind kind = MappingKind::synthetic,
        std::optional<ByteRange> original = {});
      void literal(const Node& n);
      void component(const Node& n, bool props = false);
      void attribute(const Node& n, std::string_view spelling);
      void locate(std::size_t target);
      void emit(const Node& n, bool menuChild = false);
      void properties(const Node& n, const std::vector<const Node*>& props, bool& comma);
      void coreElement(const Node& n);
      void ladybyteElement(const Node& n, bool menuChild);
      void element(const Node& n, bool menuChild);
      void richChild(const Node& n);
  };
}  // namespace lbx::detail
