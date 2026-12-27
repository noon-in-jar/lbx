#include <catch2/catch_test_macros.hpp>
#include <lbx/compiler.h>
using namespace lbx;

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
  auto tree = parse(source, false, Profile::ladybyte);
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
  CHECK_THROWS_AS(parse("return <Button text='a'>b</Button>;", false, Profile::ladybyte),
    Diagnostic);
  CHECK_THROWS_AS(parse("return <Label bind:unknown={x}/>;", false, Profile::ladybyte), Diagnostic);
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
  auto tree = parse(source, false, Profile::ladybyte);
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
    CHECK_THROWS_AS(parse(invalid, false, Profile::ladybyte), Diagnostic);
  }
}

TEST_CASE("Core preserves ordinary properties and child arguments even on widget names") {
  CHECK(generate(parse("return <><Button text='a' key={1}>b{2}</Button></>;"))
    == "return Fragment(Button(ButtonProps{.text = \"a\", .key = (1)}, \"b\", (2)));");
  CHECK(generate(parse("return <Panel props={make()}>a<!-- split -->b</Panel>;"))
    == "return Panel((make()), \"a\", \"b\");");
  CHECK(generate(parse("return <A class='card'/>;")) == "return A(AProps{.classes = \"card\"});");
  CHECK(generate(parse("return <Image onClick={f} />;"))
    == "return Image(ImageProps{.onClick = (f)});");
}

TEST_CASE("Core rejects extensions and conflicting property forms") {
  for (auto input : {"return <A class classes/>;",
         "return <A classes class/>;",
         "return <A props/>;",
         "return <A props='p'/>;",
         "return <A props={p} x/>;",
         "return <A x props={p}/>;",
         "return <A props={p} key={1}/>;",
         "return <A on:Click={f}/>;",
         "return <A bind:value={v}/>;",
         "@style \"app://main.css\";"}) {
    INFO(input);
    CHECK_THROWS_AS(parse(input), Diagnostic);
    CHECK_FALSE(checkSyntax(input).empty());
  }
  auto source = "return <A props={p} key={1}/>;";
  CHECK(generate(parse(source, false, Profile::ladybyte)) == "return auto(A((p)).key((1)));");
}

TEST_CASE("The documented markup nesting limit is inclusive") {
  std::string nested = "<A/>";
  for (int i = 1; i < 256; ++i) {
    nested = "<>" + nested + "</>";
  }
  CHECK_NOTHROW(generate(parse("return " + nested + ";")));
  CHECK_THROWS_AS(parse("return <>" + nested + "</>;"), Diagnostic);
}

TEST_CASE("UTF-8 validation covers protected regions and reports byte positions") {
  CHECK(generate(parse("return <A>é 🌱</A>;")) == "return A(\"é 🌱\");");
  for (auto bytes :
    {"\x80", "\xc0\xaf", "\xe0\x80\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xf0\x9f"}) {
    auto errors = checkSyntax(std::string("int x;\r\n// é") + bytes);
    REQUIRE(errors.size() == 1);
    CHECK(errors.front().range.begin.line == 2);
    CHECK(errors.front().range.begin.column == 6);
    CHECK(errors.front().message.contains("UTF-8"));
  }
}

TEST_CASE("Source positions use bytes and convert to UTF-16 at scalar boundaries") {
  SourceFile file("test.lbx", "é🌱\r\nβ\n");
  CHECK(file.location(6).column == 7);
  CHECK(file.utf16(6).character == 3);
  CHECK(file.utf16(7).character == 3);
  CHECK(file.offset({0, 3}) == 6);
  CHECK(file.offset({1, 1}) == 10);
  CHECK(file.utf16(11).line == 2);
  CHECK_THROWS_AS(file.utf16(1), std::out_of_range);
  CHECK_THROWS_AS(file.offset({0, 2}), std::out_of_range);
  CHECK_THROWS_AS(file.offset({1, 2}), std::out_of_range);
}

