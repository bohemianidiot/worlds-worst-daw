juce_add_console_app(WorldsWorstDAWTests)

target_sources(WorldsWorstDAWTests PRIVATE
    TestMain.cpp
    SanityTest.cpp)

# Later steps link the modules their tests need (e.g. tracktion::tracktion_engine).
target_link_libraries(WorldsWorstDAWTests
    PRIVATE
        juce::juce_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_test(NAME WorldsWorstDAWTests COMMAND WorldsWorstDAWTests)
