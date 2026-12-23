#include <cstdint>
#include <cstdlib>
#include <lbx/compiler.h>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  std::string_view input(reinterpret_cast<const char*>(data), size);
  for (auto profile : {lbx::Profile::core, lbx::Profile::ladybyte}) {
    auto result = lbx::parseTolerant(input, profile);
    std::string recovered;
    for (const auto& token : lbx::tokenize(input, result.unit)) {
      recovered += token.spelling;
    }
    if (recovered != input) {
      std::abort();
    }
    if (result.diagnostics.empty()) {
      auto mapped = lbx::generateMapped(result.unit);
      if (mapped.code != lbx::generate(lbx::parse(input, false, profile))) {
        std::abort();
      }
    }
  }
  return 0;
}
