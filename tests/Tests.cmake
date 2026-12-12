# Unit tests (Catch2) and the UI snapshot tool. Included from the top-level CMakeLists.txt so that
# Katachi's strict warning flags (set per source file) also apply here.

juce_add_console_app(KatachiTests PRODUCT_NAME "KatachiTests")
target_sources(KatachiTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/FilterResponseTests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/ProcessorTests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/JuceListener.cpp)
target_include_directories(KatachiTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(KatachiTests PRIVATE KatachiCore Catch2::Catch2WithMain)
kotoba_ui_add_to(KatachiTests)
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/FilterResponseTests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/ProcessorTests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/JuceListener.cpp
    PROPERTIES COMPILE_OPTIONS "${KATACHI_WARNING_FLAGS}")

add_test(NAME KatachiTests COMMAND KatachiTests --durations yes)

# UI snapshot tool (not a test: renders the editor to a PNG for the README / visual checks).
juce_add_console_app(KatachiSnapshot PRODUCT_NAME "KatachiSnapshot")
target_sources(KatachiSnapshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/Snapshot.cpp)
target_link_libraries(KatachiSnapshot PRIVATE KatachiCore)
kotoba_ui_add_to(KatachiSnapshot)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/tests/Snapshot.cpp PROPERTIES COMPILE_OPTIONS "${KATACHI_WARNING_FLAGS}")
