#include <lbx/parser.h>
#include <set>
#include <algorithm>

#include "profiles/rules.h"
#include "scanner.h"

namespace lbx {
  namespace {
    class Parser : public Scanner {
        Profile profile;
        bool defer;
        std::vector<Diagnostic>* errors = nullptr;
        std::vector<bool> branches;
        unsigned nesting = 0;

        Node node(Kind kind, Location start, std::string value = {}) const {
          return {kind, {start, pos}, std::move(value), {}};
        }

        std::string word() {
          auto start = pos;
          while (identifier(peek())) {
            advance();
          }
          return slice(start);
        }

        std::string name(bool tag) {
          auto start = pos;
          if (tag) {
            take("::");
          }
          do {
            if (!initial(peek())) {
              error(start, tag ? "invalid tag name" : "invalid attribute name", "LBX1004");
            }
            word();
          } while (take("::") || (!tag && take(":")));
          // Explicit terminal template arguments, e.g. Component<Counter>.
          if (tag && take("<")) {
            int angles = 1;
            while (!done() && angles) {
              if (peek() >= '0' && peek() <= '9') {
                while (identifier(peek()) || peek() == '\'') {
                  advance();
                }
                continue;
              }
              if (opaque()) {
                continue;
              }
              if (peek() == '<') {
                ++angles;
              }
              if (peek() == '>') {
                --angles;
              }
              advance();
            }
            if (angles) {
              error(start, "unterminated template arguments", "LBX1004");
            }
          }
          return slice(start);
        }

        Node content(char quote, Location start, bool preserveInline = false) {
          auto value = node(quote ? Kind::string : Kind::text, start);
          auto& result = value.value;
          while (!done() && (quote ? peek() != quote : peek() != '<' && peek() != '{')) {
            if (!quote && space(peek())) {
              auto begin = pos.offset;
              blanks();
              if (preserveInline) {
                if (pos.offset - begin > 1 || input[begin] != ' ')
                  value.edits.push_back({result.size(), begin, pos.offset});
                result += ' ';
                continue;
              }
              if (done() || peek() == '<' || peek() == '{') {
                break;
              }
              if (result.empty()) {
                value.range.begin = pos;
              } else {
                if (pos.offset - begin > 1) {
                  value.edits.push_back({result.size(), begin, pos.offset});
                }
                result += ' ';
              }
              continue;
            }
            auto before = pos.offset;
            if (take("&lt;")) {
              result += '<';
            } else if (take("&gt;")) {
              result += '>';
            } else if (take("&amp;")) {
              result += '&';
            } else if (take("&quot;")) {
              result += '"';
            } else if (take("&apos;")) {
              result += '\'';
            } else if (take("&#123;")) {
              result += '{';
            } else if (take("&#125;")) {
              result += '}';
            } else {
              if (peek() == '&' || (!quote && peek() == '}')) {
                error(pos, "escape reserved character with an entity", "LBX1009");
              }
              result += peek();
              advance();
            }
            if (pos.offset - before > 1) {
              value.edits.push_back({result.size() - 1, before, pos.offset});
            }
          }
          value.range.end = pos;
          return value;
        }

        Node attribute() {
          auto start = pos;
          auto attr = node(Kind::attribute, start, name(false));
          if (attr.value.contains(':') && !detail::methodAttribute(profile, attr.value)) {
            error(start, "unsupported attribute prefix " + attr.value, "LBX1007");
          }
          auto after = pos;
          blanks();
          auto value = pos;
          if (!take("=")) {
            pos = after;
            attr.children.push_back(node(Kind::boolean, start, "true"));
          } else {
            blanks();
            value = pos;
            if (peek() == '{') {
              auto expr = cpp(true);
              if (expr.children.empty()) {
                error(value, "empty attribute expression", "LBX1006");
              }
              attr.children.push_back(std::move(expr));
            } else {
              char quote = peek();
              if (quote != '"' && quote != '\'') {
                error(value, "expected quoted value or {expression}", "LBX1004");
              }
              advance();
              auto s = content(quote, value);
              if (done()) {
                error(value, "unterminated attribute string", "LBX1004");
              }
              advance();
              s.range.end = pos;
              attr.children.push_back(std::move(s));
            }
          }
          if (attr.value == "props" && attr.children.front().kind != Kind::expression) {
            error(start, "props requires an expression in braces", "LBX1004");
          }
          attr.range.end = pos;
          return attr;
        }

