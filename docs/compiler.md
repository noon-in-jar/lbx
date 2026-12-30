# Compiler and tooling contracts

## Command line

`lbxc input.lbx` writes C++ to stdout. Use `-o file.cc` for file output and
`--source-map file.lbxmap` with it for mappings. Inputs and outputs must
be distinct. `--profile core` is the default. `--profile ladybyte` enables
the [compatibility profile](../specification/profiles/ladybyte.md).
`--language-version 0.1.0` pins the current draft. `--version` reports both versions.

`--check` checks syntax and local markup dependencies. `--dump-ast` and
`--dump-tokens` print human-readable inspection output. Use `-I dir` for
include search roots and `--depfile file.d` with `-o` for Make dependencies.
`--defer-conditional` can turn recoverable markup errors in conditional branches
into preprocessor errors. Omit it for strict checking of all branches.
Macros that construct markup and directives splitting tags are unsupported.

## Frontend

Include `<lbx/compiler.h>` or individual [public headers](../include/lbx).
`parse(source, false, profile)` throws a `Diagnostic` on the first syntax error.
`checkSyntax(source, profile)` collects diagnostics. `parseTolerant` returns
a partial unit and diagnostics. Recovery retains failed logical lines as
`Kind::error`, resumes at the next logical line and stops after 100 errors.
An encoding failure leaves a single opaque error span. Nodes inside a broken
construct may be lost. Use a strict tree for generation.

`tokenize(source, unit)` requires the same source snapshot. Concatenating the
owned spellings recovers the original bytes. Categories include component,
attribute, punctuation, whitespace, comment, string, text, directive, style,
scopedStyle, cpp and error. C++ chunks include native trivia. The AST stores
decoded semantic values. Token ranges refer to original spelling.

`SourceFile(path, text)` validates UTF-8 and indexes lines. Offsets are zero-based
bytes, ranges half-open, and `Location` lines and byte columns one-based.
`utf16(offset)` and `offset(EditorPosition)` use zero-based lines and UTF-16
code-unit columns. Both CRLF bytes represent the preceding line end. Reverse
conversion picks the CR. Invalid boundaries inside a scalar or surrogate pair
throw `std::out_of_range`. Lookup uses binary search for the line and scans
only that line for UTF-16 conversion.

## Diagnostics

`--diagnostics-format json` emits one object per source diagnostic on stderr.
Argument and general I/O failures use plain text. Each object contains
`file`, `code`, `severity`, `message`, `range`, `notes` and an optional `fix`.
Ranges are byte pairs. Notes contain a range and message. A fix contains a
range and replacement. A mismatch suggests replacing the closing tag.
`DependencyError` retains the failing file and diagnostic and derives from
`std::runtime_error`. Source diagnostics remain catchable by value type.

| Code | Meaning |
| --- | --- |
| LBX1000 | General lexical or syntax failure |
| LBX1001 | Invalid operand boundary |
| LBX1002 | Closing tag mismatch |
| LBX1003 | Missing closing delimiter or tag |
| LBX1004 | Invalid name, attribute, property combination or tag syntax |
| LBX1005 | Duplicate attribute |
| LBX1006 | Empty attribute expression or unclosed expression |
| LBX1007 | Unsupported extension |
| LBX1008 | Invalid UTF-8 |
| LBX1009 | Invalid entity or unescaped delimiter |
| LBX1010 | More than 256 nested markup levels |
| LBX1011 | Unresolved unconditional markup header |

## LBX map version 1

`generateMapped(unit, options)` returns `code` and `map`. A nonempty filename
enables line directives unless `lineDirectives` is false. `map.json(path)`
returns an LBX-specific JSON document. For input `int i;` without directives
the document is

```json
{"version":1,"source":"a.lbx","segments":[{"kind":"cpp","generated":[0,6],"original":[0,6]}]}
```

Generated spans are contiguous, nonoverlapping and ordered. Original spans may
repeat, appear out of order or be null. Kinds are `cpp`, `expression`,
`component`, `attribute`, `value`, `text`, `punctuation` and `synthetic`.
The last two have no direct origin. A factory name can map to both a call
and a property type. Inserted suffixes, wrappers and line directives are
synthetic. Removed comments and closing tags have no generated counterpart.
For Ladybyte, implicit helper calls and registered URI copies are synthetic.

`toGenerated` and `toOriginal` accept a byte offset or `ByteRange`. Equal-length
segments project by relative byte offset. Length-changing transforms such as
an entity, escape or method rename return the whole corresponding span.
Queries return intersections in output order. A generated point with no
origin returns an empty optional. Queries currently scan segments linearly.


### Ladybyte contextual inline text

In the Ladybyte profile, Label and semantic text blocks (H1–H6, P, Pre,
Blockquote) recognize nested phrasing tags in context. For example
`<P>Hello <Strong>world <Em>again</Em></Strong>!</P>` lowers to a single
`P().richText(RichText::join(...))` builder, preserving whitespace at
inline boundaries. The markup grammar and Core profile are unchanged.
Supported inline names are Strong, Em, B, I, Code, Kbd, Samp, Small, Sub,
Sup, Span, Br, Abbr, Bdi, Bdo, Cite, Data, Dfn, Mark, Q, S, Time, U, Var,
Ins, Del and Wbr. Abbr accepts title, Data value, Time/Ins/Del datetime,
Q/Ins/Del cite, and Bdi/Bdo dir. Bdo requires ltr or rtl. Br and Wbr are
empty. Inline widgets and unsupported attributes produce diagnostics.
This requires the matching Ladybyte RichText API; Link activation and Ruby
annotation layout are not included in this compiler slice.


### Contextual ruby annotations

`<P><Ruby>漢<Rp>(</Rp><Rt>かん</Rt><Rp>)</Rp>字<Rt>じ</Rt></Ruby></P>`
lowers to a single retained rich-text description with Ruby, Rt and Rp
marks. The Ladybyte profile requires Rt/Rp to be direct Ruby children,
each Rt to follow base phrasing, and the pair to contain no nested ruby
or Br/Wbr. Runtime C++ expressions are validated by the owned RichText
model. Core-profile and standalone custom components are unchanged.

### Ladybyte semantic lists

The Ladybyte profile recognizes `Ul`, `Ol`, `Li`, `Dl`, `Dt`, `Dd` and
`ListMenu` as semantic containers. Literal list content should be enclosed
in the member elements. Components and expressions may supply member
descriptions dynamically. A standalone `Menu` with list children lowers to
`ListMenu(...)`; a titled or expression-only legacy command menu or a menu under `MenuBar` keeps
the existing command-menu factory. Use explicit `ListMenu` for dynamic list children.
The Core profile does not reinterpret any
of these names.


### Inline links and CSS

Contextual `A` requires a safe `href` (HTTP(S), mailto, relative path or
fragment); nested links, including links inside Ruby base/reading nodes,
are rejected. An outer link can wrap Ruby. Use the Ladybyte text block's
`onLinkActivated` handler for host-mediated navigation. Executable
or unsupported URL schemes are rejected by the shared runtime.

Supported inline nodes accept literal or expression-valued `class`, `id`
and `style` attributes. These are retained in the shared RichText tree,
not emitted as separate mounted widgets. The matching Ladybyte SDK defines
the portable text-and-paint CSS subset and validation.