TEST_CASE("Mismatches include a related range and a local fix") {
  auto errors = checkSyntax("return <A></B>;");
  REQUIRE(errors.size() == 1);
  auto& d = errors.front();
  CHECK(d.code == "LBX1002");
  REQUIRE(d.notes.size() == 1);
  CHECK(d.notes.front().range.begin.offset == 7);
  REQUIRE(d.fix);
  CHECK(d.fix->replacement == "</A>");
  CHECK(d.json("a\".lbx").contains("\"range\":[10,14]"));
}


TEST_CASE("Ladybyte semantic containers lower to builders without changing the core") {
  for (const std::string tag : {"Div", "Span", "Address", "Article", "Aside", "Footer",
         "Header", "Hgroup", "Main", "Nav", "Section", "Search", "Figure", "Figcaption"}) {
    INFO(tag);
    const auto source = "return <" + tag + " id='node' class='semantic' css='padding:2px'"
      " bind:visible={shown} key={1}>Text<Label/></" + tag + ">;";
    const auto out = generate(parse(source, false, Profile::ladybyte));
    CHECK(out.contains(tag + "(::ladybyte::ui::declarative::Label(\"Text\"), Label())"));
    CHECK(out.contains(".id(\"node\").classes(\"semantic\").css(\"padding:2px\")"));
    CHECK(out.contains(".bindVisible((shown)).key((1))"));
    CHECK_FALSE(out.contains(tag + "Props"));
    const auto core = generate(parse("return <" + tag + " id='node'>Text</" + tag + ">;"));
    CHECK(core.contains(tag + "Props{.id = \"node\"}"));
    for (auto prefix : {"::ladybyte::ui::declarative::", "ladybyte::ui::declarative::"}) {
      const auto q = std::string(prefix) + tag;
      CHECK(generate(parse("return <" + q + " id='node'/>;", false, Profile::ladybyte))
        == "return auto(" + q + "().id(\"node\"));");
    }
    const auto custom = generate(parse("return <sample::" + tag + " id='node'>Text</sample::"
      + tag + ">;", false, Profile::ladybyte));
    CHECK(custom.contains("sample::" + tag + "Props{.id = \"node\"}"));
    CHECK_FALSE(custom.contains("declarative::Label"));
  }
}

TEST_CASE("Ladybyte semantic tags stay inside the component scope; custom names do not") {
  const auto source = R"(auto view() {
@style scoped "app://local.css";
return <Main id="page"><Section class="card"><Span>Text</Span>
  <sample::Section title="Custom"/>
</Section></Main>;
})";
  const auto out = generate(parse(source, false, Profile::ladybyte));
  CHECK(out.contains("withStyles(auto(Main(auto(Section(Span(::ladybyte::ui::declarative::Label(\"Text\"))"));
  CHECK(out.contains("withStyles(sample::Section(sample::SectionProps{.title = \"Custom\"}), {}, {})"));
  CHECK_FALSE(out.contains("withStyles(auto(Section("));
  CHECK_FALSE(out.contains("withStyles(Span("));
  CHECK_THROWS_AS(parse("return <Main visible bind:visible={shown}/>;", false, Profile::ladybyte),
    Diagnostic);
}


TEST_CASE("Ladybyte document metadata lowers separately from visual styles") {
  const auto source = R"(void setup() {
@style scoped "app://main.css";
context.setHead(<Head><Title>Ladybyte</Title><Meta name="description" content="Hello"/>
<Base href="app://styles/"/><Link rel="stylesheet" href="main.css"/>
<Style>{cssText}</Style></Head>);
return <Main/>;
})";
  auto code = generate(parse(source, false, Profile::ladybyte));
  CHECK(code.contains("Head(Title(\"Ladybyte\")"));
  CHECK(code.contains("Meta().name(\"description\").content(\"Hello\")"));
  CHECK(code.contains("Base().href(\"app://styles/\")"));
  CHECK(code.contains("Link().rel(\"stylesheet\").href(\"main.css\")"));
  CHECK(code.contains("Style((cssText))"));
  CHECK_FALSE(code.contains("withStyles(Head("));
  CHECK(code.contains("withStyles(Main()"));
  CHECK(generate(parse("return <custom::Title name='title'/>;", false, Profile::ladybyte))
    == "return custom::Title(custom::TitleProps{.name = \"title\"});");
  CHECK(generate(parse("return <Meta name='description'/>;"))
    == "return Meta(MetaProps{.name = \"description\"});");
}

