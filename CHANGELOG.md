# Compiler changes

## Unreleased

- Added the independent LBX CMake package, source-compatible Ladybyte wrappers
  and the [migration guide](docs/integration.md).
- Added source indexing, structured diagnostics, tolerant parsing, lossless
  tokens, writer-based source maps and CLI JSON output.
- Separated framework lowering and fixed adjacent keyword and template digit
  separator handling. See the [language history](specification/CHANGELOG.md)
  for the separate draft version.
