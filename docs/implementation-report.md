# LBX independent compiler implementation report

## Implemented

The refactor retains the existing recursive parser, C++ scanning, dependency
walk and native incremental-build approach. The source API, package and default
CMake helper are now independent of Ladybyte. The compiler and language both
report 0.1.0 through separate constants. The compiler version in version.h
also supplies the CMake project and package version.

| Location | Responsibility |
| --- | --- |
| specification/ | Draft, synchronized grammar, language history and Ladybyte profile |
| proposals/ | LEP process and template |
| include/lbx/ | Eleven public headers, including the aggregate compiler.h |
| include/ladybyte/lbx/ | Transitional forwarding header |
| src/frontend/ | Scanner, strict and tolerant parser, tokens, tree inspection |
| src/profiles/ | Core factories, shared property handling and Ladybyte adapter |
| src/codegen/ | C++ traversal and mapping writer |
| src/source/ and src/diagnostics/ | Positions, maps, diagnostic rendering and JSON |
| src/dependencies.cc | Separately callable include discovery |
| tools/lbxc/ and cmake/ | Host tool, build helpers and package configuration |
| tests/ | Unit, conformance, profile, integration, regression and optional fuzz tests |
| examples/ and docs/ | Two standalone programs and user and developer contracts |

The [public API](../include/lbx/compiler.h) uses namespace `lbx`.
Strict parsing, checking, generation, inspection and dependencies retain
the existing call forms. New interfaces include SourceFile, parseTolerant,
tokenize, generateMapped and bidirectional SourceMap lookups.
[Compiler contracts](compiler.md) describe the offset and serialization rules.
Diagnostic codes, severity, related ranges and optional edits are available
without rendering text. Missing markup dependencies carry the failing filename.
The CLI accepts source maps, JSON source diagnostics and a language version pin.

The [CMake guide](integration.md) covers `LBX`, `lbx::compiler`,
`lbx::lbxc`, `lbx_add_sources`, `LBX_HOST_COMPILER` and legacy equivalents.
A native lbxc remains mandatory at build time. The new helper defaults to
core. The old helper selects Ladybyte and accepts explicit overrides.
The forwarding header and aliases share one implementation. Consumers
must rebuild for the new library name and layout.

No downstream Ladybyte edit was required in this refactor. Its existing
source integration, generated include layout and legacy helper were exercised.
Direct CLI users must retain `--profile ladybyte` for extensions. A future
downstream cleanup can switch helper calls to `lbx_add_sources(... PROFILE ladybyte)`
and update the manual link to the canonical header.

## Decisions and specification

Section 5 of the [draft](../specification/SPECIFICATION.md) is authoritative.
A test checks the standalone grammar against its code block. Profile behavior
moved into a linked document and the extraction notes are historical.
No proposal was marked accepted and no draft version was changed.

The [pipeline](architecture.md) uses a single owned tree with profile checks
during parsing. C++ expression bodies remain opaque except for protected
regions, braces and recognized nested markup. This keeps arbitrary C++ typing
and lifetime rules with the host compiler. Core and Ladybyte lower separately
using a shared writer. Profile selection is static. No plugins or extra IR were
needed. Position and map APIs use byte offsets. Non-bijective transformations
map to whole spans. Synthetic syntax has no fabricated source position.

## Local verification on macOS

The initial standalone baseline passed 12 tests. The naming migration passed
12, the reorganization 13, the profile and diagnostic split 15 and the initial
tooling suite 19. Final results below overlap because the Ladybyte build
also runs the compiler tests.

| Check | Result |
| --- | --- |
| Clean standalone build | 27 of 27 CTest tests passed |
| Section 17 fixtures | 10 valid translations and 8 invalid examples checked |
| Existing Ladybyte build | 40 of 40 LBX tests passed, including the desktop smoke test |
| Installed public headers | 11 canonical headers and 1 compatibility header compiled separately |
| Package consumers | Installed core, legacy package and local FetchContent programs built and ran |
| Simulated cross-build | Built with explicit host compiler and native toolchain, no target execution |
| ASan and UBSan | 7 selected tests passed |
| libFuzzer | 10,000 runs on the final implementation with both profiles, no reported failure |
| Warning build | No warnings in the final LBX build with Wall, Wextra and Wpedantic |
| Static analysis | 46 findings in four selected translation units, no analyzer errors |

