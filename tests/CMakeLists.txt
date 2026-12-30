juce_add_console_app(WorldsWorstDAWTests)

# The engine and theme sources under test are compiled straight into the test app. Tests never open a real device.
target_sources(WorldsWorstDAWTests PRIVATE
    TestMain.cpp
    PluginCheck.cpp
    platform/Pump_$<IF:$<PLATFORM_ID:Darwin>,mac.mm,win.cpp>
    SanityTest.cpp
    AudioEngineTest.cpp
    SettingsTest.cpp
    TransportTest.cpp
    PackTest.cpp
    ThemeTest.cpp
    SongTest.cpp
    RecoveryTest.cpp
    EditingTest.cpp
    GridTest.cpp
    GuideTest.cpp
    BounceTest.cpp
    JoinTest.cpp
    ExportTest.cpp
    SongWatcherTest.cpp
    DevicesTest.cpp
    DeviceKitTest.cpp
    UtilityTest.cpp
    MixerPartsTest.cpp
    MixerTest.cpp
    MixDevicesTest.cpp
    StockDevicesTest.cpp
    ModulationTest.cpp
    NoteDrivesTest.cpp
    SongSourcesTest.cpp
    RacksTest.cpp
    RackChainsTest.cpp
    SelectedPartsTest.cpp
    SessionTest.cpp
    CellLaunchTest.cpp
    CellRecordTest.cpp
    SongPartsTest.cpp
    NoteLinesTest.cpp
    PresetsTest.cpp
    LoudnessTest.cpp
    SamplerTest.cpp
    HostedPluginTest.cpp
    TakesTest.cpp
    TracksTest.cpp
    BeatTest.cpp
    ClipsTest.cpp
    NotesTest.cpp
    BrowserTest.cpp
    SourceRulesTest.cpp
    PanelTest.cpp
    ContainerTest.cpp
    KeepingUpTest.cpp
    LookTest.cpp
    WorkspaceTest.cpp
    WorkspaceFitTest.cpp
    WrittenNotesTest.cpp
    PortabilityTest.cpp
    ActionsTest.cpp
    MidiMapTest.cpp
    AutomationTest.cpp
    ControllersTest.cpp
    NoteAdjustmentsTest.cpp
    PortalTest.cpp
    PropertiesTest.cpp
    NoteToolsTest.cpp
    ComputerKeysTest.cpp
    NoteAdjustTest.cpp
    NoteLayersTest.cpp
    TimeAndPitchTest.cpp
    TimelineTest.cpp
    NotesLayoutTest.cpp
    ViewsTest.cpp
    ${WWD_PLATFORM_SOURCES}
    ${PROJECT_SOURCE_DIR}/src/engine/AudioEngine.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Settings.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Automation.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Beat.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/CellRecorder.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/ClipTime.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/RowChannels.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Slicing.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Clips.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Browser.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Devices.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Editing.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Effects.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Vocoder.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/DrumSounds.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Presets.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Bounce.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Join.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Export.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/FollowActions.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Instruments.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Wavetable.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MidiEffects.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/ComputerKeys.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Grid.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Guide.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/LoudnessMeter.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MidiLearn.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MidiMap.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MixDevices.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Controllers.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Groove.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Notes.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Modulation.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/NoteDrives.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/SourceReading.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/RackChains.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Racks.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/NoteLines.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/LoopTempo.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Onsets.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/NoteAdjust.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/NoteLayers.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/TimeValue.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MidiFiles.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Preview.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Mixer.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Recorder.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Sampler.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Song.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Session.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/SongParts.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/SongPiece.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/TakeJournal.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Takes.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Tracks.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Timeline.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/StockDsp.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Transport.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/UtilityPlugin.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/SongWatcher.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Actions.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Shortcuts.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Selection.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Elements.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Look.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/LookWords.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/KeepingUp.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/LookPaint.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Register.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Icons.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Fonts.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Material.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Pack.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/PostEffect.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/TrackMark.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/RenderCaches.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/Theme.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/ThemeLookAndFeel.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/ThemeManager.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/theme/ThemeText.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Container.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Panel.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PanelPicture.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Workspace.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/CurveLaneEditor.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/InnerDock.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/LaneStack.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesLayout.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/SettingRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/StyleMenu.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NoteAdjustments.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NoteAdjustmentTabs.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PortalIcons.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PortalRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Portal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PropertiesBeside.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ClipRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/TrackRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementPortal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/BeatPortal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/SessionPortal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/SessionView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/BeatView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/GrooveShape.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Knob.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/MapSpot.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ModulationRail.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/RackHead.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/DevicePanel.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ParameterRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NoteToolOptions.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PenRows.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/Tools.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesPortal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesViewEdits.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesViewLanes.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesViewMouse.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesViewPaint.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NotesViewTools.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/NoteSelection.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/GrooveButton.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/OperationCard.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewActions.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewDrops.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewHeaders.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewMouse.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewPaint.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ArrangementViewTakes.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/DeviceFace.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/DeviceControls.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/DeviceLayout.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/InsertList.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/MixerPortal.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/MixerView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/WorkspaceBar.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/ColourPicker.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/AudioView.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/SoundDrop.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/StatusBar.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/TimelineRuler.cpp)

