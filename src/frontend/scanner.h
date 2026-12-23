#pragma once
#include <lbx/ast.h>
#include <lbx/diagnostic.h>

namespace lbx {
  bool initial(char c);
  bool identifier(char c);
  bool space(char c);

  class Scanner {
    protected:
      std::string_view input;
      Location pos{0, 1, 1};

      explicit Scanner(std::string_view source)
        : input(source) {
      }

      bool done() const {
        return pos.offset == input.size();
      }

      char peek(std::size_t n = 0) const {
        return pos.offset + n < input.size() ? input[pos.offset + n] : '\0';
      }

      bool at(std::string_view s) const {
        return input.substr(pos.offset).starts_with(s);
      }

      std::string slice(Location start) const {
        return std::string(input.substr(start.offset, pos.offset - start.offset));
      }

      void advance(std::size_t count = 1);
      bool take(std::string_view s);
      bool blanks();
      void until(std::string_view end, Location start, std::string what);
      Node styleDeclaration(bool restricted, int depth);
      void validateUtf8();
      void logicalLine();
      // Consume an opaque C++ token, leaving structural punctuation to the parser.
      bool opaque();
      [[noreturn]] void
      error(Location start, std::string message, std::string code = "LBX1000") const;
  };
}  // namespace lbx
