#include <emscripten/bind.h>
#include <lbx/compiler.h>

namespace {
  using emscripten::val;

  lbx::Profile profile(const std::string& name) {
    if (name == "core") return lbx::Profile::core;
    if (name == "ladybyte") return lbx::Profile::ladybyte;
    val::global("TypeError").new_(std::string("Expected core or ladybyte")).throw_();
  }

  val diagnostic(const lbx::Diagnostic& error, const std::string& file) {
    return val::global("JSON").call<val>("parse", error.json(file));
  }

  val check(const std::string& source, const std::string& file, const std::string& name) {
    auto errors = val::array();
    for (const auto& error : lbx::checkSyntax(source, profile(name))) {
      errors.call<void>("push", diagnostic(error, file));
    }
    return errors;
  }

  val compile(const std::string& source, const std::string& file, const std::string& name) {
    auto result = val::object();
    try {
      result.set("code", lbx::generate(lbx::parse(source, false, profile(name)), file));
    } catch (const lbx::Diagnostic& error) {
      result.set("error", diagnostic(error, file));
    }
    return result;
  }
}

EMSCRIPTEN_BINDINGS(lbx) {
  emscripten::function("check", &check);
  emscripten::function("compile", &compile);
}
