#include <catch2/catch_test_macros.hpp>
#include <lbx/compiler.h>

TEST_CASE("Truncation and delimiter mutations preserve all bytes") {
  const std::string seed = "auto v = <Box name='a&amp;b' data={f(\"}\")}><!-- test -->"
                           "<T<1'000> />{x ? <A/> : <B/>}</Box>;\r\nreturn <X/>;";
  REQUIRE(lbx::checkSyntax(seed).empty());
  auto verify = [](const std::string& input) {
    auto result = lbx::parseTolerant(input);
    std::string spelling;
    for (const auto& token : lbx::tokenize(input, result.unit)) {
      spelling += token.spelling;
    }
    REQUIRE(spelling == input);
    if (result.diagnostics.empty()) {
      auto output = lbx::generateMapped(result.unit);
      CHECK(output.code == lbx::generate(lbx::parse(input)));
    }
  };
  for (std::size_t i = 0; i < seed.size(); ++i) {
    verify(seed.substr(0, i));
    for (char c : std::string_view("<>{}/'\"&\n")) {
      auto input = seed;
      input[i] = c;
      verify(input);
    }
  }
}

TEST_CASE("Removing markup delimiters never fuses C++ tokens") {
  CHECK(lbx::generate(lbx::parse("return<A/>;")) == "return A();");
  CHECK(lbx::generate(lbx::parse("co_return<></>;")) == "co_return Fragment();");
  CHECK(lbx::generate(lbx::parse("auto x=b?<A/>:<::B/>;")) == "auto x=b?A(): ::B();");
}
