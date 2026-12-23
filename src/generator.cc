#include <algorithm>
#include <array>

#include "scanner.h"

namespace ladybyte::lbx {
  namespace {
    std::string quote(std::string_view text) {
      std::string out = "\"";
      for (char c : text) {
        switch (c) {
          case '\n':
            out += "\\n";
            break;
          case '\r':
            out += "\\r";
            break;
          case '"':
          case '\\':
            out += '\\';
            [[fallthrough]];
          default:
            out += c;
        }
      }
      return out + '"';
    }

    constexpr std::string_view api = "::ladybyte::ui::declarative::";

    struct Generator {
        std::string out;
        std::string file;
        std::size_t line = 1;
        bool ladybyte = false;
        bool inScope = false;

        void write(std::string_view code) {
          out += code;
          line += std::ranges::count(code, '\n');
        }

        void locate(std::size_t target) {
          if (file.empty() || target == line) {
            return;
          }
          if (target > line && target - line < 4) {
            out.append(target - line, '\n');
          } else {
            out += "\n#line " + std::to_string(target) + " " + file + "\n";
          }
          line = target;
        }

        void emit(const Node& n, bool menuChild = false) {
          locate(n.range.begin.line);
          switch (n.kind) {
            case Kind::unit:
            case Kind::expression:
              if (n.kind == Kind::expression) {
                write("(");
              }
              for (auto& child : n.children) {
                emit(child);
              }
              if (n.kind == Kind::expression) {
                write(")");
              }
              break;
            case Kind::element:
            case Kind::fragment:
              if (n.globals.empty() && n.scoped.empty()) {
                element(n, menuChild);
              } else {
                write(api);
                write("withStyles(");
                auto previous = inScope;
                inScope = !n.scoped.empty();
                element(n, menuChild);
                inScope = previous;
                for (auto list : {&n.globals, &n.scoped}) {
                  write(", {");
                  for (auto& uri : *list) {
                    write(quote(uri));
                    write(",");
                  }
                  write("}");
                }
                write(")");
              }
              break;
            case Kind::string:
            case Kind::text:
              write(quote(n.value));
              break;
            case Kind::style:
            case Kind::scopedStyle:
            case Kind::comment:
              break;
            case Kind::attribute:
              emit(n.children.front());
              break;
            default:
              write(n.value);
          }
          locate(n.range.end.line);
        }

        void element(const Node& n, bool menuChild) {
          auto name = n.value;
          // Only the Ladybyte profile recognizes widget names.
          std::string_view base;
          if (ladybyte) {
            base = name;
            if (auto colon = base.rfind(':'); colon != base.npos) {
              base.remove_prefix(colon + 1);
            }
          }
          bool fragment = n.kind == Kind::fragment;
          bool menu = base == "Menu" || base == "MenuItem";
          bool leaf = base == "Button" || base == "Label" || base == "CheckBox"
            || base == "RadioButton" || base == "Switch";
          // A qualified custom component (e.g. sample::ColorPicker) still takes props.
          bool selection = (base == "Select" || base == "ColorPicker" || base == "DatePicker")
            && (name == base || name.starts_with("ladybyte::ui::declarative::")
              || name.starts_with(api));
          bool builtin = (ladybyte && fragment) || menu || leaf || base == "Panel" || base == "FocusScope"
            || base == "Portal" || base == "Popup" || base == "Dialog" || base == "Tooltip"
            || base == "TooltipContent" || base == "Toolbar" || base == "MenuBar"
            || base == "Separator" || base == "TextInput" || base == "TextArea"
            || base == "ScrollBar" || base == "Image" || base == "Canvas" || base == "Slider"
            || base == "SpinBox" || base == "ComboBox" || selection || base == "ProgressBar";
          // A nested factory can return an unstyled description. Mark its root
          // so selectors in the caller cannot reach the factory's internals.
          bool boundary = inScope && !builtin;
          if (boundary) {
            write(api);
            write("withStyles(");
          }
          std::vector<const Node*> props, methods, children;
          const Node* title = nullptr;
          for (auto& item : n.children) {
            if (item.kind == Kind::comment) {
              continue;
            }
            if (item.kind != Kind::attribute) {
              children.push_back(&item);
              continue;
            }
            auto& key = item.value;
            if (menu && key == (base == "Menu" ? "title" : "label")) {
              title = &item;
            } else if (ladybyte && key != "props" && (builtin || key == "key" || key.starts_with("on:"))) {
              methods.push_back(&item);
            } else {
              props.push_back(&item);
            }
          }
          // Builder setters return rvalue references. Materialize the final value
          // before it can escape into a reference or decltype(auto) return.
          if (!methods.empty()) {
            write("auto(");
          }
          if (base == "Separator" && !menuChild) {
            write(api);
            write("Element<::ladybyte::ui::Separator>");
          } else if (fragment) {
            if (ladybyte) {
              write(api);
            }
            write("Fragment");
          } else {
            write(name);
          }
          write("(");
          bool comma = false;
          auto separator = [&] {
            if (comma) {
              write(", ");
            }
            comma = true;
          };
          if (title) {
            separator();
            emit(*title);
          }
          if (!props.empty()) {
            if (props.size() == 1 && props.front()->value == "props") {
              separator();
              emit(*props.front());
            } else {
              auto type = name;
              auto angle = type.find('<');
              type.insert(angle == type.npos ? type.size() : angle, "Props");
              write(type);
              write("{");
              for (auto attr : props) {
                separator();
                locate(attr->range.begin.line);
                write(".");
                write(attr->value == "class" ? "classes" : attr->value);
                write(" = ");
                emit(*attr);
              }
              write("}");
            }
          }
          if (leaf && children.size() > 1) {
            write("::std::string{}");
            for (auto child : children) {
              write(" + ::std::string(");
              emit(*child);
              write(")");
            }
          } else {
            for (auto child : children) {
              separator();
              bool label = ladybyte && child->kind == Kind::text
                && (fragment || base == "Panel" || base == "FocusScope" || base == "Toolbar");
              if (label) {
                write(api);
                write("Label(");
              }
              emit(*child, base == "Menu");
              if (label) {
                write(")");
              }
            }
          }
          write(")");
          for (auto attr : methods) {
            locate(attr->range.begin.line);
            auto method = attr->value;
            if (method == "class") {
              method = "classes";
            }
            if (method == "bind:text") {
              method = "bindText";
            }
            if (method == "bind:enabled") {
              method = "bindEnabled";
            }
            if (method == "bind:visible") {
              method = "bindVisible";
            }
            if (method == "bind:checked") {
              method = "bindChecked";
            }
            if (method == "bind:open") {
              method = "bindOpen";
            }
            if (method == "bind:value") {
              method = "bindValue";
            }
            if (method == "bind:selectedIndex") {
              method = "bindSelectedIndex";
            }
            if (method.starts_with("on:")) {
              method = "template on<" + method.substr(3) + ">";
            }
            write(".");
            write(method);
            write("(");
            if (method != "expand" || attr->children.front().kind != Kind::boolean) {
              emit(*attr);
            }
            write(")");
          }
          if (!methods.empty()) {
            write(")");
          }
          if (boundary) {
            write(", {}, {})");
          }
        }
    };

