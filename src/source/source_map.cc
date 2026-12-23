#include <algorithm>
#include <array>
#include <lbx/source_map.h>

#include "json.h"

namespace lbx {
  namespace {
    void project(ByteRange query, ByteRange from, ByteRange to, std::vector<ByteRange>& result) {
      auto first = std::max(query.begin, from.begin);
      auto last = std::min(query.end, from.end);
      if (first >= last) {
        return;
      }
      if (from.end - from.begin == to.end - to.begin) {
        result.push_back({to.begin + (first - from.begin), to.begin + (last - from.begin)});
      } else {
        result.push_back(to);
      }
    }

    std::string span(ByteRange range) {
      return "[" + std::to_string(range.begin) + "," + std::to_string(range.end) + "]";
    }
  }  // namespace

  std::vector<ByteRange> SourceMap::toGenerated(ByteRange original) const {
    std::vector<ByteRange> result;
    for (const auto& s : segments) {
      if (s.original) {
        project(original, *s.original, s.generated, result);
      }
    }
    return result;
  }

  std::vector<ByteRange> SourceMap::toGenerated(std::size_t offset) const {
    return toGenerated({offset, offset + 1});
  }

  std::vector<ByteRange> SourceMap::toOriginal(ByteRange generated) const {
    std::vector<ByteRange> result;
    for (const auto& s : segments) {
      if (s.generated.begin >= generated.end) {
        break;
      }
      if (s.original) {
        project(generated, s.generated, *s.original, result);
      }
    }
    return result;
  }

  std::optional<ByteRange> SourceMap::toOriginal(std::size_t offset) const {
    auto ranges = toOriginal({offset, offset + 1});
    if (ranges.empty()) {
      return std::nullopt;
    }
    return ranges.front();
  }

  std::string SourceMap::json(std::string_view path) const {
    constexpr std::array kinds{"cpp",
      "expression",
      "component",
      "attribute",
      "value",
      "text",
      "punctuation",
      "synthetic"};
    std::string result =
      "{\"version\":1,\"source\":" + detail::jsonString(path) + ",\"segments\":[";
    for (const auto& s : segments) {
      if (&s != &segments.front()) {
        result += ',';
      }
      result += "{\"kind\":" + detail::jsonString(kinds.at(static_cast<std::size_t>(s.kind)))
        + ",\"generated\":" + span(s.generated)
        + ",\"original\":" + (s.original ? span(*s.original) : "null") + "}";
    }
    return result + "]}";
  }
}  // namespace lbx
