# LBX Language Specification

**Language version:** 0.1.0  
**Status:** Draft — proposed normative specification  
**Host language:** ISO C++23  
**Reference implementation:** `lbxc`  

## 1. Introduction

LBX is a framework-independent declarative markup extension for C++. It introduces markup expressions into C++ source files and translates those expressions into ordinary C++ expressions before compilation.

LBX is intended for constructing structured objects and composing components, including user interfaces, documents, HTML trees, SVG trees and other hierarchical data. It does not prescribe a rendering model, application framework, object ownership model or runtime.

For example:

```cpp
return <Card title="Welcome">
    <Text>Hello, world!</Text>
    <Action onClick={[] { greet(); }}>Continue</Action>
</Card>;
```

The meaning of `Card`, `Text` and `Action` is determined by the C++ declarations available at the expression's location and, where applicable, the selected integration profile. These are not built-in LBX elements.

### 1.1 Design goals

- Preserve C++ typing, overload resolution, templates, namespaces and interoperability.
- Provide a concise, composable syntax for hierarchical structures.
- Produce predictable, inspectable C++ without requiring a language-specific virtual machine.
- Keep language semantics independent of any particular UI framework or rendering target.
- Support separate compiler implementations and reusable developer tooling.
- Permit native and web integrations without requiring either platform in the language core.

### 1.2 Non-goals

LBX is not an XML document format, an HTML dialect, a replacement for C++, a reactive runtime, or a general C++-to-JavaScript compiler. It does not define a standard widget library or require a garbage collector, browser, graphics engine, CSS engine, event loop or network stack.

## 2. Conformance and terminology

The words **MUST**, **MUST NOT**, **SHOULD** and **MAY** indicate requirements, prohibitions, recommendations and permissions respectively. Examples and notes are informative unless explicitly stated otherwise.

- **Translation unit:** An LBX input containing ordinary C++ and optionally markup expressions.
- **Element:** A named markup expression representing a C++ construction or factory call.
- **Attribute:** A named input associated with an element.
- **Child:** A nested element, fragment, text value or embedded C++ expression.
- **Fragment:** An unnamed grouping of zero or more children.
- **Integration profile:** A documented set of framework-specific lowering rules or optional language extensions.
- **Lowering:** Translation of LBX constructs into equivalent C++ expressions.

An implementation conforms to the LBX 0.1 core if it accepts core syntax within its documented supported limits, rejects malformed core syntax with diagnostics, and produces C++ with the semantics defined in this document. The generated spelling and internal AST representation need not be identical to those of the reference compiler.

Acceptance by the LBX translator alone does not establish that the generated translation unit is valid C++. C++ semantic checking remains the responsibility of the host compiler.

## 3. Source files and translation model

### 3.1 File extensions

| Extension | Purpose |
| --- | --- |
| `.lbx` | C++ translation unit containing optional LBX expressions |
| `.lbxh` | C++ header containing optional LBX expressions |

Ordinary `.cc`, `.cpp`, `.h` and `.hpp` files may coexist with LBX files. A build system MAY support additional extensions.

### 3.2 Translation phases

1. Read the LBX source.
2. Recognize protected C++ regions and LBX markup boundaries.
3. Parse LBX constructs and produce diagnostics for invalid markup.
4. Lower markup according to the core rules and selected profile.
5. Pass the resulting C++ source through the ordinary C++ preprocessor and compiler.
6. Link the program using the host application's normal build process.

LBX translation occurs before ordinary C++ preprocessing. The translator MUST NOT require execution of embedded C++ expressions to translate them.

The reference tool `lbxc` is a host executable. In a cross-compilation build it runs on the build machine, even when its output is compiled for another architecture or WebAssembly.

### 3.3 Encoding and source positions

Portable LBX source MUST be UTF-8. Core markup identifiers use the ASCII identifier subset specified below. Text and quoted attribute values may contain Unicode characters. Their encoded content MUST be preserved except for specified whitespace normalization and entity decoding. The generated C++ compiler must be configured with a compatible source and execution encoding when required.

Implementations SHOULD accept LF and CRLF line endings. Source ranges SHOULD use half-open UTF-8 byte offsets, with zero-based offsets and one-based line and byte-column positions for human-readable diagnostics. Protocol adapters may convert these into their required position encoding.

