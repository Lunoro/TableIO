# make_sample_pdf: writes an invented in-house list in Protel's layout.
# The tests generate their input with it during the build.
qt_add_executable(make_sample_pdf make_sample_pdf.cpp)
target_link_libraries(make_sample_pdf PRIVATE Qt6::Gui tableio_options)
set_target_properties(make_sample_pdf PROPERTIES
    WIN32_EXECUTABLE OFF
    MACOSX_BUNDLE OFF)
tableio_use_runtime(make_sample_pdf)

# gen_default_floorplan.py is run by hand when the default plan changes:
#   python tools/gen_default_floorplan.py resources/default-floorplan.json
