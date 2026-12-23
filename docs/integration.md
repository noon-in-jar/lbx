# CMake integration and compatibility

Use CMake 4 and C++23. Install the package and add the prefix to
`CMAKE_PREFIX_PATH`, or use `add_subdirectory(path/to/lbx lbx-build)`
or CMake FetchContent. In a source build omit the package lookup below.

```cmake
find_package(LBX 0.1 CONFIG REQUIRED)
add_executable(app main.cc)
lbx_add_sources(app views/main.lbx views/panel.lbxh INCLUDE_DIRECTORIES views)
```

Call the helper once per target after listing ordinary sources. List every
markup header explicitly. Input paths are relative to the current source
directory and must remain under it. Use an out-of-source build. The helper
mirrors native sources and sibling headers for quoted includes, emits a
public `lbx_headers` file set and records `LBX_GENERATED_DIR`. Interface
libraries can expose headers. Native dependency tracking handles consumers.

The helper defaults to core. Add `PROFILE ladybyte` to select UI lowering.
Supply runtime libraries separately. Link `lbx::compiler` for the compiler
API. The exported executable is `lbx::lbxc`. During cross-compilation,
set `LBX_HOST_COMPILER` to an absolute native lbxc path. Otherwise CMake
searches the host PATH outside the target sysroot. Build that tool separately
before configuring the target. A compiler library linked to a target must
itself be built for that target.

## Transitional interfaces

| Existing spelling | Canonical spelling |
| --- | --- |
| `<ladybyte/lbx/compiler.h>` and `ladybyte::lbx` | `<lbx/compiler.h>` and `lbx` |
| `find_package(LadybyteLbx CONFIG REQUIRED)` | `find_package(LBX CONFIG REQUIRED)` |
| `ladybyte::lbx` and `ladybyte::lbxc` | `lbx::compiler` and `lbx::lbxc` |
| `ladybyte_add_lbx_sources(app ...)` | `lbx_add_sources(app ... PROFILE ladybyte)` |
| `LADYBYTE_HOST_LBXC` | `LBX_HOST_COMPILER` |
| `ladybyte-lbx` source target | `lbx-compiler` |

The legacy helper keeps its Ladybyte default and generated prefix.
The legacy header aliases the namespace. Recompile consumers against the
new library output `lbx`. Hard-coded `lb_lbx` filenames and prebuilt binaries
are outside source compatibility. No stable binary ABI is promised.