## 4. Lexical structure

### 4.1 Identifiers and tag names

A markup identifier begins with an ASCII letter or underscore, followed by zero or more ASCII letters, digits or underscores. Names are case-sensitive.

A tag name consists of an optionally globally qualified C++ name, optionally followed by terminal template arguments:

```cpp
<Label />
<editor::Field />
<::components::Card />
<Component<Counter> />
<ui::List<Item> />
```

A tag name is not looked up by the LBX parser. The host C++ compiler resolves its meaning. Terminal template arguments MUST be lexically balanced; complex template expressions containing ambiguous comparison operators SHOULD be expressed through a C++ alias. A closing tag MUST match the opening name exactly, including its qualified and template spelling.

### 4.2 Protected C++ regions

The translator MUST NOT interpret apparent markup inside C++ string literals, character literals, raw strings, comments or preprocessor directive lines. It MUST preserve ordinary C++ regions without semantic modification.

```cpp
std::string markup = "<Button/>";
// <Panel /> is a comment.
std::vector<int> items;
bool less = a < b;
```

### 4.3 Markup recognition

LBX 0.1 uses a restricted lexical operand-boundary rule rather than parsing the entire C++ grammar. Markup may start after `return`, `co_return`, `co_yield`, `throw`, `=`, `(`, `{`, `,`, `?`, or a single `:`. An embedded child expression also starts in an operand position.

Whitespace and comments do not change the boundary. The opening `<` MUST immediately precede a valid identifier start, `::`, or `>` (a fragment). C++ multi-character operators and digraphs such as `<<`, `<=`, `<:` and `<%` are not markup delimiters; the explicit `<::Name` markup form remains supported at an operand boundary.

In other contexts, parenthesize the markup expression when necessary:

```cpp
return <Item />;
auto item = <Item />;
consume(<Item />);
auto result = condition ? <A /> : <B />;
auto value = transform + (<Item />);
```

A standalone markup expression at the start of a source file is not a supported core form. LBX does not guarantee disambiguation of every legal C++ token sequence; programs requiring ambiguous boundaries must use explicit parentheses or aliases.

## 5. Grammar

The following EBNF describes markup syntax. The surrounding C++ grammar is supplied by C++23. `cpp-expression-body` and `template-arguments` are scanner productions rather than context-free descriptions of C++.

```ebnf
identifier       = ( letter | "_" ), { letter | digit | "_" } ;
qualified-name   = [ "::" ], identifier, { "::", identifier } ;
tag-name         = qualified-name, [ template-arguments ] ;
attribute-name   = identifier ;

markup           = element | fragment ;
element          = "<", tag-name, { ws1, attribute }, ws,
                   ( "/>" | ">", { child }, "</", tag-name, ws, ">" ) ;
fragment         = "<>", { child }, "</>" ;
attribute        = attribute-name, [ ws, "=", ws, attribute-value ] ;
attribute-value  = quoted-string | expression ;
quoted-string    = '"', { double-quoted-char | entity }, '"'
                 | "'", { single-quoted-char | entity }, "'" ;
child            = markup | expression | text | markup-comment ;
expression       = "{", cpp-expression-body, "}" ;
markup-comment   = "<!--", comment-body, "-->" ;
entity           = "&lt;" | "&gt;" | "&amp;" | "&quot;" | "&apos;"
                 | "&#123;" | "&#125;" ;
ws               = { whitespace } ;
ws1              = whitespace, { whitespace } ;
```

`letter` is `A`–`Z` or `a`–`z`; `digit` is `0`–`9`. `whitespace` includes space, tab, LF, CR, vertical tab and form feed. `text` is a nonempty run of text content not crossing a markup or embedded-expression boundary. Quoted-character productions exclude the terminating quote and unescaped ampersands. Comment bodies end at the first `-->`.

Profiles MAY extend `attribute-name` with documented prefixes and suffixes, as described in section 12. The two tag names in a paired element must match; this constraint is not expressed by EBNF.

## 6. Elements and lowering

### 6.1 Basic elements

An element with no attributes or children lowers to a zero-argument C++ call:

```cpp
<Spacer />
<Spacer></Spacer>
```

