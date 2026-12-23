#include <catch2/catch_test_macros.hpp>
#include <lbx/compiler.h>
using namespace lbx;

static void lossless(std::string_view source, const Node& unit) {
  std::string recovered;
  for (const auto& token : tokenize(source, unit)) {
    REQUIRE(token.range.begin.offset == recovered.size());
    recovered += token.spelling;
    REQUIRE(token.range.end.offset == recovered.size());
  }
  CHECK(recovered == std::string(source));
}

TEST_CASE("Structured tokens retain trivia, directives, attributes and spelling") {
  std::string source = "#define X 1\r\nreturn <A label = 'a&amp;b' enabled>  "
                       "<!-- ignored -->  text  here { /* ignored */ }{f(X)}</A>;";
  auto tree = parse(source);
  lossless(source, tree);
  auto tokens = tokenize(source, tree);
  REQUIRE(tokens.front().kind == "directive");
  CHECK(dumpTokens(source, tree).contains("a&amp;b"));
  CHECK(generate(tree).contains("a&b"));
}

TEST_CASE("Partial trees survive incomplete edits and recovery always advances") {
  for (auto broken :
    {"<A>", "<A", "<A foo=", "<A x={f(", "<A></B>", "<A x='", "<A x={1 /", "<!--"}) {
    std::string source =
      "auto first = <B/>;\nreturn " + std::string(broken) + "\nauto last = <C/>;";
    auto result = parseTolerant(source);
    REQUIRE_FALSE(result.diagnostics.empty());
    CHECK(dump(result.unit).contains("element \"B\""));
    CHECK(dump(result.unit).contains("element \"C\""));
    CHECK_THROWS_AS(generate(result.unit), std::invalid_argument);
    lossless(source, result.unit);
  }
  std::string repeated;
  for (int i = 0; i < 200; i++) {
    repeated += "return <A x=>;\n";
  }
  auto result = parseTolerant(repeated);
  CHECK(result.diagnostics.size() == 100);
  lossless(repeated, result.unit);
}

TEST_CASE("Generated spans cover every byte and map embedded C++ and normalized text") {
  std::string source =
    "auto a = <Box<T> title='x&amp;y' count={x + 1}>\r\n   α    β &lt; </Box<T>>;";
  auto tree = parse(source);
  auto [code, map] = generateMapped(tree, {"input.lbx"});
  CHECK(code == generate(tree, "input.lbx"));
  std::size_t cursor = 0;
  for (const auto& s : map.segments) {
    CHECK(s.generated.begin == cursor);
    REQUIRE(s.generated.end > cursor);
    cursor = s.generated.end;
    if (s.original) {
      CHECK(s.original->end <= source.size());
    }
  }
  CHECK(cursor == code.size());
  CHECK_FALSE(map.toOriginal(0));
  CHECK_FALSE(map.toOriginal(code.find("Props")));
  REQUIRE(map.toGenerated(source.find("Box")).size() == 2);
  for (auto spelling : {"auto a", "title", "count", "x + 1", "α", "β"}) {
    auto r = map.toOriginal(code.find(spelling));
    REQUIRE(r);
    CHECK(r->begin == source.find(spelling));
  }
  auto entity = map.toOriginal(code.find('&'));
  REQUIRE(entity);
  CHECK(entity->begin == source.find("&amp;"));
  CHECK(entity->end == entity->begin + 5);
  auto space = map.toOriginal(code.find(" β"));
  REQUIRE(space);
  CHECK(space->end - space->begin == 4);
  auto ranges = map.toGenerated(ByteRange{source.find("x +"), source.find("x +") + 3});
  REQUIRE(ranges.size() == 1);
  CHECK(code.substr(ranges.front().begin, 3) == "x +");
  CHECK(map.json("input.lbx").contains("\"original\":null"));
  CHECK(generateMapped(tree, {"input.lbx", false}).code == generate(tree));
}

TEST_CASE("Ladybyte methods map to their attribute names") {
  std::string source = "return <Label bind:text={state}/>;";
  auto [code, map] = generateMapped(parse(source, false, Profile::ladybyte));
  auto r = map.toOriginal(code.find("bindText"));
  REQUIRE(r);
  CHECK(r->begin == source.find("bind:text"));
  CHECK(r->end - r->begin == 9);
}

TEST_CASE("Template names remain whole even when arguments contain comment markers") {
  auto source = R"(return <Tag<"//"> key='a'></Tag<"//">>;)";
  auto unit = parse(source);
  lossless(source, unit);
  auto tokens = tokenize(source, unit);
  CHECK(tokens[2].kind == "component");
  CHECK(tokens[2].spelling == "Tag<\"//\">");
}