TEST_CASE("Ladybyte Window, Body and text block widgets lower to shared builders") {
  const auto source = "return <Window id='app'><Body><H1>Hello</H1><P>One {text}</P><Pre text={literal}/><Blockquote>Quote</Blockquote><Br/><Hr/></Body></Window>;";
  const auto out = generate(parse(source, false, Profile::ladybyte));
  CHECK(out.contains("Window(Body(H1("));
  CHECK(out.contains("P(::std::string{}"));
  CHECK(out.contains(".text((literal))"));
  CHECK(out.contains("Br(), Hr()"));
  CHECK_FALSE(out.contains("Props"));
  CHECK(generate(parse("return <Window id='app'/>;")).contains("WindowProps"));
  CHECK(generate(parse("return <example::P id='app'/>;", false, Profile::ladybyte)).contains("example::PProps"));
  CHECK_THROWS_AS(parse("return <Window><P>wrong</P></Window>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Window><Body/><Body/></Window>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <H2 text='one'>two</H2>;", false, Profile::ladybyte), Diagnostic);
  CHECK(generate(parse("return <P>before<Strong>bold</Strong></P>;", false, Profile::ladybyte)).contains("RichText::mark"));
  CHECK_THROWS_AS(parse("return <Br>text</Br>;", false, Profile::ladybyte), Diagnostic);
}


TEST_CASE("Ladybyte Style preserves literal CSS and creates a nearest component scope") {
  const auto source = R"LBX(return <Panel class="player">
    <Style>/* CSS with </Style> inside a comment */
      .player { padding: 16px; }
      Button { border-radius: 8px; }
    </Style>
    <Button>Play</Button>
    <Nested/>
    <Panel><Style>Button { color: red; }</Style><Button>Local</Button></Panel>
  </Panel>;)LBX";
  const auto tree = parse(source, false, Profile::ladybyte);
  const auto code = generate(tree);
  CHECK(code.contains("inlineStyleSource(\"/* CSS with </Style> inside a comment */"));
  CHECK(code.contains("Button { border-radius: 8px; }"));
  CHECK(code.contains("withStyles(Nested(), {}, {})"));
  CHECK(code.contains("inlineStyleSource(\"Button { color: red; }\")"));
  CHECK_FALSE(code.contains("Panel(Style("));
  const auto global = generate(parse("return <Head><Style>Button { color: red; }</Style></Head>;",
    false, Profile::ladybyte));
  CHECK(global.contains("Head(Style(\"Button { color: red; }\"))"));
  CHECK_FALSE(global.contains("inlineStyleSource"));
  CHECK_THROWS_AS(parse("return <Panel><Style>{css}</Style></Panel>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <custom::Player><Style>Button { color: red; }</Style></custom::Player>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Panel><Style text=\"x\"/></Panel>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Panel><Style>Button {color:red;}</Panel>;", false, Profile::ladybyte), Diagnostic);
  CHECK(generate(parse("return <Style>text</Style>;")) == "return Style(\"text\");");
}

