#pragma once
#include <lbx/ast.h>
#include <set>
#include <string_view>

namespace lbx::detail {
  bool richTextRoot(std::string_view name);
  bool inlineTag(std::string_view name);
  bool documentFactory(std::string_view name, std::string_view base);
  bool methodAttribute(Profile profile, std::string_view name);
  void validateLadybyte(const Node& element, const std::set<std::string>& seen);
}  // namespace lbx::detail
