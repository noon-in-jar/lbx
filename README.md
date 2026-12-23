# Ladybyte XML

**This code was written using AI**, including the compiler, UI extensions,
example, tests and documentation. Human review is required before submission.

LBX translates markup expressions in C++23 source files and headers into
ordinary C++. Building the compiler requires CMake 4 and a C++23 compiler.
Tests use Catch2 3, which CMake fetches if needed. Use
`-DBUILD_TESTING=OFF` to build without tests.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/build/install"
```

## Using LBX with Ladybyte

Clone [Ladybyte](https://github.com/noon-in-jar/ladybyte) as a sibling
directory named `ladybyte`. From this checkout, check the example and
build it with Ladybyte's UI integration enabled.

```sh
build/lbxc ../ladybyte/examples/lbx_desktop/editor.lbx --check
cmake -S ../ladybyte -B build-ladybyte -DLADYBYTE_BUILD_LBX=ON
cmake --build build-ladybyte --target ladybyte-lbx-desktop
```

For other layouts, pass `-DLADYBYTE_LBX_SOURCE_DIR=/path/to/lbx` to
Ladybyte's CMake configuration.

[Language and restrictions](https://github.com/noon-in-jar/ladybyte/blob/main/docs/manual/lbx/Language.md) ·
[Cookbook](https://github.com/noon-in-jar/ladybyte/blob/main/docs/cookbook/LbxDesktop.md) ·
[Compiler interface](include/ladybyte/lbx/compiler.h)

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
