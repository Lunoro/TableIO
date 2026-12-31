# --- Test data ------------------------------------------------------------------------
# The invented in-house list is generated during the build, so the repository
# needs no binary test files. (Not with Qt's "offscreen" platform: there Qt does
# not find the font Arial on Windows and the PDF has no readable text.)
set(TABLEIO_SAMPLES_DIR "${CMAKE_CURRENT_BINARY_DIR}/samples")
set(_sample_pdf "${TABLEIO_SAMPLES_DIR}/inhouse-sample.pdf")

add_custom_command(
    OUTPUT "${_sample_pdf}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${TABLEIO_SAMPLES_DIR}"
    COMMAND "$<TARGET_FILE:make_sample_pdf>" "${_sample_pdf}"
    DEPENDS make_sample_pdf
    COMMENT "Erzeuge die Beispielliste für die Tests"
    VERBATIM)
add_custom_target(tableio_test_data DEPENDS "${_sample_pdf}")

# --- tableio_tests: one program with every test (see TestFramework.h) -----------------
qt_add_executable(tableio_tests
    TestFramework.h
    main.cpp
    TestSupport.h               TestSupport.cpp
    test_guest.cpp
    test_floorplan.cpp
    test_floorplan_scene.cpp
    test_event.cpp
    test_event_layout.cpp
    test_storage.cpp
    test_inhouse_parser.cpp
    test_service_list.cpp
    test_badges.cpp
    test_selected_row.cpp
    test_updates.cpp
    test_ui_models.cpp
    test_ui_dialogs.cpp
    test_ui_mainwindow.cpp
    test_ui_editor.cpp
    test_ui_palette.cpp
    test_screenshots.cpp
    test_demo_files.cpp)
target_link_libraries(tableio_tests PRIVATE tableio_ui Qt6::Network tableio_options)
target_compile_definitions(tableio_tests PRIVATE TABLEIO_SAMPLES_DIR="${TABLEIO_SAMPLES_DIR}")
set_target_properties(tableio_tests PROPERTIES
    WIN32_EXECUTABLE OFF
    MACOSX_BUNDLE OFF)
add_dependencies(tableio_tests tableio_test_data)
tableio_use_runtime(tableio_tests)

add_test(NAME tableio_tests COMMAND tableio_tests)
set_tests_properties(tableio_tests PROPERTIES TIMEOUT 600)
