#include <algorithm>

#include "generator.h"

namespace lbx::detail {
  void
  Generator::write(std::string_view code, MappingKind kind, std::optional<ByteRange> original) {
    if (code.empty()) {
      return;
    }
    if (map) {
      if (kind == MappingKind::synthetic
        && code.find_first_not_of("(),.{} =") == std::string_view::npos) {
        kind = MappingKind::punctuation;
      }
      map->segments.push_back({{out.size(), out.size() + code.size()}, original, kind});
    }
    out += code;
    line += std::ranges::count(code, '\n');
  }

  void Generator::locate(std::size_t target) {
    if (file.empty() || target == line) {
      return;
    }
    if (target > line && target - line < 4) {
      write(std::string(target - line, '\n'));
    } else {
      write("\n#line " + std::to_string(target) + " " + file + "\n");
    }
    line = target;
  }

  void Generator::component(const Node& n, bool props) {
    if (n.kind == Kind::fragment) {
      write("Fragment");
      return;
    }
    const auto begin = n.range.begin.offset + 1;
    std::string_view name = n.value;
    const auto split = props ? std::min(name.size(), name.find('<')) : name.size();
    write(name.substr(0, split), MappingKind::component, ByteRange{begin, begin + split});
    if (props) {
      write("Props");
    }
    write(name.substr(split),
      MappingKind::component,
      ByteRange{begin + split, begin + name.size()});
  }

  void Generator::attribute(const Node& n, std::string_view spelling) {
    auto begin = n.range.begin.offset;
    write(spelling, MappingKind::attribute, ByteRange{begin, begin + n.value.size()});
  }

  // Emit unchanged runs together. A decoded entity or collapsed run retains its entire source span.
  void Generator::literal(const Node& n) {
    auto kind = n.kind == Kind::text ? MappingKind::text : MappingKind::value;
    auto offset = n.range.begin.offset + (n.kind == Kind::string);
    auto edit = n.edits.begin();
    std::string_view text = n.value;
    write("\"", MappingKind::punctuation);
    for (std::size_t i = 0; i < text.size();) {
      auto limit = edit == n.edits.end() ? text.size() : edit->index;
      if (i < limit) {
        auto count = std::min(limit - i, text.substr(i, limit - i).find_first_of("\r\n\"\\"));
        if (count) {
          write(text.substr(i, count), kind, ByteRange{offset, offset + count});
          i += count;
          offset += count;
          continue;
        }
      }
      auto end = offset + 1;
      if (edit != n.edits.end() && edit->index == i) {
        offset = edit->begin;
        end = edit->end;
        ++edit;
      }
      auto escaped = quote(text.substr(i++, 1));
      write(std::string_view(escaped).substr(1, escaped.size() - 2), kind, ByteRange{offset, end});
      offset = end;
    }
    write("\"", MappingKind::punctuation);
  }
}  // namespace lbx::detail
