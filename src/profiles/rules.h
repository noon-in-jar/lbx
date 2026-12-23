#pragma once
#include <lbx/ast.h>
#include <set>
#include <string_view>

namespace lbx::detail {
  bool methodAttribute(Profile profile, std::string_view name);
  void validateLadybyte(const Node& element, const std::set<std::string>& seen);
}  // namespace lbx::detail
