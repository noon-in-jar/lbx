cmake_minimum_required(VERSION 4.0)
file(STRINGS include/lbx/version.h version_line REGEX "compilerVersion =")
string(REGEX MATCH "[0-9]+[.][0-9]+[.][0-9]+" lbx_version "${version_line}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS include/lbx/version.h)
project(LBX VERSION ${lbx_version} LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(lbx-compiler STATIC src/frontend/scanner.cc src/frontend/token.cc src/frontend/parser.cc src/codegen/cpp.cc src/dependencies.cc
    src/codegen/writer.cc src/profiles/core.cc src/profiles/ladybyte.cc
    src/source/source.cc src/source/source_map.cc src/diagnostics/diagnostic.cc)
add_library(lbx::compiler ALIAS lbx-compiler)
add_library(ladybyte-lbx ALIAS lbx-compiler)
add_library(ladybyte::lbx ALIAS lbx-compiler)
set_target_properties(lbx-compiler PROPERTIES EXPORT_NAME compiler OUTPUT_NAME lbx)
target_include_directories(lbx-compiler PRIVATE src)
target_compile_features(lbx-compiler PUBLIC cxx_std_23)
file(GLOB public_headers CONFIGURE_DEPENDS include/lbx/*.h)
target_sources(lbx-compiler PUBLIC FILE_SET HEADERS BASE_DIRS include
    FILES ${public_headers} include/ladybyte/lbx/compiler.h)
add_executable(lbxc tools/lbxc/main.cc)
add_executable(lbx::lbxc ALIAS lbxc)
add_executable(ladybyte::lbxc ALIAS lbxc)
target_link_libraries(lbxc PRIVATE lbx::compiler)
include(cmake/LadybyteLbx.cmake)

set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/LBX")
configure_package_config_file(cmake/LBXConfig.cmake.in LBXConfig.cmake INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file(LBXConfigVersion.cmake COMPATIBILITY SameMinorVersion)
install(TARGETS lbx-compiler lbxc EXPORT LBXTargets FILE_SET HEADERS)
install(EXPORT LBXTargets NAMESPACE lbx:: DESTINATION "${package_dir}")
install(FILES cmake/LBXFunctions.cmake "${CMAKE_CURRENT_BINARY_DIR}/LBXConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/LBXConfigVersion.cmake" DESTINATION "${package_dir}")
install(FILES cmake/LadybyteLbx.cmake cmake/LadybyteLbxConfig.cmake cmake/LBXFunctions.cmake
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/LadybyteLbx")

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND (PROJECT_IS_TOP_LEVEL OR TARGET ladybyte::ui OR LBX_BUILD_TESTS))
    if(NOT TARGET Catch2::Catch2WithMain)
        include(cmake/Catch2Dependency.cmake)
    endif()
    add_subdirectory(tests)
endif()

if(EMSCRIPTEN)
    # Parser recovery and profile validation use C++ exceptions.
    target_compile_options(lbx-compiler PUBLIC -fwasm-exceptions)
    target_link_options(lbx-compiler INTERFACE -fwasm-exceptions)
    add_executable(lbx-wasm tools/wasm/bindings.cc)
    target_link_libraries(lbx-wasm PRIVATE lbx::compiler)
    set_target_properties(lbx-wasm PROPERTIES OUTPUT_NAME lbx SUFFIX ".cjs")
    target_link_options(lbx-wasm PRIVATE --bind --no-entry
        -sMODULARIZE=1 -sEXPORT_NAME=createLbx -sENVIRONMENT=node
        -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4194304 -sFILESYSTEM=0)
    if(BUILD_TESTING)
        find_program(LBX_NODE node REQUIRED)
        add_test(NAME wasm COMMAND "${LBX_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/wasm.cjs"
            "$<TARGET_FILE:lbx-wasm>")
    endif()
endif()