TEST_CASE("Ladybyte contextual inline nodes preserve text and reject widget children") {
  const auto code = generate(parse("return <P>Hello <Strong>bold <Em>{word}</Em></Strong> text <Bdi dir='rtl'>שלום</Bdi><Br/><Wbr/><Abbr title='abc'>A</Abbr></P>;", false, Profile::ladybyte));
  CHECK(code.contains("\"Hello \""));
  CHECK(code.contains("\"bold \""));
  CHECK(code.contains("\" text \""));
  CHECK(code.contains("InlineTag::Bdi"));
  CHECK(code.contains("InlineTag::Wbr"));
  CHECK(code.contains("::std::string(\"rtl\")"));
  CHECK(code.contains("::std::string(\"abc\")"));
  CHECK_FALSE(code.contains("StrongProps"));
  for (auto invalid : {"<P><Strong><Button/></Strong></P>", "<P><Br>text</Br></P>",
      "<P><Wbr><Em/></Wbr></P>", "<P><Bdo>text</Bdo></P>", "<P><Bdo dir='auto'>text</Bdo></P>",
      "<P><Strong onclick='x'>text</Strong></P>", "<P text='conflict'><Em>x</Em></P>"}) {
    CHECK_THROWS_AS(parse(std::string("return ") + invalid + ";", false, Profile::ladybyte), Diagnostic);
  }
  CHECK(generate(parse("return <Span>plain</Span>;", false, Profile::ladybyte)).contains("Span(::ladybyte::ui::declarative::Label("));
  CHECK(generate(parse("return <Strong>plain</Strong>;")).contains("Strong("));
}


TEST_CASE("Ladybyte Ruby, Rt and Rp preserve contextual Unicode phrasing") {
  auto code = generate(parse("return <P><Ruby>漢<Rp>(</Rp><Rt>かん</Rt><Rp>)</Rp>字<Rt>{reading}</Rt></Ruby>!</P>;",
    false, Profile::ladybyte));
  CHECK(code.contains("InlineTag::Ruby"));
  CHECK(code.contains("InlineTag::Rt"));
  CHECK(code.contains("InlineTag::Rp"));
  CHECK(code.contains("(reading)"));
  for (auto invalid : {"<P><Rt>reading</Rt></P>", "<P><Strong><Rp>(</Rp></Strong></P>",
      "<P><Ruby>base</Ruby></P>", "<P><Ruby><Rt>reading</Rt></Ruby></P>",
      "<P><Ruby>base<Br/><Rt>reading</Rt></Ruby></P>",
      "<P><Ruby>base<Rt><Ruby>x<Rt>y</Rt></Ruby></Rt></Ruby></P>",
      "<P><Ruby>base<Rp>(</Rp></Ruby></P>"}) {
    CHECK_THROWS_AS(parse(std::string("return ") + invalid + ";", false, Profile::ladybyte), Diagnostic);
  }
  CHECK(generate(parse("return <Ruby>plain</Ruby>;")).contains("Ruby("));
}

TEST_CASE("Ladybyte inline anchors preserve href and reject nested links") {
  const auto code = generate(parse("return <P onLinkActivated={open}>hello <A href={target}><Em>world</Em></A></P>;", false, Profile::ladybyte));
  CHECK(code.contains("InlineTag::A"));
  CHECK(code.contains("onLinkActivated"));
  CHECK(code.contains("target"));
  auto rubyLink = generate(parse("return <P><A href='word'><Ruby>漢<Rt>かん</Rt></Ruby></A></P>;", false, Profile::ladybyte));
  CHECK(rubyLink.contains("InlineTag::A"));
  CHECK(rubyLink.contains("InlineTag::Ruby"));
  CHECK_THROWS_AS(parse("return <P><Ruby><A href='x'>漢</A><Rt>かん</Rt></Ruby></P>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <P><Ruby>漢<Rt><A href='x'>かん</A></Rt></Ruby></P>;", false, Profile::ladybyte), Diagnostic);
  for (auto invalid : {"<P><A>missing</A></P>", "<P><A href='x'><Strong><A href='y'>nested</A></Strong></A></P>"}) {
    CHECK_THROWS_AS(parse(std::string("return ") + invalid + ";", false, Profile::ladybyte), Diagnostic);
  }
  CHECK(generate(parse("return <A href='x'>element</A>;")).contains("A("));
}

