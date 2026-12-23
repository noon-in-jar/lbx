#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// Build-time Ladybyte XML translation. All offsets count bytes.
namespace ladybyte::lbx {
  enum class Profile { core, ladybyte };

  /// One-based line and column in the input file.
  struct Location {
      std::size_t offset, line, column;
  };

  /// Half-open source span.
  struct Range {
      Location begin, end;
  };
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
    scopedStyle
  };

  /// Owned syntax tree. Element values are qualified names. Attribute children hold the value.
  struct Node {
      Kind kind;
      Range range;
      std::string value;
      std::vector<Node> children;
      /// Runtime dependencies of a top-level markup expression.
      std::vector<std::string> globals, scoped;
      /// Translation profile of the parsed unit.
      Profile profile = Profile::core;
  };

  /// Syntax error thrown by parse. The caller supplies the input filename.
  struct Diagnostic {
      Range range;
      std::string message;
      /// Format with a source excerpt and underline.
      std::string format(std::string_view file, std::string_view source) const;
  };

  /// Parse one file without expanding macros. Optionally defer conditional errors to native
  /// preprocessing.
  Node parse(std::string_view source, bool deferConditional = false, Profile profile = Profile::core);
  /// Emit C++ from a parsed unit. An empty filename disables line directives.
  std::string generate(const Node& unit, std::string_view filename = {});
  /// Print syntax nodes with source positions.
  std::string dump(const Node& unit);
  /// Print markup tokens with original spelling, keeping native regions opaque.
  /// Pass the same source used to parse the unit.
  std::string dumpTokens(std::string_view source, const Node& unit);
  /// Check all branches, recovering at line boundaries after malformed markup.
  std::vector<Diagnostic> checkSyntax(std::string_view source, Profile profile = Profile::core);
  /// Collect local literal include dependencies recursively, in discovery order.
  /// @throws std::runtime_error for unreadable files or unresolved unconditional LBX includes.
  std::vector<std::filesystem::path> dependencies(const std::filesystem::path& input,
    const std::vector<std::filesystem::path>& directories, Profile profile = Profile::core);
}  // namespace ladybyte::lbx

/**
 * @page lbx_cmake Building Ladybyte XML sources
 *
 * @code{.cmake}
 * find_package(LadybyteLbx CONFIG REQUIRED)
 * add_executable(editor main.cc)
 * ladybyte_add_lbx_sources(editor editor.lbx include/panel.lbxh
 *     INCLUDE_DIRECTORIES include)
 * @endcode
 *
 * Call once per target after listing its ordinary sources. Paths
 * are relative to the current source directory. Headers form the public
 * lbx_headers file set. INTERFACE libraries may provide headers alone.
 * LBX_GENERATED_DIR names the target's build-tree include root.
 * The native compiler tracks transitive includes.
 * Set LADYBYTE_HOST_LBXC to an absolute host executable for cross builds.
 * The target links its UI libraries separately.
 */