### Commands executed

The commands below are from the repository root with log redirections
omitted for the final checks. The build and build-ladybyte directories
already existed. The final standalone configure used a fresh directory
and a local Catch2 source checkout.

```sh
cmake --build build -j 8 && ctest --test-dir build --output-on-failure | tail -5
cmake -S . -B build-audit -G Ninja -DBUILD_TESTING=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
cmake -S . -B build-san -G Ninja -DFETCHCONTENT_SOURCE_DIR_CATCH2="$PWD/build/_deps/catch2-src" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake -S . -B build-final -G Ninja -DFETCHCONTENT_SOURCE_DIR_CATCH2="$PWD/build/_deps/catch2-src" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-final -j 8
ctest --test-dir build-final --output-on-failure
cmake --install build-final --prefix "$PWD/build-final/install"
for h in include/lbx/*.h include/ladybyte/lbx/compiler.h; do printf '#include <%s>\n' "${h#include/}" | c++ -std=c++23 -Ibuild-final/install/include -x c++ -fsyntax-only - || exit 1; done
cmake --build build-ladybyte -j 8 --target lbx-core-example lbx-basic ladybyte-lbx-tests ladybyte-lbx-integration ladybyte-lbx-desktop
ctest --test-dir build-ladybyte -R '^lbx\.' --output-on-failure
cmake --build build-san -j 8 --target ladybyte-lbx-tests
ctest --test-dir build-san -R 'Truncation|nesting|Partial trees|UTF-8|Generated spans|Template names|Removing markup' --output-on-failure
cmake --build build-audit -j 8
/opt/homebrew/opt/llvm/bin/clang-tidy -p build-audit src/frontend/parser.cc src/codegen/writer.cc src/source/source_map.cc tools/lbxc/main.cc
mkdir -p build/corpus && cp tests/conformance/valid/examples.lbx build/corpus/valid && cp tests/conformance/invalid/examples.lbx build/corpus/invalid; cp examples/*.lbx build/corpus/; /opt/homebrew/opt/llvm/bin/clang++ -std=c++23 -Iinclude -Isrc -fsanitize=fuzzer,address,undefined src/*/*.cc src/dependencies.cc tests/fuzz.cc -o build/fuzz && build/fuzz build/corpus -runs=10000 -max_len=1024 -artifact_prefix=build/
git diff --check
```

### Failures found and corrected

Moving the UI fixtures initially broke an angle-bracket include. Registering
the generated profile directory fixed the build. A new test initially failed
to link against the local Catch2 string-view printer. Comparing owned strings
fixed that test without changing the assertion. Token inspection initially
split template names containing comment-like text. It now uses known name
spans. An adjacent keyword could produce `returnA()` for `return<A/>`.
The emitter now separates tokens. Regression tests cover these cases.
The warning build also exposed omitted aggregate initializers, now explicit.

## Partial, unverified and deferred work

- Full language conformance has not been proved. The lexical boundary rule
  and balanced template scanner cannot classify every C++ token sequence.
  Complex comparisons in template arguments can require aliases. Macros
  constructing markup and directives splitting constructs are outside the
  portable draft. Fixture comparisons check reference spelling in addition
  to separate compiled examples.
- Tolerant mode recovers logical lines and surrounding complete nodes. It
  does not repair every partial subtree. It caps diagnostics at 100 and
  marks the remaining bytes opaque. Parsing is full-document.
- Map lookups are linear. Normalization and profile method rewrites can be
  many-to-one. Implicit wrappers and repeated style URI literals are synthetic.
  Tokens retain native chunks, without a separate C++ token stream.
- Clang-Tidy reported 25 initializer suggestions, 10 naming suggestions,
  10 other style findings and one exception-base warning. Diagnostic remains
  a value thrown directly for source compatibility. The Ladybyte link also
  warned about duplicate pthread linkage. The build and tests succeeded.
- Actual Emscripten, Windows, Linux, other generators, full Ladybyte tests
  and independent editor integration were not verified. Fuzzing was bounded,
  not an exhaustive guarantee. No ABI guarantee, external tools, browser
  runtime, additional repositories or CI workflows were introduced.
- Recommended follow-up is testing a real cross-toolchain, expanding fixtures
  for C++ lexical ambiguities, measuring mapping queries on large documents
  and moving runtime-specific tests downstream when Ladybyte is ready.
