#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace lbx {
  /// One-based line and column in the input file.
  struct Location {
      std::size_t offset, line, column;
  };

  /// Half-open source span.
  struct Range {
      Location begin, end;
  };

  /// Zero-based line and UTF-16 code-unit column. CRLF is a single line break.
  struct EditorPosition {
      std::size_t line, character;
  };

  class SourceFile {
      std::string path_, text_;
      std::vector<std::size_t> lines_{0};

    public:
      SourceFile(std::string path, std::string text);

      const std::string& path() const {
        return path_;
      }

      const std::string& text() const {
        return text_;
      }

      Location location(std::size_t offset) const;
      EditorPosition utf16(std::size_t offset) const;
      std::size_t offset(EditorPosition position) const;
  };
}  // namespace lbx