TEST_CASE("Ladybyte inline CSS attributes lower to retained inline metadata") {
  const auto code = generate(parse("return <P><Strong id='word' class='vocab'><Span style={css}>A</Span></Strong></P>;", false, Profile::ladybyte));
  CHECK(code.contains("InlineTag::Strong"));
  CHECK(code.contains("InlineTag::Span"));
  CHECK(code.contains("{\"id\", ::std::string(\"word\")}"));
  CHECK(code.contains("{\"class\", ::std::string(\"vocab\")}"));
  CHECK(code.contains("{\"style\", ::std::string((css))}"));
  CHECK_FALSE(code.contains(".id("));
  CHECK_FALSE(code.contains(".css("));
  CHECK_THROWS_AS(parse("return <P><Span style>A</Span></P>;", false, Profile::ladybyte), Diagnostic);
}

TEST_CASE("Styled inline links can contain styled Ruby annotations") {
  const auto code = generate(parse("return <P><A href='word' class='term' style='--ink:red'><Ruby id='vocab'>漢<Rt style='color:var(--ink)'>かん</Rt></Ruby></A></P>;", false, Profile::ladybyte));
  CHECK(code.contains("InlineTag::A"));
  CHECK(code.contains("InlineTag::Ruby"));
  CHECK(code.contains("InlineTag::Rt"));
  CHECK(code.contains("color:var(--ink)"));
}

TEST_CASE("Ladybyte semantic lists lower without interfering with command menus") {
  auto code = generate(parse("return <Main><Ol><Li>First</Li><Li><Ul><Li>Nested</Li></Ul></Li></Ol><Menu id='list'><Li>Action</Li></Menu><Dl><Dt>Term</Dt><Dd>Value</Dd></Dl></Main>;", false, Profile::ladybyte));
  CHECK(code.contains("Ol(Li("));
  CHECK(code.contains("::ladybyte::ui::declarative::ListMenu(Li("));
  CHECK(code.contains("Dl(Dt("));
  CHECK_FALSE(code.contains("LiProps"));
  code = generate(parse("return <MenuBar><Menu title='File'><MenuItem label='Open'/></Menu></MenuBar>;", false, Profile::ladybyte));
  CHECK(code.contains("MenuBar(Menu("));
  CHECK(code.contains("MenuItem("));
  CHECK_FALSE(code.contains("ListMenu("));
  CHECK_FALSE(generate(parse("return <Menu>{title}</Menu>;", false, Profile::ladybyte)).contains("ListMenu("));
  CHECK_THROWS_AS(parse("return <Ul><Label>Invalid</Label></Ul>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Dl><Li>Invalid</Li></Dl>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Ol>Bare text</Ol>;", false, Profile::ladybyte), Diagnostic);
  CHECK(generate(parse("return <Ul id='custom'><Li/></Ul>;")).contains("UlProps"));
}

TEST_CASE("Ladybyte form composition uses existing label and control builders") {
  auto code = generate(parse("return <Form><Fieldset><Legend>Account</Legend><Label for='user'>Username</Label><TextInput id='user' name='username'/><Output>OK</Output></Fieldset><Meter value={0.5}/><Button role={ButtonRole::Submit}>Go</Button></Form>;", false, Profile::ladybyte));
  CHECK(code.contains("Form(Fieldset(Legend("));
  CHECK(code.contains(".labelFor("));
  CHECK(code.contains(".formName("));
  CHECK(code.contains("Output("));
  CHECK(code.contains("Meter()"));
  CHECK(code.contains(".role("));
  CHECK_THROWS_AS(parse("return <Form><Panel><Form/></Panel></Form>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Fieldset><TextInput/><Legend>Late</Legend></Fieldset>;", false, Profile::ladybyte), Diagnostic);
}

