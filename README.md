# LBX

Declarative markup for modern C++ — language specification and compiler.

**This code was written using AI**, including the compiler, UI extensions,
example, tests and documentation. Human review is required before submission.

LBX translates markup expressions in C++23 source files and headers into
ordinary C++. Your program supplies the factories and decides what a tree
means. LBX includes no widget library, renderer or runtime.

```cpp
return <Card title="Welcome"><Text>Hello</Text></Card>;
```

The core emits the equivalent of `Card(CardProps{.title = "Welcome"}, Text("Hello"))`.
See [basic.lbx](examples/basic.lbx) for a complete program and
[components.lbx](examples/components.lbx) for templates and fragments.

## Build and install

Building the compiler requires CMake 4 and a C++23 compiler.
Tests use Catch2 3, which CMake fetches if needed. Use
`-DBUILD_TESTING=OFF` to build without tests.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/build/install"
```

## Embed LBX in a VS Code extension

Build once with Emscripten, CMake 4 and Node.js on the release machine.

```sh
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=MinSizeRel -DBUILD_TESTING=ON
cmake --build build-wasm --target lbx-wasm
ctest --test-dir build-wasm --output-on-failure
```

Copy `build-wasm/lbx.cjs` and `build-wasm/lbx.wasm` together into the
extension's `vendor/lbx/` directory and include both unchanged in the VSIX.
The Node extension host can load them on any platform with WebAssembly
exception support. Users need no compiler installation.

```js
const createLbx = require('./vendor/lbx/lbx.cjs');
const compiler = createLbx();

async function checkDocument(document, profile = 'core') {
  const lbx = await compiler;
  return lbx.check(document.getText(), document.fileName, profile);
}
```

Use `core` or `ladybyte`. Each diagnostic has a half-open UTF-8 byte
range. Convert offsets to UTF-16 before calling VS Code's `positionAt`.
For C++ output, `lbx.compile(source, filename, profile)` returns
`{ code }` or `{ error }` with the first diagnostic. Calls are synchronous
after initialization. Consider a worker for large documents.

This module operates on in-memory source. It does not speak LSP.
To replace a bundled native server, the extension must publish diagnostics
itself and provide any other server features it needs.

## Use the compiler

```sh
build/lbxc examples/basic.lbx --check
build/lbxc examples/basic.lbx -o build/basic.cc --source-map build/basic.lbxmap
c++ -std=c++23 build/basic.cc -o build/basic
./build/basic
```

With the installation prefix on `CMAKE_PREFIX_PATH`, translate source files directly in a target.

```cmake
find_package(LBX 0.1 CONFIG REQUIRED)
add_executable(example)
lbx_add_sources(example main.lbx)
```

For tools that need the compiler API, link `lbx::compiler`.

```cpp
#include <lbx/compiler.h>

auto translate(std::string_view source) {
  auto unit = lbx::parse(source);
  return lbx::generateMapped(unit);
}
```

See [compiler and tooling contracts](docs/compiler.md),
[package integration and migration](docs/integration.md) and
[architecture](docs/architecture.md). The [grammar](specification/grammar.ebnf)
mirrors section 5 of the specification. See [development](DEVELOPMENT.md)
and [language proposals](proposals/README.md) for changes.

## Translation profiles

The CLI and C++ parser default to the [LBX 0.1 draft](specification/SPECIFICATION.md)
core. Every element is a C++ factory or constructor. Fragments call
`Fragment(...)` in the current scope. Named attributes initialize
`NameProps` in source order, or use `props={expression}` alone to pass an
existing object. Source files must be UTF-8. Nesting is limited to 256 levels.

```sh
build/lbxc examples/components.lbx --profile core -o build/core.cc
```

For existing Ladybyte projects, pass `--profile ladybyte` to the CLI or
use `parse(source, false, Profile::ladybyte)` in C++. This enables widget
setters, event and binding prefixes, runtime styles and Ladybyte fragments.
Use the same profile for syntax checks and dependency discovery.

The existing `ladybyte_add_lbx_sources` CMake helper defaults to Ladybyte
for compatibility. Use `ladybyte_add_lbx_sources(app main.lbx PROFILE core)`
for independent C++ targets.

## External tooling

Language servers, formatters, linters, editor integrations, Tree-sitter grammars
and the project website belong in separate projects. This repository supplies
the specification and the compiler interfaces they can consume.

## Using LBX with Ladybyte

Clone [Ladybyte](https://github.com/noon-in-jar/ladybyte) as a sibling
directory named `ladybyte`. From this checkout, check the example and
build it with Ladybyte's UI integration enabled.

```sh
build/lbxc ../ladybyte/examples/lbx_desktop/editor.lbx --profile ladybyte --check
cmake -S ../ladybyte -B build-ladybyte -DLADYBYTE_BUILD_LBX=ON
cmake --build build-ladybyte --target ladybyte-lbx-desktop
```

For other layouts, pass `-DLADYBYTE_LBX_SOURCE_DIR=/path/to/lbx` to
Ladybyte's CMake configuration.

[Ladybyte profile](specification/profiles/ladybyte.md) ·
[Ladybyte manual](https://github.com/noon-in-jar/ladybyte/blob/main/docs/manual/lbx/Language.md) ·
[Cookbook](https://github.com/noon-in-jar/ladybyte/blob/main/docs/cookbook/LbxDesktop.md) ·
[Compiler interface](include/lbx/compiler.h)

The scanner skips C++ literals, comments and logical directive lines. The
parser switches between opaque C++ regions and an owned markup tree. The
generator emits ordinary expressions. Dependency discovery is separate from
translation. Each output depends only on its own input and the host tool.
CMake exposes generated headers in a public file set and uses native
compilation dependencies for consumers.

Implementation references include the C++ draft sections on
[string literals](https://eel.is/c++draft/lex.string) and
[aggregate initialization](https://eel.is/c++draft/dcl.init.aggr),
[GCC header search](https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html)
and [CMake custom commands](https://cmake.org/cmake/help/latest/command/add_custom_command.html).
