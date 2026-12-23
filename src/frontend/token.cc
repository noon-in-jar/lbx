#include <array>
#include <lbx/token.h>
#include <stdexcept>

#include "quote.h"
#include "scanner.h"

namespace lbx {
  using detail::quote;

  namespace {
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
      "directive",
      "style",
      "scopedStyle",
      "error"};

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
        std::vector<Token> out;

        void gap(std::size_t end) {
          if (end > input.size() || end < pos.offset) {
            throw std::invalid_argument("invalid token gap");
          }
          while (pos.offset < end) {
            auto start = pos;
            if (space(peek())) {
              while (pos.offset < end && space(peek())) {
                advance();
              }
              out.push_back({"whitespace", {start, pos}, slice(start)});
              continue;
            }
            if (at("/*") || at("//")) {
              opaque();
              out.push_back({"comment", {start, pos}, slice(start)});
              continue;
            }
            bool name = initial(peek());
            if (name) {
              while (pos.offset < end && (identifier(peek()) || peek() == ':')) {
                advance();
              }
            } else if (!take("</") && !take("/>")) {
              advance();
            }
            out.push_back({name ? "name" : "punctuation", {start, pos}, slice(start)});
          }
        }

        void visit(const Node& n) {
          if (n.kind == Kind::boolean) {
            return;
          }
          if (n.range.end.offset > input.size() || n.range.end.offset < n.range.begin.offset) {
            throw std::invalid_argument("invalid syntax tree range");
          }
          gap(n.range.begin.offset);
          auto name = [&] {
            auto start = pos;
            advance(n.value.size());
            out.push_back(
              {n.kind == Kind::element ? "component" : "attribute", {start, pos}, slice(start)});
          };
          if (n.kind == Kind::element) {
            gap(pos.offset + 1);
          }
          if (n.kind == Kind::element || n.kind == Kind::attribute) {
            name();
          }
          switch (n.kind) {
            case Kind::unit:
            case Kind::element:
            case Kind::fragment:
            case Kind::attribute:
            case Kind::expression:
              for (auto& child : n.children) {
                visit(child);
              }
              // Template arguments can contain C++ strings that look like comments.
              if (n.kind == Kind::element && n.range.end.offset >= 2
                && input[n.range.end.offset - 2] != '/') {
                auto end = n.range.end.offset - 1;
                while (end && space(input[end - 1])) {
                  --end;
                }
                gap(end - n.value.size());
                name();
              }
              gap(n.range.end.offset);
              break;
            default:
              auto start = pos;
              advance(n.range.end.offset - pos.offset);
              out.push_back({names.at(static_cast<int>(n.kind)), {start, pos}, slice(start)});
          }
        }

      public:
        explicit Tokens(std::string_view source)
          : Scanner(source) {
        }

        std::vector<Token> run(const Node& unit) {
          visit(unit);
          return std::move(out);
        }
    };
  }  // namespace

  std::vector<Token> tokenize(std::string_view source, const Node& unit) {
    if (unit.range.end.offset != source.size()) {
      throw std::invalid_argument("source size differs from parsed unit");
    }
    return Tokens(source).run(unit);
  }

  std::string dumpTokens(std::string_view source, const Node& unit) {
    std::string result;
    for (const auto& token : tokenize(source, unit)) {
      if (token.kind != "whitespace") {
        result += describe(token.range.begin, token.kind, token.spelling);
      }
    }
    return result;
  }

  std::string dump(const Node& unit) {
    std::string out;
    inspect(unit, 0, out);
    return out;
  }
}  // namespace lbx
