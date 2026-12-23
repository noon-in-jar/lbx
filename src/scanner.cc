#include "scanner.h"

#include <cctype>

namespace ladybyte::lbx {
  bool initial(char c) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  }

  bool identifier(char c) {
    return initial(c) || (c >= '0' && c <= '9');
  }

  bool space(char c) {
    return std::isspace(static_cast<unsigned char>(c));
  }

  void Scanner::advance(std::size_t count) {
    while (count-- && !done()) {
      if (input[pos.offset++] == '\n') {
        ++pos.line;
        pos.column = 1;
      } else {
        ++pos.column;
      }
    }
  }

  bool Scanner::take(std::string_view s) {
    if (!at(s)) {
      return false;
    }
    advance(s.size());
    return true;
  }

  bool Scanner::blanks() {
    auto start = pos;
    while (space(peek())) {
      advance();
    }
    return start.offset != pos.offset;
  }

  void Scanner::error(Location start, std::string message) const {
    throw Diagnostic{{start, pos}, std::move(message)};
  }

  void Scanner::until(std::string_view end, Location start, std::string what) {
    auto i = input.find(end, pos.offset);
    if (i == input.npos) {
      error(start, "unterminated " + what);
    }
    advance(i - pos.offset + end.size());
  }

  void Scanner::validateUtf8() {
    // Validate opaque C++ regions too. Keep offsets in bytes for diagnostics.
    auto begin = pos;
    while (!done()) {
      auto start = pos;
      auto lead = static_cast<unsigned char>(peek());
      advance();
      if (lead < 0x80) {
        continue;
      }
      if (lead < 0xc2 || lead > 0xf4) {
        error(start, "invalid UTF-8 leading byte");
      }
      int remaining = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
      // Exclude overlong encodings, surrogate code points and values above U+10FFFF.
      auto second = static_cast<unsigned char>(peek());
      if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0)
        || (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90)) {
        error(start, "invalid UTF-8 code point");
      }
      while (remaining--) {
        if ((peek() & 0xc0) != 0x80) {
          error(start, "invalid UTF-8 continuation byte");
        }
        advance();
      }
    }
    pos = begin;
  }

  void Scanner::logicalLine() {
    while (!done()) {
      if (take("\\\r\n") || take("\\\n")) {
        continue;
      }
      if (take("\n")) {
        break;
      }
      advance();
    }
  }

  bool Scanner::opaque() {
    auto start = pos;
    if (take("//")) {
      logicalLine();
      return true;
    }
    if (take("/*")) {
      until("*/", start, "comment");
      return true;
    }
    if (take("R\"") || take("u8R\"") || take("uR\"") || take("UR\"") || take("LR\"")) {
      auto delimiter = pos;
      while (!done() && peek() != '(') {
        if (space(peek()) || pos.offset - delimiter.offset >= 16) {
          error(start, "invalid raw string delimiter");
        }
        advance();
      }
      auto end = ")" + slice(delimiter) + "\"";
      until(end, start, "raw string");
      return true;
    }
    char quote = peek();
    if (quote != '\'' && quote != '"') {
      return false;
    }
    advance();
    while (!done()) {
      if (peek() == '\n') {
        break;
      }
      if (take("\\\r\n")) {
        continue;
      }
      if (take("\\")) {
        advance();
        continue;
      }
      bool end = peek() == quote;
      advance();
      if (end) {
        return true;
      }
    }
    error(start, "unterminated C++ literal");
  }

  std::string Diagnostic::format(std::string_view file, std::string_view source) const {
    auto p = range.begin;
    auto start = p.offset - p.column + 1;
    auto line = source.substr(start, source.find('\n', start) - start);
    auto width = std::min(range.end.offset - p.offset, line.size() + 1 - p.column);
    return std::string(file) + ":" + std::to_string(p.line) + ":" + std::to_string(p.column)
      + ": error: " + message + "\n" + std::string(line) + "\n" + std::string(p.column - 1, ' ')
      + "^" + std::string(width ? width - 1 : 0, '~');
  }
}  // namespace ladybyte::lbx
