add_executable(ladybyte-lbx-tests compiler.cc)
target_link_libraries(ladybyte-lbx-tests PRIVATE ladybyte::lbx Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-lbx-tests TEST_PREFIX "lbx.")

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(lbx-core-example)
    ladybyte_add_lbx_sources(lbx-core-example core.lbx PROFILE core)
    add_test(NAME lbx.core COMMAND lbx-core-example)

    add_test(NAME lbx.incremental COMMAND ${CMAKE_COMMAND}
        "-Dcompiler=$<TARGET_FILE:lbxc>" "-Dgenerator=${CMAKE_GENERATOR}"
        "-Droot=${CMAKE_CURRENT_BINARY_DIR}/incremental" "-Dconfig=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/incremental.cmake")
    if(TARGET ladybyte::ui)
        add_executable(ladybyte-lbx-integration integration.cc)
        set(integration_inputs view.lbx view.lbxh nested/item.lbxh)
        if(TARGET ladybyte::assets)
            list(APPEND integration_inputs resources.lbx)
            target_link_libraries(ladybyte-lbx-integration PRIVATE ladybyte::assets)
        endif()
        ladybyte_add_lbx_sources(ladybyte-lbx-integration ${integration_inputs})
        target_compile_definitions(ladybyte-lbx-integration PRIVATE LBX_TEST=1)
        target_link_libraries(ladybyte-lbx-integration PRIVATE ladybyte::ui Catch2::Catch2WithMain)
        catch_discover_tests(ladybyte-lbx-integration TEST_PREFIX "lbx.")
    endif()
endif()
