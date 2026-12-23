# Tests that this build leaves out appear in ctest as "Skipped", with the reason,
# instead of missing. Include last, when every other test is registered.
if(NOT PROJECT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    return() # a game project: the engine's own tests aren't its business
endif()

get_property(GBARECOMP_KNOWN_TESTS DIRECTORY "${PROJECT_SOURCE_DIR}" PROPERTY TESTS)
foreach(dir tests/link tests/timing)
    get_property(tests DIRECTORY "${PROJECT_SOURCE_DIR}/${dir}" PROPERTY TESTS)
    list(APPEND GBARECOMP_KNOWN_TESTS ${tests})
endforeach()

function(gbarecomp_skipped_tests reason)
    foreach(name IN LISTS ARGN)
        if(NOT name IN_LIST GBARECOMP_KNOWN_TESTS)
            add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}" -E echo "NOT BUILT: needs ${reason}")
            set_tests_properties(${name} PROPERTIES SKIP_REGULAR_EXPRESSION "NOT BUILT: needs")
            message(STATUS "gbarecomp: test ${name} not built, needs ${reason}")
        endif()
    endforeach()
endfunction()

gbarecomp_skipped_tests("SDL2" stereo_audio_stream_tests presentation_upload_tests)
gbarecomp_skipped_tests("SDL2 and a build without GBARECOMP_RUNTIME_UI_ROOT" host_stereo_tests)
gbarecomp_skipped_tests("SDL2 and -DGBARECOMP_RUNTIME_UI_ROOT=<recomp-ui>"
    gba_menu_input_contract gba_controller_menu_contract gba_touch_controls_contract)
gbarecomp_skipped_tests("SDL2, -DGBARECOMP_RUNTIME_UI_ROOT=<recomp-ui> and GCC, not on macOS"
    gba_display_contract gba_fps_overlay_contract)
gbarecomp_skipped_tests("-DGBARECOMP_ENABLE_MODS=ON"
    mod_rom_data_tests mod_runtime_tests)
gbarecomp_skipped_tests("-DGBARECOMP_ENABLE_MODS=ON and -DGBARECOMP_RUNTIME_UI_ROOT=<recomp-ui>"
    mod_resource_ui_tests mod_diagnostics_ui_tests)
gbarecomp_skipped_tests("-DGBARECOMP_ENABLE_MODS=ON, SDL2, -DGBARECOMP_RUNTIME_UI_ROOT=<recomp-ui> and GCC, not on macOS"
    mod_native_save_path)
gbarecomp_skipped_tests("-DGBARECOMP_ENABLE_HQ2X=ON and SDL2" hq2x_filter)
gbarecomp_skipped_tests("-DGBARECOMP_ROM_ARCHIVES=ON" rom_input_tests)
gbarecomp_skipped_tests("Node.js"
    web_host_unit_tests web_host_lifecycle_tests web_host_input_tests web_host_touch_tests
    web_audio_worklet_tests web_save_mount_tests web_save_bootstrap_tests web_asset_store_tests
    web_bootstrap_tests web_config_bootstrap_tests)
gbarecomp_skipped_tests("Python 3"
    web_runtime_config_tests symbol_import_golden strict_interpreter_tests diagnostic_replay_args_test
    recomp_json_tests)
gbarecomp_skipped_tests("Python 3, and no cross-compiling" netplay_optimization_identity)
gbarecomp_skipped_tests("Unix with bash, desktop-file-validate and Python 3 with PyYAML"
    packaging_generation_checks)
gbarecomp_skipped_tests("-DGBARECOMP_NATIVE_REGIONS=ON"
    native_region_admission_tests native_region_function_tests)
gbarecomp_skipped_tests("-DGBARECOMP_NATIVE_DRAW_JOBS=ON" draw_memory_bus_tests)
gbarecomp_skipped_tests("-DGBARECOMP_BUILD_PERFORMANCE_TOOLS=ON" audio_capture_qualification)
gbarecomp_skipped_tests("gba-suite (GBA_SUITE_ROOT)" test_rom_arm test_rom_thumb)
gbarecomp_skipped_tests("arm-none-eabi-gcc or an assembled fixture ROM" link_rom_tests timing_rom_tests)
gbarecomp_skipped_tests("the mGBA reference program" link_mgba_differential timing_mgba_differential)
gbarecomp_skipped_tests("-DGBARECOMP_SELFHEAL_MC_DIR=<built game>"
    selfheal_stage2_bios_identical selfheal_coverage_sweep)
if(NOT GBARECOMP_NETPLAY OR NOT Python3_Interpreter_FOUND)
    gbarecomp_skipped_tests("-DGBARECOMP_NETPLAY=ON, and Python 3 for the loopback tests"
        multiplayer_netplay_tests multiplayer_launch_tests multiplayer_view_tests multiplayer_loopback_and_match_tests)
endif()
gbarecomp_skipped_tests("a real graphics card: build and run it by hand"
    native_gpu_jobs_tests high_resolution_gpu_tests)