Both lower to `Spacer()`. Self-closing tags and empty paired tags have equivalent core semantics.

### 6.2 Children

The children of an element become positional arguments in source order. The receiver defines their accepted types and arity.

```cpp
<Container><Header /><Body /></Container>
```

Equivalent C++:

```cpp
Container(Header(), Body())
```

An element is an expression, not a declaration. It may return any C++ type accepted by the surrounding context. LBX does not impose a common component base class or interface.

### 6.3 Qualified and templated elements

The factory name retains its C++ qualification and explicit terminal template arguments.

```cpp
<ui::Item<int> />
```

Equivalent C++:

```cpp
ui::Item<int>()
```

## 7. Attributes and typed properties

### 7.1 Attribute forms

An attribute may have one of three forms:

| LBX | Value in generated C++ |
| --- | --- |
| `name="value"` or `name='value'` | Ordinary string literal |
| `value={expression}` | Parenthesized C++ expression |
| `enabled` | Boolean literal `true` |

Unquoted literal attribute values such as `size=12` are invalid. Use `size={12}`. Each attribute name MUST occur at most once in an element. Attribute names are case-sensitive.

### 7.2 Named property aggregates

In the core profile, ordinary named attributes initialize a corresponding C++ aggregate named by adding `Props` to the final factory identifier, before any terminal template arguments. The resulting aggregate is passed as the first positional argument, before children.

```cpp
namespace example {
    struct CardProps {
        std::string title;
        bool enabled = true;
    };

    // A definition of Card(CardProps, ...) is supplied by the library.
}

// LBX expression:
<example::Card title="Welcome" enabled={false}>
    <Body />
</example::Card>
```

Equivalent C++:

```cpp
example::Card(
    example::CardProps{.title = "Welcome", .enabled = (false)},
    Body()
)
```

`ui::Item<T>` uses `ui::ItemProps<T>`. Attributes MUST preserve their relative source order in the designated initializer list. As required by C++23, designators must follow the declaration order of the aggregate's members. Missing properties follow ordinary C++ initialization and default-member rules. Unknown designators and invalid conversions are host-language errors.

For compatibility with the existing implementation, the attribute spelling `class` maps to the member name `classes`. Supplying both spellings in one aggregate is invalid. Other attributes must map to valid C++ member designators; a profile MAY define additional mappings.

### 7.3 Explicit properties

The reserved attribute `props` supplies one explicit property object, bypassing aggregate name derivation. It MUST use a nonempty embedded C++ expression and MUST NOT be combined with ordinary named properties. A profile MAY permit it together with separately classified method attributes.

```cpp
<Card props={makeCardProps(model)}><Body /></Card>
```

Equivalent C++:

```cpp
Card((makeCardProps(model)), Body())
```

An element without named properties or `props` receives no implicit property argument.

### 7.4 Evaluation and lifetime

Each value expression MUST appear exactly once in the lowered expression unless a separately documented extension explicitly defines another behavior. LBX adds no sibling evaluation-order guarantees beyond C++23. In particular, argument evaluation is not necessarily left-to-right.

Object lifetime, reference validity, capture semantics, exception propagation and ownership are governed by ordinary C++ and the selected component APIs. LBX does not automatically retain temporary objects or extend the lifetime of callback captures.

## 8. Text, entities and comments

### 8.1 Text children

Text children lower to ordinary C++ string literals. Within each contiguous text run, leading and trailing source whitespace is removed and internal runs of source whitespace collapse to a single ASCII space. Whitespace-only runs produce no argument.

```cpp
<Text>
    Hello     world!
</Text>
```

Equivalent C++: `Text("Hello world!")`.

For significant whitespace, use an embedded string expression, for example `{" "}`. Whitespace is normalized independently for each text run, not across neighboring expressions or elements. The core does not automatically merge adjacent text children.

### 8.2 Quoted attribute strings

Single and double quotes both delimit strings. Whitespace and literal backslashes are preserved. A backslash is not an LBX escape character. To use C++ escape sequences, supply a C++ expression such as `text={"first\nsecond"}`. The translator MUST escape generated C++ string literals correctly.

### 8.3 Entities

