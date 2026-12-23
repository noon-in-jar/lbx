#include <stdexcept>

#include "generator.h"

namespace lbx {
  using detail::Generator;
  using detail::quote;

  void Generator::emit(const Node& n, bool menuChild) {
    locate(n.range.begin.line);
    switch (n.kind) {
      case Kind::unit:
      case Kind::expression:
        if (n.kind == Kind::expression) {
          ++expressionDepth;
          write("(");
        }
        for (auto& child : n.children) {
          emit(child);
        }
        if (n.kind == Kind::expression) {
          --expressionDepth;
          write(")");
        }
        break;
      case Kind::element:
      case Kind::fragment:
        // Removing '<' must not join a keyword to a factory or ':' to a global qualifier.
        if (!out.empty() && (out.back() == ':' || (out.back() >= 'a' && out.back() <= 'z'))) {
          write(" ");
        }
        if (profile == Profile::core) {
          coreElement(n);
        } else {
          ladybyteElement(n, menuChild);
        }
        break;
      case Kind::string:
      case Kind::text:
        literal(n);
        break;
      case Kind::style:
      case Kind::scopedStyle:
      case Kind::comment:
        break;
      case Kind::error:
        throw std::invalid_argument("cannot generate from a recovered syntax tree");
      case Kind::attribute:
        emit(n.children.front());
        break;
      case Kind::boolean:
        write(n.value, MappingKind::value, ByteRange{n.range.begin.offset, n.range.end.offset});
        break;
      default:
        if (n.kind == Kind::directive && n.value.starts_with("\n#error")) {
          write(n.value);
        } else {
          write(n.value,
            expressionDepth ? MappingKind::expression : MappingKind::cpp,
            ByteRange{n.range.begin.offset, n.range.end.offset});
        }
    }
    locate(n.range.end.line);
  }

  static std::string render(const Node& unit, std::string_view filename, SourceMap* map) {
    Generator g;
    g.map = map;
    g.profile = unit.profile;
    if (!filename.empty()) {
      g.file = quote(filename);
      g.write("#line 1 " + g.file + "\n");
      g.line = 1;
    }
    g.emit(unit);
    return g.out;
  }

  GeneratedSource generateMapped(const Node& unit, const GenerationOptions& options) {
    GeneratedSource result;
    result.code = render(unit,
      options.lineDirectives ? std::string_view(options.filename) : std::string_view{},
      &result.map);
    return result;
  }

  std::string generate(const Node& unit, std::string_view filename) {
    return render(unit, filename, nullptr);
  }
}  // namespace lbx
