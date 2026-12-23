#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <lbx/compiler.h>
#include <sstream>

static std::string read(std::string_view name) {
  std::ifstream file(std::filesystem::path(__FILE__).parent_path() / name);
  REQUIRE(file.good());
  return {std::istreambuf_iterator<char>(file), {}};
}

TEST_CASE("Section 17 core examples lower to ordinary C++") {
  CHECK(lbx::generate(lbx::parse(read("valid/examples.lbx"))) == read("valid/examples.expected"));
}

TEST_CASE("Every invalid example is rejected independently and together") {
  auto source = read("invalid/examples.lbx");
  std::istringstream lines(source);
  std::size_t count = 0;
  for (std::string line; std::getline(lines, line); ++count) {
    INFO(line);
    CHECK_THROWS_AS(lbx::parse(line), lbx::Diagnostic);
  }
  CHECK(lbx::checkSyntax(source).size() == count);
}