| Entity | Decoded character |
| --- | --- |
| `&lt;` | `<` |
| `&gt;` | `>` |
| `&amp;` | `&` |
| `&quot;` | `"` |
| `&apos;` | `'` |
| `&#123;` | `{` |
| `&#125;` | `}` |

Entities are decoded once in text and quoted attributes. Unknown entities or unescaped ampersands are invalid. Literal `<`, `{` and `}` in text must be represented by entities or embedded expressions when they would otherwise be interpreted as markup or delimiters. LBX 0.1 does not define arbitrary XML numeric entities or external entities.

### 8.4 Comments

Markup comments begin with `<!--` and end at the first `-->`. They produce no value and MUST NOT be evaluated. Nested markup comments are not supported. C++ comments are valid in C++ regions, including embedded expressions.

```cpp
<Group>
    <!-- Not a child -->
    <Item />
    {/* Also not a child */}
</Group>
```

## 9. Embedded C++ expressions

A brace-delimited value embeds a C++ expression. The translator MUST respect nested braces and protected C++ regions while locating the closing delimiter. The braces themselves are not emitted; the embedded expression is lowered in parentheses.

```cpp
<Item value={model.value()} />
<Item callback={[&model] { model.reset(); }} />
<Group>{makeChildren(items)}</Group>
```

The embedded body MUST be valid in the generated C++ expression context. Multiple statements require an expression such as an immediately invoked lambda. An empty or comment-only attribute expression is invalid. Empty or comment-only child expressions produce no child argument.

An embedded C++ expression MAY itself contain markup expressions, including inside lambdas:

```cpp
<Group>
    {map(items, [](const auto& item) {
        return <Item value={item} />;
    })}
</Group>
```

LBX does not define `map`, `If`, `ForEach`, reactive state, loops or conditional rendering primitives. Such behavior comes from ordinary C++ or a library. A conditional operator must satisfy C++ type compatibility rules.

## 10. Fragments

A fragment groups zero or more children without an element name or attributes:

```cpp
<><Header /><Body /></>
```

The core lowers a fragment to an unqualified C++ customization call named `Fragment`:

```cpp
Fragment(Header(), Body())
```

An empty fragment lowers to `Fragment()`. The application or integration profile must supply an appropriate factory. A profile MAY select a fully qualified fragment factory instead. The return type, flattening, ownership and handling of nested fragments are defined by that factory; LBX does not require a runtime representation or a visual wrapper.

## 11. C++ preprocessing and interoperability

LBX MUST preserve ordinary preprocessing directives and logical continuation lines for the host preprocessor. Both branches of a conditional compilation region must be lexically scannable.

Supported portable use:

```cpp
#if defined(USE_COMPACT)
    return <Compact />;
#else
    return <Expanded />;
#endif
```

Portable LBX 0.1 does not support macros that generate new markup, preprocessing directives that split a tag or embedded expression, token pasting across markup boundaries, or directives between literal markup children. Avoid markup inside macro arguments where generated commas alter macro arity.

Strict checking MUST report malformed markup in all parsed conditional branches. A translation mode MAY defer recoverable conditional markup errors to the host preprocessor by emitting a guarded `#error` in the corresponding branch. This does not imply support for arbitrary C++ preprocessing tricks.

## 12. Framework integration profiles

An integration profile is separate from the core language. It MAY classify elements and attributes differently, select helper symbols and define explicit extensions for its runtime. The core compiler MUST NOT assume that names such as `Button`, `Panel`, `Label` or `Image` have a particular semantic meaning.

A profile SHOULD document:

- Its identifier, version and supported LBX language version.
- Rules for matching qualified and unqualified component names.
- Property classification, validation and lowering rules.
- Child handling and fragment factory selection.
- Extension syntax and diagnostics.
- Required headers, libraries and runtime capabilities.

The mechanism for registering and loading profiles is a compiler API concern and is not standardized by LBX 0.1. An implementation MAY initially support profiles through explicit configuration or built-in adapters. An unknown profile or unsupported extension MUST NOT silently be interpreted as another profile.

### 12.1 Method attributes, events and bindings

Profiles MAY support method-style attributes and prefixed attribute names. For example, a profile may specify `on:EventType={callback}` and `bind:value={state}`. Their syntax, type requirements, lowering and lifetime behavior must be documented by that profile. They are not core event or reactive semantics.

