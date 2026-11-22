cmake_minimum_required(VERSION 3.25)

project(WorldsWorstDAW VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# One JUCE copy, pinned to Tracktion's own reference (see docs/systems/build.md).
# Only Tracktion's modules folder is added: its root would pull in its nested JUCE and examples.
add_subdirectory(external/JUCE)
add_subdirectory(external/tracktion_engine/modules)

get_directory_property(JUCE_VERSION DIRECTORY external/JUCE DEFINITION JUCE_VERSION)
file(READ external/tracktion_engine/VERSION.md TRACKTION_VERSION)
string(STRIP "${TRACKTION_VERSION}" TRACKTION_VERSION)
message(STATUS "JUCE ${JUCE_VERSION}, Tracktion Engine ${TRACKTION_VERSION}")

add_subdirectory(src)
enable_testing()
add_subdirectory(tests)
