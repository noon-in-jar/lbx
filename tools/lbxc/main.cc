// Written using AI. See README.md for scope and review notes.
#include <fstream>
#include <iostream>
#include <lbx/compiler.h>
namespace fs = std::filesystem;
using namespace lbx;

namespace {
  void save(const fs::path& path, const std::string& content) {
    if (path.has_parent_path()) {
      fs::create_directories(path.parent_path());
    }
    std::ofstream out(path, std::ios::binary);
    out << content;
    out.close();
    if (!out) {
      throw std::runtime_error("cannot write " + path.string());
    }
  }

  std::string escape(const fs::path& path) {
    std::string out;
    for (char c : path.generic_string()) {
      if (c == '#' || c == ' ') {
        out += '\\';
      }
      if (c == '$') {
        out += '$';
      }
      out += c;
    }
    return out;
  }
}  // namespace

int main(int argc, char** argv) {
  fs::path input, output, depfile, mapFile;
  bool json = false;
  std::vector<fs::path> dirs;
  Profile profile = Profile::core;
  bool check = false, tokens = false, ast = false, defer = false;
  std::string source;
  try {
    for (int i = 1; i < argc; ++i) {
      std::string arg = argv[i];
      auto value = [&] {
        if (++i == argc) {
          throw std::runtime_error("missing argument for " + arg);
        }
        return argv[i];
      };
      if (arg == "--help" || arg == "-h") {
        std::cout
          << "lbxc INPUT [-o OUTPUT] [-I DIR] [--depfile FILE] [--check] [--dump-tokens] "
             "[--profile core|ladybyte] [--dump-ast] [--defer-conditional] "
             "[--source-map FILE] [--diagnostics-format text|json] [--language-version VERSION]\n";
        return 0;
      }
      if (arg == "--version") {
        std::cout << "lbxc " << compilerVersion << " (LBX " << languageVersion << ")\n";
        return 0;
      }
      if (arg == "--source-map") {
        mapFile = value();
      } else if (arg == "--language-version") {
        if (languageVersion != value()) {
          throw std::runtime_error("unsupported LBX language version");
        }
      } else if (arg == "--diagnostics-format") {
        std::string format = value();
        if (format != "json" && format != "text") {
          throw std::runtime_error("unsupported diagnostic format");
        }
        json = format == "json";
      } else if (arg == "--profile") {
        std::string name = value();
        if (name == "core") {
          profile = Profile::core;
        } else if (name == "ladybyte") {
          profile = Profile::ladybyte;
        } else {
          throw std::runtime_error("unknown LBX profile: " + name);
        }
      } else if (arg == "-o") {
        output = value();
      } else if (arg == "-I") {
        dirs.emplace_back(value());
      } else if (arg.starts_with("-I")) {
        dirs.emplace_back(arg.substr(2));
      } else if (arg == "--depfile" || arg == "-MF") {
        depfile = value();
      } else if (arg == "--check") {
        check = true;
      } else if (arg == "--dump-tokens") {
        tokens = true;
      } else if (arg == "--dump-ast") {
        ast = true;
      } else if (arg == "--defer-conditional") {
        defer = true;
      } else if (arg.starts_with('-') || !input.empty()) {
        throw std::runtime_error("unexpected argument " + arg);
      } else {
        input = arg;
      }
    }
    if (input.empty()) {
      throw std::runtime_error("expected input file (try --help)");
    }
    if (!mapFile.empty() && (output.empty() || check)) {
      throw std::runtime_error("--source-map requires -o and translation");
    }
    std::vector<fs::path> destinations;
    for (auto& dest : {output, depfile, mapFile}) {
      if (dest.empty()) {
        continue;
      }
      for (const auto& other : destinations) {
        if (fs::weakly_canonical(fs::absolute(dest)) == fs::weakly_canonical(fs::absolute(other))
          || (fs::exists(dest) && fs::exists(other) && fs::equivalent(dest, other))) {
          throw std::runtime_error("output paths must be distinct");
        }
      }
      destinations.push_back(dest);
      if (fs::exists(dest) && fs::equivalent(input, dest)) {
        throw std::runtime_error("refusing to overwrite input");
      }
    }
    std::ifstream stream(input, std::ios::binary);
    if (!stream) {
      throw std::runtime_error("cannot open " + input.string());
    }
    source.assign(std::istreambuf_iterator<char>{stream}, {});
    if (check && !defer) {
      auto errors = checkSyntax(source, profile);
      for (auto& d : errors) {
        std::cerr << (json ? d.json(input.string()) : d.format(input.string(), source)) << '\n';
      }
      if (!errors.empty()) {
        return 1;
      }
    }
    auto tree = parse(source, defer, profile);
    if (tokens) {
      std::cout << dumpTokens(source, tree);
    }
    if (ast) {
      std::cout << dump(tree);
    }
    if (!depfile.empty() || !defer || !dirs.empty()) {
      auto files = dependencies(input, dirs, profile);
      if (!depfile.empty()) {
        if (output.empty() || check || depfile == output) {
          throw std::runtime_error("depfile requires a distinct -o output");
        }
        std::string rule = escape(output) + ":";
        for (auto& path : files) {
          rule += " " + escape(path);
        }
        save(depfile, rule + "\n");
      }
    }
    if (!check && !output.empty()) {
      if (mapFile.empty()) {
        save(output, generate(tree, input.generic_string()));
      } else {
        auto result = generateMapped(tree, {input.generic_string()});
        save(output, result.code);
        save(mapFile, result.map.json(input.generic_string()) + "\n");
      }
    } else if (!check && !tokens && !ast) {
      std::cout << generate(tree, input.generic_string());
    }
  } catch (const Diagnostic& d) {
    std::cerr << (json ? d.json(input.string()) : d.format(input.string(), source)) << '\n';
    return 1;
  } catch (const DependencyError& e) {
    std::cerr << (json ? e.diagnostic.json(e.file.string()) : e.what()) << '\n';
    return 1;
  } catch (const std::exception& e) {
    std::cerr << "lbxc: error: " << e.what() << '\n';
    return 1;
  }
}
