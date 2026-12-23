cmake_minimum_required(VERSION 4.0)
project(LadybyteLbx VERSION 0.1.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(cmake/Catch2Dependency.cmake)
    endif()
endif()

include(GNUInstallDirs)
add_library(ladybyte-lbx STATIC src/scanner.cc src/parser.cc src/generator.cc src/dependencies.cc)
add_library(ladybyte::lbx ALIAS ladybyte-lbx)
set_target_properties(ladybyte-lbx PROPERTIES EXPORT_NAME lbx OUTPUT_NAME lb_lbx)
target_compile_features(ladybyte-lbx PUBLIC cxx_std_23)
target_sources(ladybyte-lbx PUBLIC FILE_SET HEADERS BASE_DIRS include
    FILES include/ladybyte/lbx/compiler.h)

add_executable(lbxc tools/lbxc.cc)
target_link_libraries(lbxc PRIVATE ladybyte::lbx)
include(cmake/LadybyteLbx.cmake)
install(TARGETS ladybyte-lbx lbxc EXPORT LadybyteLbxTargets FILE_SET HEADERS)
set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/LadybyteLbx")
install(EXPORT LadybyteLbxTargets NAMESPACE ladybyte:: DESTINATION "${package_dir}")
install(FILES cmake/LadybyteLbx.cmake cmake/LadybyteLbxConfig.cmake DESTINATION "${package_dir}")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