Plain attributes such as `onClick={handler}` remain ordinary typed properties under the core rules.

### 12.2 Ladybyte integration

The existing Ladybyte generator is a compatibility profile, not the normative core. Its documented behavior includes:

- Builder setters for selected built-in components and attributes.
- `key`, `on:EventType` and `bind:*` conventions.
- Text concatenation for text-bearing widgets and automatic label creation in selected containers.
- Runtime style registration through `@style` and `@style scoped` directives.
- Ladybyte-specific fragment, separator, menu and style-scope lowering.

The standalone core MUST NOT depend on these runtime symbols. Ladybyte maintains the meaning of its components, state, CSS handling, event loop and rendering backends. The profile SHOULD preserve existing Ladybyte application source behavior during migration.

The exact Ladybyte profile specification should live in Ladybyte's integration documentation, with conformance fixtures maintained jointly as necessary. The current compiler source contains hard-coded profile rules that must be generalized before the reference implementation fully conforms to the proposed independent core.

## 13. Compilation targets and web interoperability

The required LBX 0.1 translation target is C++23. LBX does not require a particular machine-code target, operating system or ABI beyond the constraints of the host C++ implementation and application libraries.

A framework MAY evaluate the same component expressions using a native renderer or a browser DOM renderer. A possible web integration consists of:

- Standard HTML for semantic elements.
- CSS for styling and browser layout.
- JavaScript for platform behavior and DOM updates.
- WebAssembly (for example via Emscripten) for C++ execution where necessary.
- Canvas or other graphics APIs for explicitly selected custom drawing.

A conforming core compiler is not required to generate HTML or JavaScript, implement hydration, statically execute arbitrary C++ or implement server-side rendering. Direct HTML generation requires a separately defined lowering profile and a restricted/evaluable subset, or execution of the generated C++ using a suitable host renderer. An interactive C++ component cannot in general be converted into a pure JavaScript implementation by syntactic translation alone.

This section permits integrations; it does not prescribe a web runtime or guarantee cross-target UI equivalence.

## 14. Diagnostics and implementation limits

The translator MUST diagnose invalid LBX syntax it recognizes, including:

- Invalid, unclosed or mismatched tags.
- Missing whitespace between attributes or duplicate attributes.
- Missing values, unterminated strings and malformed embedded expressions at the lexical level.
- Unknown entities and unsupported core attribute prefixes.
- Conflicting explicit and named properties.
- Unsupported profile syntax when identifiable as LBX.
- Exceeded documented implementation limits.

Diagnostics SHOULD include a source filename, source range, severity and actionable message. The reference compiler SHOULD support syntax checking, AST inspection and original source locations without requiring the application's runtime libraries.

Implementations MUST support at least 256 nested markup levels and MUST diagnose inputs exceeding their documented nesting limit. Portable programs SHOULD remain within 256 levels. Malformed input MUST NOT crash the compiler. Error recovery SHOULD permit multiple independent diagnostics where feasible.

Type mismatches, unresolved factories, aggregate member order, invalid captures and overload resolution failures remain C++ compiler diagnostics. The translator is not required to perform C++ semantic analysis.

## 15. Source mapping and developer tooling

Generated output SHOULD retain source provenance using `#line` directives or equivalent mechanisms. For language servers and refactoring tools, implementations SHOULD additionally provide precise mappings between original LBX ranges and generated C++ ranges, including synthetic regions with no direct source equivalent.

The format of source maps, the compiler's internal AST ABI and language server protocol are not normative parts of this language version. They should be specified separately as tooling contracts evolve.

The reference compiler SHOULD expose a reusable parsing interface. Language servers, formatters, linters and editor extensions may live in separate repositories and consume that interface. Formatting MUST preserve program semantics, including text normalization and embedded C++ content.

## 16. Versioning and evolution

Language versions are independent of compiler and tooling release versions. The initial proposed language version is `0.1.0`. Implementations SHOULD identify the language versions and profiles they support. The build system SHOULD allow a project to pin the language version explicitly when multiple versions become available.

Breaking syntax or semantic changes MUST be documented in the language changelog and assigned a new language version. During the pre-1.0 series, incompatible changes may occur in minor releases. Published conformance expectations SHOULD remain available for each supported version.

