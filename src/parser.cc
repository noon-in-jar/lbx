#include <set>

#include "scanner.h"

namespace ladybyte::lbx {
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
              error(start, tag ? "invalid tag name" : "invalid attribute name");
            }
            word();
          } while (take("::") || (!tag && take(":")));
          // Explicit terminal template arguments, e.g. Component<Counter>.
          if (tag && take("<")) {
            int angles = 1;
            while (!done() && angles) {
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
              error(start, "unterminated template arguments");
            }
          }
          return slice(start);
        }

        std::string content(char quote) {
          std::string result;
          bool gap = false;
          while (!done() && (quote ? peek() != quote : peek() != '<' && peek() != '{')) {
            if (!quote && space(peek())) {
              gap = !result.empty();
              advance();
              continue;
            }
            if (gap) {
              result += ' ';
            }
            gap = false;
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
                error(pos, "escape reserved character with an entity");
              }
              result += peek();
              advance();
            }
          }
          return result;
        }

        Node attribute() {
          auto start = pos;
          auto attr = node(Kind::attribute, start, name(false));
          if (profile == Profile::core && attr.value.contains(':')) {
            error(start, "attribute prefixes require an integration profile");
          }
          if (attr.value.find(':') != std::string::npos && !attr.value.starts_with("on:")
            && attr.value != "bind:text" && attr.value != "bind:enabled"
            && attr.value != "bind:visible" && attr.value != "bind:value" && attr.value != "bind:open"
            && attr.value != "bind:checked" && attr.value != "bind:selectedIndex") {
            error(start, "unsupported attribute prefix " + attr.value);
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
                error(value, "empty attribute expression");
              }
              attr.children.push_back(std::move(expr));
            } else {
              char quote = peek();
              if (quote != '"' && quote != '\'') {
                error(value, "expected quoted value or {expression}");
              }
              advance();
              auto s = content(quote);
              if (done()) {
                error(value, "unterminated attribute string");
              }
              advance();
              attr.children.push_back(node(Kind::string, value, std::move(s)));
            }
          }
          if (attr.value == "props" && attr.children.front().kind != Kind::expression) {
            error(start, "props requires an expression in braces");
          }
          attr.range.end = pos;
          return attr;
        }

        Node markup() {
          auto start = pos;
          if (++nesting > 256) {
            error(start, "markup nesting limit exceeded");
          }
          advance();
          bool fragment = take(">");
          auto element =
            node(fragment ? Kind::fragment : Kind::element, start, fragment ? "" : name(true));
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
                error(start, "unclosed opening tag");
              }
              if (!separated) {
                error(pos, "expected whitespace before attribute");
              }
              auto attr = attribute();
              if (!seen.insert(attr.value).second) {
                error(attr.range.begin, "duplicate attribute " + attr.value);
              }
              if (seen.contains("class") && seen.contains("classes")) {
                error(attr.range.begin, "class and classes designate the same property");
              }
              bool method = profile == Profile::ladybyte
                && (attr.value == "key" || attr.value.starts_with("on:"));
              if (!method && attr.value != "props") {
                namedProperty = true;
              }
              if (namedProperty && seen.contains("props")) {
                error(attr.range.begin, "cannot combine props with named properties");
              }
              element.children.push_back(std::move(attr));
            }
          }
          while (!closed) {
            auto child = pos;
            if (done()) {
              error(start, "unclosed tag <" + element.value + ">");
            }
            if (take("</")) {
              auto close = peek() == '>' ? "" : name(true);
              blanks();
              if (!take(">")) {
                error(child, "invalid closing tag");
              }
              if (close != element.value) {
                error(child,
                  "mismatched closing tag </" + close + ">, expected </" + element.value
                    + "> opened on line " + std::to_string(start.line));
              }
              break;
            }
            if (take("<!--")) {
              until("-->", child, "markup comment");
              element.children.push_back(node(Kind::comment, child, slice(child)));
            } else if (peek() == '<') {
              element.children.push_back(markup());
            } else if (peek() == '{') {
              auto expr = cpp(true);
              if (!expr.children.empty()) {
                element.children.push_back(std::move(expr));
              }
            } else {
              auto text = content(0);
              if (!text.empty()) {
                element.children.push_back(node(Kind::text, child, std::move(text)));
              }
            }
          }
          for (auto& key : seen) {
            if (key.starts_with("bind:") && seen.contains(key.substr(5))) {
              error(start, "conflicting binding " + key);
            }
          }
          if (profile == Profile::ladybyte
            && (element.value == "Label" || element.value == "Button" || element.value == "CheckBox"
                || element.value == "RadioButton" || element.value == "Switch")
            && (seen.contains("text") || seen.contains("bind:text"))) {
            for (auto& child : element.children) {
              if (child.kind != Kind::attribute && child.kind != Kind::comment) {
                error(child.range.begin, "text supplied as both attribute and child");
              }
            }
          }
          element.range.end = pos;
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
            if (at("@style")) {
              if (profile == Profile::core) {
                error(token, "@style requires the Ladybyte profile");
              }
              flush();
              advance(6);
              if (expression || !branches.empty() || !blanks()) {
                error(token, "expected unconditional @style declaration before markup");
              }
              bool local = take("scoped");
              if (local && !blanks()) {
                error(token, "expected whitespace after scoped");
              }
              if (depth && !local) {
                error(token, "local @style requires scoped");
              }
              if (!take("\"")) {
                error(token, "expected quoted stylesheet URI");
              }
              auto begin = pos;
              while (!done() && peek() != '"' && peek() != '\n' && peek() != '\r') {
                advance();
              }
              auto uri = slice(begin);
              auto sep = uri.find("://");
              if (!take("\"") || sep == 0 || sep == uri.npos || sep + 3 == uri.size()
                || !initial(uri[0]) || uri[0] == '_'
                || uri.substr(0, sep).find_first_not_of(
                     "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+.-")
                  != uri.npos
                || uri.contains('\\')) {
                error(token, "expected absolute stylesheet resource URI");
              }
              blanks();
              if (!take(";")) {
                error(token, "expected ';' after stylesheet URI");
              }
              result.children.push_back(node(local ? Kind::scopedStyle : Kind::style, token, uri));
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
                  error(token, "invalid or ambiguous markup boundary, expected <Name or <>");
                }
                auto root = markup();
                root.globals = globals;
                root.scoped = scoped;
                result.children.push_back(std::move(root));
              } catch (const Diagnostic& d) {
                if (errors && !expression) {
                  errors->push_back(d);
                  pos = token;
                  nesting = level;
                  branches.resize(branch);
                  logicalLine();
                  region = pos;
                  operand = false;
                  continue;
                }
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
          }
          if (expression) {
            error(start, "unterminated expression");
          }
          flush();
          result.range.end = pos;
          return result;
        }

      public:
        Parser(std::string_view source, bool defer, Profile selected)
          : Scanner(source),
            profile(selected), defer(defer) {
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

  std::vector<Diagnostic> checkSyntax(std::string_view source, Profile profile) {
    std::vector<Diagnostic> errors;
    try {
      Parser(source, false, profile).run(&errors);
    } catch (const Diagnostic& d) {
      errors.push_back(d);
    }
    return errors;
  }

  Node parse(std::string_view source, bool defer, Profile profile) {
    return Parser(source, defer, profile).run();
  }
}  // namespace ladybyte::lbx