        Node markup(bool inlineContext = false) {
          auto start = pos;
          if (++nesting > 256) {
            error(start, "markup nesting limit exceeded", "LBX1010");
          }
          advance();
          bool fragment = take(">");
          auto element =
            node(fragment ? Kind::fragment : Kind::element, start, fragment ? "" : name(true));
          element.inlineMarkup = profile == Profile::ladybyte && inlineContext && detail::inlineTag(element.value);
          const bool richCandidate = profile == Profile::ladybyte &&
            (element.inlineMarkup || detail::richTextRoot(element.value));
          std::vector<std::pair<std::size_t, Node>> plainText;
          std::set<std::string> seen;
          bool namedProperty = false;
          bool closed = false;
          if (!fragment) {
            while (true) {
              bool separated = blanks();
              if (take("/>")) {
                closed = true;
                break;
              }
              if (take(">")) {
                break;
              }
              if (done()) {
                error(start, "unclosed opening tag", "LBX1003");
              }
              if (!separated) {
                error(pos, "expected whitespace before attribute", "LBX1004");
              }
              auto attr = attribute();
              if (!seen.insert(attr.value).second) {
                error(attr.range.begin, "duplicate attribute " + attr.value, "LBX1005");
              }
              if (seen.contains("class") && seen.contains("classes")) {
                error(attr.range.begin, "class and classes designate the same property", "LBX1004");
              }
              bool method = detail::methodAttribute(profile, attr.value);
              if (!method && attr.value != "props") {
                namedProperty = true;
              }
              if (namedProperty && seen.contains("props")) {
                error(attr.range.begin, "cannot combine props with named properties", "LBX1004");
              }
              element.children.push_back(std::move(attr));
            }
          }
          // Ladybyte's Style is raw CSS, except legacy leading braced C++
          // expressions (e.g. <Style>{R"(...)"} </Style>).
          if (!closed && profile == Profile::ladybyte && detail::documentFactory(element.value, "Style")) {
            auto begin = pos;
            blanks();
            bool legacy = peek() == '{';
            pos = begin;
            if (!legacy) {
              // CSS strings and comments are opaque even when they contain the closing tag.
              const auto endTag = "</" + element.value;
              while (!done()) {
                if (at(endTag) && (peek(endTag.size()) == '>' || space(peek(endTag.size())))) break;
                if (take("/*")) {
                  until("*/", begin, "CSS comment");
                } else if (peek() == '\'' || peek() == '"') {
                  const auto quote = peek();
                  advance();
                  while (!done() && peek() != quote) {
                    if (take("\\") && !done()) advance();
                    else if (!done()) advance();
                  }
                  if (done()) error(begin, "unterminated CSS string", "LBX1004");
                  advance();
                } else advance();
              }
              if (done()) error(start, "unclosed tag <" + element.value + ">", "LBX1003");
              element.children.push_back(node(Kind::text, begin, slice(begin)));
            }
          }
          while (!closed) {
            auto child = pos;
            if (done()) {
              error(start, "unclosed tag <" + element.value + ">", "LBX1003");
            }
            if (take("</")) {
              auto close = peek() == '>' ? "" : name(true);
              blanks();
              if (!take(">")) {
                error(child, "invalid closing tag", "LBX1004");
              }
              if (close != element.value) {
                Diagnostic d{{child, pos},
                  "mismatched closing tag </" + close + ">, expected </" + element.value + ">",
                  "LBX1002"};
                d.notes.push_back({element.range, "opening tag here"});
                d.fix = Fix{{child, pos}, "</" + element.value + ">"};
                throw d;
              }
              break;
            }
            if (take("<!--")) {
              until("-->", child, "markup comment");
              element.children.push_back(node(Kind::comment, child, slice(child)));
            } else if (peek() == '<') {
              element.children.push_back(markup(richCandidate));
            } else if (peek() == '{') {
              auto expr = cpp(true);
              if (!expr.children.empty()) {
                element.children.push_back(std::move(expr));
              }
            } else {
              auto text = content(0, child);
              if (richCandidate) {
                // Preserve spaces at phrasing boundaries only when rich
                // markup is present; ordinary LBX text stays compatible.
                pos = child;
                auto inlineText = content(0, child, true);
                if (!inlineText.value.empty()) {
                  plainText.emplace_back(element.children.size(), std::move(text));
                  element.children.push_back(std::move(inlineText));
                }
              } else if (!text.value.empty()) {
                element.children.push_back(std::move(text));
              }
            }
          }
          if (richCandidate && !element.inlineMarkup &&
              !std::ranges::any_of(element.children, [](const auto& child) { return child.inlineMarkup; })) {
            for (auto it = plainText.rbegin(); it != plainText.rend(); ++it) {
              auto target = element.children.begin() + it->first;
              if (it->second.value.empty()) element.children.erase(target);
              else *target = std::move(it->second);
            }
          }
          element.range.end = pos;
          if (profile == Profile::ladybyte) {
            detail::validateLadybyte(element, seen);
          }
          --nesting;
          return element;
        }