target_include_directories(WorldsWorstDAWTests PRIVATE ${PROJECT_SOURCE_DIR}/src)

# Tracktion's time stretcher, with Signalsmith Stretch behind it (docs/systems/time-and-pitch.md).
target_include_directories(WorldsWorstDAWTests PRIVATE ${PROJECT_SOURCE_DIR}/src/engine/stretch)
target_include_directories(WorldsWorstDAWTests SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/external/signalsmith-stretch)
target_compile_definitions(WorldsWorstDAWTests PRIVATE TRACKTION_ENABLE_TIMESTRETCH_RUBBERBAND=1)

target_compile_definitions(WorldsWorstDAWTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=$<BOOL:${APPLE}>
    WWD_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
    WWD_SOURCE_DIR="${PROJECT_SOURCE_DIR}/src"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:WorldsWorstDAW,JUCE_VERSION>")

target_link_libraries(WorldsWorstDAWTests
    PRIVATE
        tracktion::tracktion_engine
        WorldsWorstDAWResources
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# CTest runs the test app's parts at once (the test presets set how many): together they are every test (TestMain.cpp).
set(WWD_TEST_PARTS 12)   # more than run at once, so one long part does not hold up the rest
foreach(part RANGE 1 ${WWD_TEST_PARTS})
    add_test(NAME WorldsWorstDAWTests-${part} COMMAND WorldsWorstDAWTests --part=${part}/${WWD_TEST_PARTS})
    set_tests_properties(WorldsWorstDAWTests-${part} PROPERTIES TIMEOUT 900)   # a hung test fails the run
endforeach()

# The app itself: it opens, shows every panel and closes, beside the parts (build.md "The app itself").
add_test(NAME AppOpensAndCloses COMMAND WorldsWorstDAW --check-start)
set_tests_properties(AppOpensAndCloses PROPERTIES TIMEOUT 180)   # as a crash that puts up a dialog, or a question, would hang it

# The app again, going round every theme while a song plays (build.md "The app itself").
add_test(NAME AppSwitchesThemes COMMAND WorldsWorstDAW --check-themes)
set_tests_properties(AppSwitchesThemes PROPERTIES TIMEOUT 900)

# Theme tests hold a dozen whole resolved themes in one test function; in Debug, MSVC gives each its own stack slot,
# which outgrew Windows' default 1 MB stack. 8 MB, as macOS gives the main thread anyway.
if(MSVC)
    target_link_options(WorldsWorstDAWTests PRIVATE /STACK:8388608)
endif()
