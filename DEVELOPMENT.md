# Developing LBX

Read the [language draft](specification/SPECIFICATION.md) and
[architecture](docs/architecture.md) before changing semantics. Keep C++23
interfaces independently includable and use the checked-in editor and Clang
settings. Prefer owned values in results, views for synchronous input and
explicit lifetime documentation for borrowed data.

Keep framework symbols out of the core. A new runtime dependency needs a
demonstrated use case and review of its license, portability and build impact.
Catch2 is for tests. The standalone translator uses the C++ standard library.

## Local verification

Follow the [build instructions](README.md). Run CTest after each change.
The package test installs to a build-local prefix, compiles and runs consumers,
and simulates cross-compilation using a host tool. The incremental test
intentionally compiles invalid C++ once to check the reported source line.
To include the optional UI fixtures, build Ladybyte with testing and
`LADYBYTE_BUILD_LBX` enabled. Run its tests matching `^lbx[.]`.

For memory and undefined behavior checks, configure a separate Clang build
with `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"`.
Build the test executable and run the regression cases. For optional local
fuzzing, use a Clang distribution with libFuzzer.

```sh
mkdir -p build/corpus
cp examples/*.lbx build/corpus/
clang++ -std=c++23 -Iinclude -Isrc -fsanitize=fuzzer,address,undefined \
  src/*/*.cc src/dependencies.cc tests/fuzz.cc -o build/fuzz
build/fuzz build/corpus -runs=10000 -max_len=1024 -artifact_prefix=build/
```

Review all generated code, tests and documentation before submission.
Record failures and untested platforms alongside passing results.
