# The app icon (Stephen's design). JUCE draws the small SVG for the 16/32/48 px sizes and the big one for 256 px.
juce_add_gui_app(WorldsWorstDAW
    PRODUCT_NAME "WorldsWorstDAW"
    ICON_BIG "${PROJECT_SOURCE_DIR}/resources/icon/icon.svg"
    ICON_SMALL "${PROJECT_SOURCE_DIR}/resources/icon/icon-small.svg")

target_sources(WorldsWorstDAW PRIVATE
    Main.cpp
    engine/AudioEngine.cpp
    engine/Devices.cpp
    engine/LoudnessMeter.cpp
    engine/MidiLearn.cpp
    engine/MixDevices.cpp
    engine/Mixer.cpp
    engine/PluginScanner.cpp
    engine/Song.cpp
    engine/StockDsp.cpp
    engine/Transport.cpp
    engine/UtilityPlugin.cpp
    ui/AppearanceSection.cpp
    ui/ArrangementView.cpp
    ui/DevicePanel.cpp
    ui/Knob.cpp
    ui/MixerView.cpp
    ui/PluginWindow.cpp
    ui/PluginsSection.cpp
    ui/RoutingWindow.cpp
    ui/SettingsWindow.cpp
    ui/StatusBar.cpp
    ui/TransportBar.cpp
    ui/theme/Fonts.cpp
    ui/theme/Theme.cpp
    ui/theme/ThemedWindow.cpp
    ui/theme/ThemeLookAndFeel.cpp
    ui/theme/ThemeManager.cpp)

# ASIO: Steinberg's SDK headers, used under their GPLv3 option (see docs/decisions.md).
target_include_directories(WorldsWorstDAW PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/external/asiosdk/common)

target_compile_definitions(WorldsWorstDAW PRIVATE
    JUCE_ASIO=1
    JUCE_PLUGINHOST_VST3=1   # host VST3 plugins (the SDK ships inside JUCE)
    JUCE_WEB_BROWSER=0   # don't build JUCE's embedded web browser; nothing uses it
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:WorldsWorstDAW,JUCE_VERSION>")

target_link_libraries(WorldsWorstDAW
    PRIVATE
        tracktion::tracktion_engine
        WorldsWorstDAWResources
        dwmapi   # dark title bar
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
