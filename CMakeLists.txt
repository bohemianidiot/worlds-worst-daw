cmake_minimum_required(VERSION 3.25)

project(WorldsWorstDAW VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The OS-specific code: one file per OS behind src/platform/Platform.h. The app and the tests both compile it.
if(APPLE)
    enable_language(OBJCXX)
    set(WWD_PLATFORM_SOURCES ${PROJECT_SOURCE_DIR}/src/platform/Platform_mac.mm ${PROJECT_SOURCE_DIR}/src/platform/DeviceChanges_mac.mm)
    # JUCE's audio devices hear of changes through ours, on the message thread (audio-engine.md "Devices on the Mac").
    add_compile_definitions(AudioObjectAddPropertyListener=wwdAddDeviceListener AudioObjectRemovePropertyListener=wwdRemoveDeviceListener)
else()
    set(WWD_PLATFORM_SOURCES ${PROJECT_SOURCE_DIR}/src/platform/Platform_win.cpp)
endif()

# One JUCE copy, pinned to Tracktion's own reference (see docs/systems/build.md).
# Only Tracktion's modules folder is added: its root would pull in its nested JUCE and examples.
add_subdirectory(external/JUCE)
add_subdirectory(external/tracktion_engine/modules)

get_directory_property(JUCE_VERSION DIRECTORY external/JUCE DEFINITION JUCE_VERSION)
file(READ external/tracktion_engine/VERSION.md TRACKTION_VERSION)
string(STRIP "${TRACKTION_VERSION}" TRACKTION_VERSION)
message(STATUS "JUCE ${JUCE_VERSION}, Tracktion Engine ${TRACKTION_VERSION}")

# Fonts are Git LFS files. A clone without LFS has small pointer files instead, which would build a fontless app.
file(GLOB_RECURSE WWD_FONT_FILES "${PROJECT_SOURCE_DIR}/resources/fonts/*.ttf")
foreach(font IN LISTS WWD_FONT_FILES)
    file(READ "${font}" header LIMIT 24)
    if(header MATCHES "^version https://git-lfs")
        message(FATAL_ERROR "${font} is a Git LFS pointer, not a font. Run: git lfs install && git lfs pull")
    endif()
endforeach()

# Shipped themes, bundled fonts, the in-app guide and the stock presets, embedded in the exe (and the tests) as BinaryData.
file(GLOB WWD_THEME_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/themes/*.json" "${PROJECT_SOURCE_DIR}/resources/themes/looks/*.json"
     "${PROJECT_SOURCE_DIR}/resources/themes/look/*.look"
     "${PROJECT_SOURCE_DIR}/resources/themes/presets/*.json")
juce_add_binary_data(WorldsWorstDAWResources SOURCES ${WWD_THEME_FILES} ${WWD_FONT_FILES}
    "${PROJECT_SOURCE_DIR}/resources/help/guide.md" "${PROJECT_SOURCE_DIR}/resources/presets/stock.json")

add_subdirectory(src)
enable_testing()
add_subdirectory(tests)
