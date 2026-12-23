#include <algorithm>
#include <lbx/diagnostic.h>

#include "json.h"

namespace lbx {
  static std::string severityName(Severity severity) {
    if (severity == Severity::warning) {
      return "warning";
    }
    if (severity == Severity::note) {
      return "note";
    }
    return "error";
  }

  std::string Diagnostic::format(std::string_view file, std::string_view source) const {
    auto p = range.begin;
    auto start = p.offset - p.column + 1;
    auto line = source.substr(start, source.find('\n', start) - start);
    auto width = std::min(range.end.offset - p.offset, line.size() + 1 - p.column);
    auto result = std::string(file) + ":" + std::to_string(p.line) + ":" + std::to_string(p.column)
      + ": " + severityName(severity) + ": " + message + "\n" + std::string(line) + "\n"
      + std::string(p.column - 1, ' ') + "^" + std::string(width ? width - 1 : 0, '~');
    result += " [" + code + "]";
    for (const auto& note : notes) {
      result += "\n" + std::string(file) + ":" + std::to_string(note.range.begin.line) + ":"
        + std::to_string(note.range.begin.column) + ": note: " + note.message;
    }
    return result;
  }

  std::string Diagnostic::json(std::string_view file) const {
    using detail::jsonString;
    auto span = [](Range r) {
      return "[" + std::to_string(r.begin.offset) + "," + std::to_string(r.end.offset) + "]";
    };
    std::string result = "{\"file\":" + jsonString(file) + ",\"code\":" + jsonString(code)
      + ",\"severity\":" + jsonString(severityName(severity))
      + ",\"message\":" + jsonString(message) + ",\"range\":" + span(range) + ",\"notes\":[";
    for (const auto& note : notes) {
      if (&note != &notes.front()) {
        result += ",";
      }
      result += "{\"range\":" + span(note.range) + ",\"message\":" + jsonString(note.message) + "}";
    }
    result += "]";
    if (fix) {
      result += ",\"fix\":{\"range\":" + span(fix->range)
        + ",\"replacement\":" + jsonString(fix->replacement) + "}";
    }
    return result + "}";
  }
}  // namespace lbx