TEST_CASE("Ladybyte contextual select choices and datalist lower as values") {
  auto code = generate(parse("return <Panel><Select selectedIndex={1}><Option value='de'>German</Option><Optgroup label='Other' disabled><Option>French</Option></Optgroup></Select><TextInput><Datalist><Option value='Berlin'>Berlin</Option></Datalist></TextInput></Panel>;", false, Profile::ladybyte));
  CHECK(code.contains("Option(\"German\")"));
  CHECK(code.contains(".value(\"de\")"));
  CHECK(code.contains("Optgroup(Option(\"French\"))"));
  CHECK(code.contains("Datalist("));
  CHECK_FALSE(code.contains("OptionProps"));
  CHECK_THROWS_AS(parse("return <Panel><Option>Invalid</Option></Panel>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Select><Optgroup><Optgroup/></Optgroup></Select>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <TextInput><Datalist/><Datalist/></TextInput>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <Select items={items}><Option/></Select>;", false, Profile::ladybyte), Diagnostic);
  CHECK_THROWS_AS(parse("return <TextArea><Datalist/></TextArea>;", false, Profile::ladybyte), Diagnostic);
}

TEST_CASE("Ladybyte validates semantic table content and lowers span and scope") {
  auto code=generate(parse("return <Table><Caption>Words</Caption><Colgroup><Col span='2'/></Colgroup><Thead><Tr><Th scope='col' colspan='2'>Head</Th></Tr></Thead><Tbody><Tr><Td>Word</Td><Td>Value</Td></Tr></Tbody><Tfoot><Tr><Td colspan={2}>End</Td></Tr></Tfoot></Table>;",false,Profile::ladybyte));
  CHECK(code.contains("Table(")); CHECK(code.contains("Colgroup("));
  CHECK(code.contains(".columnSpan(2)")); CHECK(code.contains(".headerScope(\"col\")"));
  CHECK_THROWS_AS(parse("return <Panel><Td/></Panel>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Table><Tbody/><Caption/></Table>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Table><Tr/><Tbody/></Table>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Table><Thead><Td/></Thead></Table>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Table><Tr><Td colspan='0'/></Tr></Table>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Table><Tr><Td rowspan='2'/></Tr></Table>;",false,Profile::ladybyte),Diagnostic);
}

TEST_CASE("Ladybyte details and summary compile semantic disclosure bindings") {
  auto code=generate(parse("return <Details bind:open={state}><Summary>Answer</Summary><P>Body</P></Details>;",false,Profile::ladybyte));
  CHECK(code.contains("Details("));CHECK(code.contains("Summary("));CHECK(code.contains("bindOpen("));
  CHECK_THROWS_AS(parse("return <Panel><Summary>Bad</Summary></Panel>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Details><P/><Summary>Late</Summary></Details>;",false,Profile::ladybyte),Diagnostic);
}

TEST_CASE("Ladybyte recognizes Popover scoped styles and existing open binding") {
  auto code=generate(parse("return <Popover bind:open={open}><Style>Popover {padding:4px}</Style><Label>Content</Label></Popover>;",false,Profile::ladybyte));
  CHECK(code.contains("Popover("));CHECK(code.contains(".bindOpen("));CHECK(code.contains("withStyles("));
}

TEST_CASE("Ladybyte Picture and Source lower to responsive image builders") {
  const auto code=generate(parse("return <Picture src='app://fallback.png' alt='Cover'><Source media='(min-width: 700px)' srcset='app://wide.png 1x, app://wide2.png 2x'/></Picture>;",false,Profile::ladybyte));
  CHECK(code.contains("Picture(auto(Source().media("));
  CHECK(code.contains(".srcset("));
  CHECK(code.contains(".src("));
  CHECK_THROWS_AS(parse("return <Panel><Source srcset='app://a.png'/></Panel>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Picture><Source/></Picture>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Picture><Source srcset='app://a.png'>oops</Source></Picture>;",false,Profile::ladybyte),Diagnostic);
  CHECK_THROWS_AS(parse("return <Picture><Button>Bad</Button></Picture>;",false,Profile::ladybyte),Diagnostic);
}