        // Only recognize markup where the preceding token starts an operand.
        Node cpp(bool expression) {
          auto start = pos;
          if (expression) {
            advance();
          }
          auto result = node(expression ? Kind::expression : Kind::unit, start);
          auto region = pos;
          auto flush = [&] {
            if (region.offset != pos.offset) {
              result.children.push_back(node(Kind::cpp, region, slice(region)));
              region = pos;
            }
          };
          std::vector<std::string> globals, scoped;
          std::vector<int> scopes;
          int depth = 0;
          bool operand = expression, significant = false;
          while (!done()) {
            if (blanks()) {
              continue;
            }
            auto token = pos;
            const auto branchCount = branches.size();
            try {
              if (at("@style")) {
                if (profile == Profile::core) {
                  error(token, "@style requires the Ladybyte profile", "LBX1007");
                }
                flush();
                auto declaration = styleDeclaration(expression || !branches.empty(), depth);
                const bool local = declaration.kind == Kind::scopedStyle;
                auto uri = declaration.value;
                result.children.push_back(std::move(declaration));
                if (local) {
                  scoped.push_back(uri);
                  scopes.push_back(depth);
                } else {
                  globals.push_back(uri);
                }
                region = pos;
                continue;
              }
              if (peek() == '#') {
                flush();
                advance();
                while (peek() == ' ' || peek() == '\t') {
                  advance();
                }
                auto directive = word();
                if (directive == "if" || directive == "ifdef" || directive == "ifndef") {
                  branches.push_back(operand);
                }
                if ((directive == "else" || directive == "elif") && !branches.empty()) {
                  operand = branches.back();
                }
                if (directive == "endif" && !branches.empty()) {
                  branches.pop_back();
                }
                logicalLine();
                result.children.push_back(node(Kind::directive, token, slice(token)));
                region = pos;
                continue;
              }
              bool comment = at("//") || at("/*");
              if (opaque()) {
                if (!comment) {
                  operand = false;
                  significant = true;
                }
                continue;
              }
              if (expression && peek() == '}' && !depth) {
                flush();
                advance();
                result.range.end = pos;
                if (!significant) {
                  result.children.clear();
                }
                return result;
              }
              significant = true;
              if (operand && peek() == '<' && !at("<<") && !at("<=") && (!at("<:") || at("<::"))
                && !at("<%")) {
                flush();
                auto level = nesting;
                auto branch = branches.size();
                try {
                  if (!initial(peek(1)) && !at("<>") && !at("<::")) {
                    error(token,
                      "invalid or ambiguous markup boundary, expected <Name or <>",
                      "LBX1001");
                  }
                  auto root = markup();
                  root.globals = globals;
                  root.scoped = scoped;
                  result.children.push_back(std::move(root));
                } catch (const Diagnostic& d) {
                  if (!defer || !branch) {
                    throw;
                  }
                  // Let the real preprocessor decide whether this diagnostic is active.
                  pos = token;
                  nesting = level;
                  branches.resize(branch);
                  while (!done()) {
                    logicalLine();
                    auto line = pos;
                    while (peek() == ' ' || peek() == '\t') {
                      advance();
                    }
                    if (peek() == '#') {
                      pos = line;
                      break;
                    }
                  }
                  result.children.push_back(node(Kind::directive,
                    token,
                    "\n#error LBX line " + std::to_string(d.range.begin.line) + " column "
                      + std::to_string(d.range.begin.column) + " " + d.message + "\n"));
                }
                region = pos;
                operand = false;
                continue;
              }
              if (initial(peek())) {
                auto id = word();
                operand = id == "return" || id == "co_return" || id == "throw" || id == "co_yield";
                continue;
              }
              if (identifier(peek())) {
                while (identifier(peek()) || peek() == '\'') {
                  advance();
                }
                operand = false;
                continue;
              }
              if (take("::") || take("<<") || take("<=>") || take("<=") || take(">=") || take("==")
                || take("!=")) {
                operand = false;
                continue;
              }
              if (peek() == '{') {
                ++depth;
              }
              if (peek() == '}') {
                while (!scopes.empty() && scopes.back() == depth) {
                  scopes.pop_back();
                  scoped.pop_back();
                }
                --depth;
              }
              operand = std::string_view("=({,?:").find(peek()) != std::string_view::npos;
              advance();
            } catch (const Diagnostic& d) {
              if (!errors || expression) {
                throw;
              }
              errors->push_back(d);
              pos = token;
              flush();
              nesting = 0;
              branches.resize(branchCount);
              // Bound repeated rescans of unterminated multiline constructs.
              if (errors->size() >= 100) {
                advance(input.size() - pos.offset);
              } else {
                logicalLine();
              }
              result.children.push_back(node(Kind::error, token, slice(token)));
              region = pos;
              operand = false;
            }
          }
          if (expression) {
            error(start, "unterminated expression", "LBX1006");
          }
          flush();
          result.range.end = pos;
          return result;
        }

