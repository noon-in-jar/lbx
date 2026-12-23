#pragma once
#include <lbx/source.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lbx {
  enum class Severity {
    error,
    warning,
    note
  };

  struct DiagnosticNote {
      Range range;
      std::string message;
  };

  struct Fix {
      Range range;
      std::string replacement;
  };

  /// Syntax error thrown by parse. The caller supplies the input filename.
  struct Diagnostic {
      Range range;
      std::string message;
      std::string code = "LBX1000";
      Severity severity = Severity::error;
      std::vector<DiagnosticNote> notes{};
      std::optional<Fix> fix{};
      std::string json(std::string_view file) const;
      /// Format with a source excerpt and underline.
      std::string format(std::string_view file, std::string_view source) const;
  };
}  // namespace lbx