New features SHOULD be proposed, reviewed and tracked through LBX Enhancement Proposals (LEPs). The proposal process is governance rather than language syntax and may be documented independently.

## 17. Conformance examples

Each valid expression below assumes suitable C++ declarations and the core profile. Equivalent generated expressions may differ in formatting and redundant parentheses.

| Valid LBX | Equivalent C++ |
| --- | --- |
| `<Item />` | `Item()` |
| `<Item></Item>` | `Item()` |
| `<Text>Hello</Text>` | `Text("Hello")` |
| `<Item value={42} />` | `Item(ItemProps{.value = (42)})` |
| `<Item selected />` | `Item(ItemProps{.selected = true})` |
| `<ui::Item<int> />` | `ui::Item<int>()` |
| `<List><Item /><Item /></List>` | `List(Item(), Item())` |
| `<Item props={p} />` | `Item((p))` |
| `<><A /><B /></>` | `Fragment(A(), B())` |
| `<Group>{/* ignored */}<A /></Group>` | `Group(A())` |

The following markup is invalid in the core profile:

```cpp
return <Item>;                        // Unclosed element
return <A></B>;                       // Mismatched tags
return <Item x={1} x={2} />;           // Duplicate attribute
return <Item x=1 />;                   // Unquoted value
return <Item x={} />;                  // Empty attribute expression
return <Item props={p} x={1} />;       // Conflicting property forms
return <Text>&unknown;</Text>;        // Unknown entity
return <Item bind:value={state} />;   // Requires an integration profile
```

A conformance suite SHOULD test both successful translation and compilation of valid examples, diagnostic rejection of invalid examples, preserved C++ regions, nested expressions, whitespace and entity handling, and profile isolation. Tests should verify equivalent observable C++ behavior rather than require a particular source formatting.

---

## Appendix A. Reference compiler migration notes (informative)

This draft is based on the extracted LBX implementation as inspected on 2026-12-23. It is not a claim that the current compiler implements every requirement. In particular:

| Area | Existing implementation | Proposed independent core |
| --- | --- | --- |
| Factory calls and named props | Implemented, with special cases | Retain generic C++ lowering |
| C++ expression scanning | Lexical scanner | Retain restricted boundaries |
| Fragment lowering | Hard-coded Ladybyte `Fragment` | Unqualified customization call or profile selection |
| Built-in widgets and text | Hard-coded generator behavior | Move into Ladybyte profile |
| Event and binding prefixes | Fixed supported list | Profile-specific syntax |
| `@style` declarations | Hard-coded parser and generator support | Ladybyte extension |
| Explicit `props` | Special-cased in generator | Enforce mutual exclusion and expression form |
| Diagnostics and source positions | Byte ranges and `#line` support | Retain; add precise source maps for tools |
| Independent C++ namespace / CMake package | Legacy `ladybyte::lbx` and `LadybyteLbx` naming | Consider separate API and package migration |
| UTF-8 / identifier handling | Byte scanner; no full encoding validation established | Explicit portable encoding contract |

Migration should preserve the existing Ladybyte integration through regression tests while adding independent core conformance tests. The compiler's namespace, package naming and profile-registration API are deliberately not fixed by this language document.

## Appendix B. Informative references

- [LBX repository and reference compiler](https://github.com/noon-in-jar/lbx)
- [Current compiler API](https://github.com/noon-in-jar/lbx/blob/main/include/ladybyte/lbx/compiler.h)
- [Current parser](https://github.com/noon-in-jar/lbx/blob/main/src/parser.cc)
- [Current code generator](https://github.com/noon-in-jar/lbx/blob/main/src/generator.cc)
- [Current compiler tests](https://github.com/noon-in-jar/lbx/blob/main/tests/compiler.cc)
- [Ladybyte's existing LBX language manual](https://github.com/noon-in-jar/ladybyte/blob/main/docs/manual/lbx/Language.md)
- ISO/IEC 14882:2024, *Programming languages — C++* (C++23).
- [C++ draft: aggregate initialization](https://eel.is/c++draft/dcl.init.aggr) and [string literals](https://eel.is/c++draft/lex.string) (living draft, informative).
