# Ladybyte profile for LBX 0.1.0

The existing Ladybyte generator is a compatibility profile, not the normative core. Its documented behavior includes:

- Builder setters for selected built-in components and attributes.
- `key`, `on:EventType` and `bind:*` conventions.
- Text concatenation for text-bearing widgets and automatic label creation in selected containers.
- Runtime style registration through `@style` and `@style scoped` directives.
- Ladybyte-specific fragment, separator, menu and style-scope lowering.

The standalone core MUST NOT depend on these runtime symbols. Ladybyte maintains the meaning of its components, state, CSS handling, event loop and rendering backends. The profile SHOULD preserve existing Ladybyte application source behavior during migration.

See the [Ladybyte manual](https://github.com/noon-in-jar/ladybyte/blob/main/docs/manual/lbx/Language.md) for runtime contracts.

## Reference profile behavior

Select `ladybyte` explicitly for the CLI and canonical CMake helper.
The component rules use the final name segment. The selection controls
`Select`, `ColorPicker` and `DatePicker` use built-in behavior only when
unqualified or in `ladybyte::ui::declarative`. The semantic containers `Div`, `Span`, `Address`, `Article`,
`Aside`, `Footer`, `Header`, `Hgroup`, `Main`, `Nav`, `Section`,
`Search`, `Figure`, and `Figcaption` likewise use builder lowering only
when unqualified or exactly framework-qualified. Their text children
become Labels; these built-ins do not introduce implicit scoped-style
boundaries. Qualify an application component with its own namespace to
retain the property-aggregate behavior if its name overlaps this list.
Other custom components use ordinary property aggregates. `key`, event attributes and supported bindings
become method calls. Explicit `props` may accompany these methods.

- `on:EventType` becomes a templated event registration. Bindings support
  `text`, `enabled`, `visible`, `checked`, `open`, `value` and `selectedIndex`.
  A binding conflicts with a direct property of the same name.
- Label, Button, CheckBox, RadioButton and Switch concatenate multiple
  children as strings. Panel, FocusScope, Toolbar and fragments wrap
  text in a declarative Label. The fragment factory is fully qualified.
- Menu titles and MenuItem labels are positional. A separator outside a menu
  uses the declarative element wrapper. Builder results are materialized
  before returning.
- `@style "app://base.css";` registers an absolute URI for following expressions.
  `@style scoped "app://local.css";` ends at the enclosing block boundary.
  Local declarations require `scoped`. Conditional declarations and declarations
  in embedded expressions are invalid. Translation emits registration calls
  without loading CSS.


The nonvisual document metadata factories `Head`, `Title`, `Meta`,
`Link`, `Style` and `Base` also use builder attribute lowering for
unqualified or exactly framework-qualified names. Title and Style
concatenate text children rather than creating labels. Metadata factories
are not UI descriptions and do not receive runtime stylesheet wrappers.
Use them through the document-head API in Ladybyte; the core stays
framework-independent. Custom qualified names retain their own props.

### Window and document text blocks

`Window` is the optional logical root of the current UI Context, not a
second operating-system window. `Body` is its single direct visual child.
Head metadata is still passed separately to Context::setHead.
The profile recognizes Window, Body, H1–H6, P, Pre, Blockquote, Br and Hr
as built-in Ladybyte factories. Text blocks accept plain text or C++
string expressions (or text / bind:text), and reject nested element
markup until shared rich inline text flow is implemented. Br and Hr are
empty elements. The core profile and application-qualified custom
factories retain their existing interpretation.


## Inline Style blocks

For the Ladybyte profile only, the unqualified or framework-qualified
`Style` tag captures its content literally (including newlines, braces,
strings and CSS comments). A closing tag in a CSS string or comment is
not the end of the block. The Core profile is unchanged. Within a Head,
a leading braced C++ expression remains supported for compatibility.

A literal Style child of a visual element is scoped to the parent
description and is not emitted as a rendered child. The generator adds
its CSS to the parent's existing scoped styles, after any lexical
`@style scoped` sheets, and marks nested components as scope boundaries.
Scoped Style children cannot have attributes or C++ expressions, and
must belong to the actual built-in visual root returned by a component, rather
than a free fragment or opaque custom component invocation. Multiple
blocks are applied in source order. The runtime validates CSS using the
supported flat resource-free stylesheet subset.
