juce_add_gui_app(WorldsWorstDAW
    PRODUCT_NAME "WorldsWorstDAW")

target_sources(WorldsWorstDAW PRIVATE Main.cpp)

target_compile_definitions(WorldsWorstDAW PRIVATE
    JUCE_WEB_BROWSER=0   # don't build JUCE's embedded web browser; nothing uses it
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:WorldsWorstDAW,JUCE_VERSION>")

# Tracktion is linked now so we know it compiles in our setup; the Engine is created in 1.1.
target_link_libraries(WorldsWorstDAW
    PRIVATE
        tracktion::tracktion_engine
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
