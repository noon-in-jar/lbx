#include <ladybyte/lbx/compiler.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte::lbx;

TEST_CASE("Native expressions and directives survive scanning byte for byte") {
  auto source = R"src(#include <vector>
#define MACRO(x) \
  (x)
std::vector<std::string> values;
if (a < b && b > c) process();
auto v = static_cast<int>(number);
auto text = u8R"raw(<Panel></Panel> " })raw";
auto n = 1'000;
// return <Label>
/* return <X />; */
auto ch = '}';
auto op = &T::operator<;
)src";
  CHECK(generate(parse(source)) == source);
}

TEST_CASE("Fragments preserve children and normalize markup text") {
  auto source = R"(return <><Panel visible id='a&amp;b'>
  <!-- note --> <Label>  A
  &lt; B  </Label> {} {/* ignore */}</Panel></>;)";
  auto tree = parse(source);
  auto out = generate(tree);
  CHECK(out.find("Fragment(") != std::string::npos);
  CHECK(out.find("Label(\"A < B\")") != std::string::npos);
  CHECK(out.find(".visible(true).id(\"a&b\")") != std::string::npos);
  CHECK(dumpTokens(source, tree).find("comment") != std::string::npos);
  CHECK(dump(tree).find("fragment") != std::string::npos);
  CHECK(generate(tree, "view.lbx").starts_with("#line 1 \"view.lbx\""));
}

TEST_CASE("C++ lambdas, templates and nested tags compose") {
  auto source = R"src(return <Panel>{If(a<b, [&, i = Item{3}] {
  // }
  auto text = R"d("} )d";
  return <ns::Item value={get<int>(i, '}') /* } */} />;
 })}</Panel>;)src";
  auto out = generate(parse(source));
  CHECK(out.find("If(a<b, [&, i = Item{3}]") != std::string::npos);
  CHECK(out.find("ns::ItemProps{.value = (get<int>(i, '}') /* } */)}") != std::string::npos);
}

TEST_CASE("Malformed input has source diagnostics") {
  for (auto input : {"return <Panel>",
         "return <A x x/>",
         "return <A x=1/>",
         "return <A x={}/>",
         "return <A x={abc/>",
         "return <A x='abc/>",
         "return <></A>",
         "return <A><1/></A>",
         "return <A>&bad;</A>",
         "return <A><!--"}) {
    INFO(input);
    CHECK_THROWS_AS(parse(input), Diagnostic);
  }
  std::string source = "return <Panel>\n  </Toolbar>;";
  try {
    parse(source);
    FAIL("accepted mismatched tags");
  } catch (const Diagnostic& d) {
    CHECK(d.range.begin.line == 2);
    CHECK(d.range.begin.column == 3);
    CHECK(d.format("x.lbx", source).find("x.lbx:2:3: error: mismatched closing tag")
      != std::string::npos);
  }
}

TEST_CASE("Attribute conflicts, boundaries and multiple errors are diagnosed") {
  CHECK(checkSyntax("return <1/>;\nreturn <B></C>;").size() == 2);
  CHECK_THROWS_AS(parse("return <Button text='a'>b</Button>;"), Diagnostic);
  CHECK_THROWS_AS(parse("return <Label bind:unknown={x}/>;"), Diagnostic);
  CHECK(
    generate(parse("return <Component<ns::Counter> />;")) == "return Component<ns::Counter>();");
  auto out = generate(parse("auto x =\n#if X\n<A/>\n#else\n<B/>\n#endif\n;"));
  CHECK(out.find("A()") != std::string::npos);
  CHECK(out.find("B()") != std::string::npos);
}

TEST_CASE("Runtime styles are distinct from includes and obey lexical scope") {
  auto source = R"(#include "a.h"
@style "app://main.css";
@style scoped "app://file.css";
auto view(){ @style scoped "app://local.css"; return <Label/>; }
auto other(){ return <Panel/>; })";
  auto tree = parse(source);
  CHECK(dumpTokens(source, tree).contains("scopedStyle"));
  auto code = generate(tree);
  CHECK(code.contains("#include \"a.h\""));
  CHECK(code.contains("withStyles(Label()"));
  CHECK(code.contains("withStyles(Panel()"));
  CHECK(code.find("local.css") == code.rfind("local.css"));
  CHECK(code.find("local.css") != code.npos);
  for (auto invalid : {"@style \"app://a.css\"",
         "@style scoped 123;",
         "@style \"bad\";",
         "void f(){@style \"app://x\";}"}) {
    CHECK_THROWS_AS(parse(invalid), Diagnostic);
  }
}
