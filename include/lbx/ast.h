#pragma once
#include <lbx/profile.h>
#include <lbx/source.h>
#include <string>
#include <vector>

namespace lbx {
  /// Preserved regions and LBX syntax categories.
  enum class Kind {
    unit,
    cpp,
    element,
    fragment,
    attribute,
    string,
    boolean,
    expression,
    text,
    comment,
    directive,
    style,
    scopedStyle,
    error
  };

  /// A decoded entity or whitespace run producing a single byte.
  struct TextEdit {
      std::size_t index, begin, end;
  };

  /// Owned syntax tree. Element values are qualified names. Attribute children hold the value.
  struct Node {
      Kind kind;
      Range range;
      std::string value;
      std::vector<Node> children{};
      /// Runtime dependencies of a top-level markup expression.
      std::vector<std::string> globals{}, scoped{};
      /// Translation profile of the parsed unit.
      Profile profile = Profile::core;
      std::vector<TextEdit> edits{};
      /// Contextual Ladybyte phrasing element (not a visual widget).
      bool inlineMarkup = false;
  };

  /// Print syntax nodes with source positions.
  std::string dump(const Node& unit);
}  // namespace lbx
