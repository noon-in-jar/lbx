#include <fstream>
#include <lbx/dependencies.h>
#include <lbx/parser.h>
#include <set>

#include "frontend/scanner.h"

namespace lbx {
  namespace fs = std::filesystem;

  namespace {
    struct Include {
        std::string name;
        bool local, conditional;
        Range range;
    };

    class Includes : Scanner {
      public:
        explicit Includes(const std::string& source)
          : Scanner(source) {
        }

        std::vector<Include> read() {
          std::vector<Include> result;
          int depth = 0;
          while (!done()) {
            if (opaque()) {
              continue;
            }
            if (peek() >= '0' && peek() <= '9') {
              while (identifier(peek()) || peek() == '\'') {
                advance();
              }
              continue;
            }
            if (!take("#")) {
              advance();
              continue;
            }
            while (peek() == ' ' || peek() == '\t') {
              advance();
            }
            auto start = pos;
            while (identifier(peek())) {
              advance();
            }
            auto directive = slice(start);
            if (directive == "if" || directive == "ifdef" || directive == "ifndef") {
              ++depth;
            }
            if (directive == "endif" && depth) {
              --depth;
            }
            if (directive == "include") {
              while (peek() == ' ' || peek() == '\t') {
                advance();
              }
              bool local = take("\"");
              if (local || take("<")) {
                auto name = pos;
                while (!done() && peek() != '\n' && peek() != (local ? '"' : '>')) {
                  advance();
                }
                result.push_back({slice(name), local, depth != 0, {name, pos}});
              }
            }
            logicalLine();
          }
          return result;
        }
    };

    void directives(const Node& node, std::string& out) {
      if (node.kind == Kind::directive && node.value.starts_with("#")) {
        out.replace(node.range.begin.offset, node.value.size(), node.value);
      }
      for (auto& child : node.children) {
        directives(child, out);
      }
    }

    std::vector<Include>
    readIncludes(const fs::path& path, const std::string& source, Profile profile) {
      try {
        if (path.extension() == ".lbx" || path.extension() == ".lbxh") {
          // Mask markup (including apostrophes in text) without shifting diagnostics.
          std::string lines = source;
          for (auto& c : lines) {
            if (c != '\n') {
              c = ' ';
            }
          }
          directives(parse(source, true, profile), lines);
          return Includes(lines).read();
        }
        return Includes(source).read();
      } catch (const Diagnostic& d) {
        throw DependencyError(path, d, source);
      }
    }
  }  // namespace

  std::vector<fs::path>
  dependencies(const fs::path& input, const std::vector<fs::path>& directories, Profile profile) {
    std::vector<fs::path> files{fs::absolute(input).lexically_normal()};
    std::set<fs::path> seen{fs::canonical(input)};
    for (std::size_t i = 0; i < files.size(); ++i) {
      auto path = files[i];
      std::ifstream stream(path, std::ios::binary);
      if (!stream) {
        throw std::runtime_error("cannot read " + path.string());
      }
      std::string source(std::istreambuf_iterator<char>{stream}, {});
      for (auto& include : readIncludes(path, source, profile)) {
        auto dirs = directories;
        if (include.local) {
          dirs.insert(dirs.begin(), path.parent_path());
        }
        bool found = false;
        for (auto& dir : dirs) {
          auto candidate = dir / include.name;
          if (!fs::is_regular_file(candidate)) {
            continue;
          }
          found = true;
          if (seen.insert(fs::canonical(candidate)).second) {
            files.push_back(candidate.lexically_normal());
          }
          break;
        }
        if (!found && !include.conditional && fs::path(include.name).extension() == ".lbxh") {
          Diagnostic d{include.range, "missing LBX header " + include.name, "LBX1011"};
          throw DependencyError(path, d, source);
        }
      }
    }
    return files;
  }
}  // namespace lbx
