#include <algorithm>
#include <stdexcept>

#include "frontend/scanner.h"

namespace lbx {
  namespace {
    struct Validator : Scanner {
        explicit Validator(std::string_view source)
          : Scanner(source) {
          validateUtf8();
        }
    };

    // The constructor validates every sequence before conversion.
    std::size_t width(unsigned char byte) {
      if (byte < 0x80) {
        return 1;
      }
      if (byte < 0xe0) {
        return 2;
      }
      return byte < 0xf0 ? 3 : 4;
    }
  }  // namespace

  SourceFile::SourceFile(std::string path, std::string text)
    : path_(std::move(path)),
      text_(std::move(text)) {
    Validator validate{text_};
    for (std::size_t i = 0; i < text_.size(); ++i) {
      if (text_[i] == '\n') {
        lines_.push_back(i + 1);
      }
    }
  }

  Location SourceFile::location(std::size_t offset) const {
    if (offset > text_.size()) {
      throw std::out_of_range("byte offset");
    }
    auto line = std::upper_bound(lines_.begin(), lines_.end(), offset);
    return {offset, static_cast<std::size_t>(line - lines_.begin()), offset - line[-1] + 1};
  }

  EditorPosition SourceFile::utf16(std::size_t offset) const {
    auto line = location(offset).line - 1;
    if (offset && offset < text_.size() && text_[offset] == '\n' && text_[offset - 1] == '\r') {
      --offset;
    }
    std::size_t units = 0;
    for (auto i = lines_[line]; i < offset;) {
      auto bytes = width(text_[i]);
      i += bytes;
      if (i > offset) {
        throw std::out_of_range("inside UTF-8 sequence");
      }
      units += bytes == 4 ? 2 : 1;
    }
    return {line, units};
  }

  std::size_t SourceFile::offset(EditorPosition position) const {
    auto i = lines_.at(position.line);
    auto end = position.line + 1 < lines_.size() ? lines_[position.line + 1] - 1 : text_.size();
    if (end < text_.size() && end > i && text_[end - 1] == '\r') {
      --end;
    }
    while (position.character) {
      if (i == end) {
        throw std::out_of_range("UTF-16 column");
      }
      auto bytes = width(text_[i]);
      if (bytes == 4 && position.character == 1) {
        throw std::out_of_range("inside surrogate pair");
      }
      position.character -= bytes == 4 ? 2 : 1;
      i += bytes;
    }
    return i;
  }
}  // namespace lbx
