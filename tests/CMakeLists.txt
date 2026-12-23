add_executable(ladybyte-lbx-tests unit/compiler.cc unit/tooling.cc conformance/fixtures.cc regression/malformed.cc)
target_link_libraries(ladybyte-lbx-tests PRIVATE lbx::compiler Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-lbx-tests TEST_PREFIX "lbx.")

if(NOT CMAKE_CROSSCOMPILING)
    add_subdirectory(../examples examples)
    add_test(NAME lbx.core COMMAND lbx-core-example)
    add_test(NAME lbx.basic COMMAND lbx-basic)

    add_test(NAME lbx.incremental COMMAND ${CMAKE_COMMAND}
        "-Dcompiler=$<TARGET_FILE:lbxc>" "-Dgenerator=${CMAKE_GENERATOR}"
        "-Droot=${CMAKE_CURRENT_BINARY_DIR}/incremental" "-Dconfig=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/incremental.cmake")
    if(TARGET ladybyte::ui)
        add_executable(ladybyte-lbx-integration profiles/integration.cc)
        set(integration_inputs profiles/view.lbx profiles/view.lbxh profiles/nested/item.lbxh)
        if(TARGET ladybyte::assets)
            list(APPEND integration_inputs profiles/resources.lbx)
            target_link_libraries(ladybyte-lbx-integration PRIVATE ladybyte::assets)
        endif()
        ladybyte_add_lbx_sources(ladybyte-lbx-integration ${integration_inputs} INCLUDE_DIRECTORIES profiles)
        target_compile_definitions(ladybyte-lbx-integration PRIVATE LBX_TEST=1)
        target_link_libraries(ladybyte-lbx-integration PRIVATE ladybyte::ui Catch2::Catch2WithMain)
        catch_discover_tests(ladybyte-lbx-integration TEST_PREFIX "lbx.")
    endif()
endif()
add_test(NAME lbx.grammar COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_SOURCE_DIR}/grammar.cmake")

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME lbx.package COMMAND ${CMAKE_COMMAND}
        "-Dcompiler=$<TARGET_FILE:lbxc>" "-Dgenerator=${CMAKE_GENERATOR}"
        "-Dsource=${PROJECT_SOURCE_DIR}" "-Dbuild=${PROJECT_BINARY_DIR}" "-Dconfig=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/package.cmake")
endif()

add_test(NAME lbx.cli COMMAND ${CMAKE_COMMAND} "-Dcompiler=$<TARGET_FILE:lbxc>"
    "-Droot=${CMAKE_CURRENT_BINARY_DIR}/cli" -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/cli.cmake")
