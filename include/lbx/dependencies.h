#pragma once
#include <filesystem>
#include <lbx/diagnostic.h>
#include <lbx/profile.h>
#include <stdexcept>
#include <vector>

namespace lbx {
  struct DependencyError : std::runtime_error {
      std::filesystem::path file;
      Diagnostic diagnostic;

      DependencyError(const std::filesystem::path& path,
        const Diagnostic& issue,
        std::string_view text)
        : std::runtime_error(issue.format(path.string(), text)),
          file(path),
          diagnostic(issue) {
      }
  };

  /// Collect local literal include dependencies recursively, in discovery order.
  /// @throws std::runtime_error for unreadable files or unresolved unconditional LBX includes.
  std::vector<std::filesystem::path> dependencies(const std::filesystem::path& input,
    const std::vector<std::filesystem::path>& directories,
    Profile profile = Profile::core);
}  // namespace lbx
