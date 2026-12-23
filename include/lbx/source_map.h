#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lbx {
  struct ByteRange {
      std::size_t begin, end;
  };
  enum class MappingKind {
    cpp,
    expression,
    component,
    attribute,
    value,
    text,
    punctuation,
    synthetic
  };

  struct Mapping {
      ByteRange generated;
      std::optional<ByteRange> original;
      MappingKind kind;
  };

  struct SourceMap {
      std::vector<Mapping> segments;
      std::vector<ByteRange> toGenerated(ByteRange original) const;
      std::vector<ByteRange> toGenerated(std::size_t offset) const;
      std::vector<ByteRange> toOriginal(ByteRange generated) const;
      std::optional<ByteRange> toOriginal(std::size_t offset) const;
      std::string json(std::string_view path) const;
  };
}  // namespace lbx
