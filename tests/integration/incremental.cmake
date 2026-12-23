cmake_minimum_required(VERSION 4.0)
function(run)
    execute_process(COMMAND ${ARGV} COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# An isolated consumer uses no Ladybyte runtime. A changed leaf must affect
# both translation units without regenerating the importing header.
set(src "${root}/src")
set(build "${root}/build")
file(MAKE_DIRECTORY "${src}/parts")
file(WRITE "${src}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 4.0)
project(Consumer LANGUAGES CXX)
include("${helper}")
add_library(headers INTERFACE)
ladybyte_add_lbx_sources(headers parts/public.lbxh parts/leaf.lbxh INCLUDE_DIRECTORIES parts)
add_library(components STATIC)
ladybyte_add_lbx_sources(components library.lbx)
target_link_libraries(components PUBLIC headers)
add_executable(consumer main.cc)
target_link_libraries(consumer PRIVATE components)
target_compile_features(consumer PRIVATE cxx_std_23)
get_target_property(generated headers LBX_GENERATED_DIR)
file(WRITE "${CMAKE_BINARY_DIR}/headers.txt" "${generated}")
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/path-$<CONFIG>.txt" CONTENT "$<TARGET_FILE:consumer>")
]=])
file(WRITE "${src}/parts/public.lbxh" [=[
#pragma once
#include "leaf.lbxh"
inline int value() { return <Leaf />; }
int fromLibrary();
]=])
file(WRITE "${src}/parts/leaf.lbxh" "#pragma once\ninline int Leaf() {return 1;}\n")
file(WRITE "${src}/library.lbx" "#include <public.lbxh>\nint fromLibrary(){return <value />;}\n")
file(WRITE "${src}/main.cc" [=[
#include <parts/public.lbxh>
int main(int argc, char**) { return value() != argc || fromLibrary() != argc; }
]=])
run("${CMAKE_COMMAND}" -G "${generator}" -S "${src}" -B "${build}"
    "-Dhelper=${CMAKE_CURRENT_LIST_DIR}/../../cmake/LadybyteLbx.cmake"
    "-DLADYBYTE_HOST_LBXC=${compiler}" "-DCMAKE_BUILD_TYPE=${config}")
set(command "${CMAKE_COMMAND}" --build "${build}" --parallel 4)
if(config)
    list(APPEND command --config "${config}")
endif()
run(${command})
file(READ "${build}/path-${config}.txt" app)
run("${app}")
file(READ "${build}/headers.txt" generated)
set(header "${generated}/parts/public.lbxh")
file(TIMESTAMP "${header}" before "%s.%f")
run("${CMAKE_COMMAND}" -E sleep 1)
file(WRITE "${src}/parts/leaf.lbxh" "#pragma once\ninline int Leaf() {return 2;}\n")
run(${command})
run("${app}" changed)
run(${command})
file(TIMESTAMP "${header}" after "%s.%f")
if(NOT before STREQUAL after)
    message(FATAL_ERROR "Unchanged LBX header regenerated")
endif()
run("${compiler}" "${src}/library.lbx" -I "${src}/parts" --depfile "${root}/deps.d" -o "${root}/test.cc")
file(READ "${root}/deps.d" deps)
if(NOT deps MATCHES "public.lbxh.*leaf.lbxh")
    message(FATAL_ERROR "Incomplete dependency file: ${deps}")
endif()

file(WRITE "${src}/missing.lbx" "#include \"not-found.lbxh\"\n")
execute_process(COMMAND "${compiler}" "${src}/missing.lbx" --check
    RESULT_VARIABLE status ERROR_VARIABLE message)
if(status EQUAL 0 OR NOT message MATCHES "not-found.lbxh")
    message(FATAL_ERROR "Missing dependency was not diagnosed")
endif()

# Check a native semantic error points at the LBX input.
file(WRITE "${src}/library.lbx" [=[
struct FieldProps { int count; };
int Field(FieldProps);
int fromLibrary() { return <Field unknown={5} />; }
]=])
execute_process(COMMAND ${command} RESULT_VARIABLE status
    OUTPUT_VARIABLE log ERROR_VARIABLE errors)
if(status EQUAL 0 OR NOT "${log}${errors}" MATCHES "library[.]lbx[:(]3")
    message(FATAL_ERROR "Expected a native diagnostic for library.lbx line 3: ${log}${errors}")
endif()