    constexpr std::array names{"unit",
      "cpp",
      "element",
      "fragment",
      "attribute",
      "string",
      "boolean",
      "expression",
      "text",
      "comment",
      "directive", "style", "scopedStyle"};

    std::string describe(Location p, std::string_view type, std::string_view value) {
      return std::to_string(p.line) + ":" + std::to_string(p.column) + " " + std::string(type) + " "
        + quote(value) + "\n";
    }

    void inspect(const Node& n, std::size_t depth, std::string& out) {
      out += std::string(depth * 2, ' ')
        + describe(n.range.begin, names[static_cast<int>(n.kind)], n.value);
      for (auto& child : n.children) {
        inspect(child, depth + 1, out);
      }
    }

    // The parser already identified opaque spans. Only split the intervening
    // markup delimiters and names, never tokenize the contents of C++ regions.
    class Tokens : Scanner {
        std::string out;

        void gap(std::size_t end) {
          while (pos.offset < end) {
            if (space(peek())) {
              advance();
              continue;
            }
            auto start = pos;
            bool name = initial(peek());
            if (name) {
              while (pos.offset < end && (identifier(peek()) || peek() == ':')) {
                advance();
              }
            } else if (!take("</") && !take("/>")) {
              advance();
            }
            out += describe(start, name ? "name" : "punctuation", slice(start));
          }
        }

        void visit(const Node& n) {
          if (n.kind == Kind::boolean) {
            return;
          }
          gap(n.range.begin.offset);
          switch (n.kind) {
            case Kind::unit:
            case Kind::element:
            case Kind::fragment:
            case Kind::attribute:
            case Kind::expression:
              for (auto& child : n.children) {
                visit(child);
              }
              gap(n.range.end.offset);
              break;
            default:
              auto start = pos;
              advance(n.range.end.offset - pos.offset);
              out += describe(start, names[static_cast<int>(n.kind)], slice(start));
          }
        }

      public:
        explicit Tokens(std::string_view source)
          : Scanner(source) {
        }

        std::string run(const Node& unit) {
          visit(unit);
          return std::move(out);
        }
    };
  }  // namespace

  std::string dumpTokens(std::string_view source, const Node& unit) {
    if (unit.range.end.offset != source.size()) {
      throw std::invalid_argument("source size differs from parsed unit");
    }
    return Tokens(source).run(unit);
  }

  std::string generate(const Node& unit, std::string_view filename) {
    Generator g;
    g.ladybyte = unit.profile == Profile::ladybyte;
    if (!filename.empty()) {
      g.file = quote(filename);
      g.out = "#line 1 " + g.file + "\n";
    }
    g.emit(unit);
    return g.out;
  }

  std::string dump(const Node& unit) {
    std::string out;
    inspect(unit, 0, out);
    return out;
  }
}  // namespace ladybyte::lbx
