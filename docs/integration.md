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

### Contextual form choices (Ladybyte)

Select and ComboBox accept Option and Optgroup value descriptions as children;
group headings do not consume option indices. TextInput accepts one Datalist
containing Option descriptions. These are contextual values rather than mounted
components, and do not receive inherited stylesheet wrappers.

```cpp
return <Panel>
  <Select selectedIndex={0}>
    <Option value="de">German</Option>
    <Optgroup label="Unavailable" disabled><Option value="fr">French</Option></Optgroup>
  </Select>
  <TextInput><Datalist><Option value="Berlin"/></Datalist></TextInput>
</Panel>;
```

The existing `items` attribute remains available for a plain vector of labels;
do not mix it with literal Option/Optgroup children. Option accepts text and
value/disabled attributes; Optgroup accepts Option children and label/disabled
attributes. Datalist accepts Option children and must belong to TextInput.

### Semantic tables

The Ladybyte profile recognizes Table, Caption, Colgroup, Col, Thead, Tbody,
Tfoot, Tr, Th and Td. Literal child nesting and group order are checked;
dynamic children are validated by the UI model. Cell `colspan` and column
`span` map to `columnSpan` (1–1000), and header `scope` maps to
`headerScope`. These are native C++ properties, not browser script.
Rowspan is not part of the current native fixed-track contract.

### Disclosure

The Ladybyte profile recognizes Details and Summary (text-only first child)
and lowers `open`, `bind:open` and `onToggle` to the shared retained
disclosure model. The remainder of the Details children stay mounted while
closed. No application-authored JavaScript is needed.

### Floating overlays

`Popover` is an alias for the existing Popup builder and is recognized as
a Ladybyte widget with scoped CSS and `bind:open`; Dialog and Portal keep
their existing C++ builder contracts.