      public:
        Parser(std::string_view source, bool defer, Profile selected)
          : Scanner(source),
            profile(selected),
            defer(defer) {
        }

        Node run(std::vector<Diagnostic>* diagnostics = nullptr) {
          validateUtf8();
          errors = diagnostics;
          auto unit = cpp(false);
          unit.profile = profile;
          return unit;
        }
    };
  }  // namespace

  ParseResult parseTolerant(std::string_view source, Profile profile) {
    ParseResult result{};
    try {
      result.unit = Parser(source, false, profile).run(&result.diagnostics);
    } catch (const Diagnostic& d) {
      // Encoding errors precede parsing. Preserve the entire file as opaque bytes.
      result.diagnostics.push_back(d);
      Location end{0, 1, 1};
      for (char c : source) {
        ++end.offset;
        if (c == '\n') {
          ++end.line;
          end.column = 1;
        } else {
          ++end.column;
        }
      }
      Range range{{0, 1, 1}, end};
      result.unit = {Kind::unit, range, {}, {{Kind::error, range, std::string(source)}}};
      result.unit.profile = profile;
    }
    return result;
  }

  std::vector<Diagnostic> checkSyntax(std::string_view source, Profile profile) {
    return parseTolerant(source, profile).diagnostics;
  }

  Node parse(std::string_view source, bool defer, Profile profile) {
    return Parser(source, defer, profile).run();
  }
}  // namespace lbx
