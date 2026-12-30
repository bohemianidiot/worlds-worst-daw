# The app icon (Stephen's design). JUCE draws every size, 16 to 256 px, from this one SVG.
juce_add_gui_app(WorldsWorstDAW
    PRODUCT_NAME "WorldsWorstDAW"
    MICROPHONE_PERMISSION_ENABLED TRUE   # macOS asks before an app may record, and sends silence if the app never asks
    MICROPHONE_PERMISSION_TEXT "The World's Worst DAW records the audio inputs you arm."
    ICON_BIG "${PROJECT_SOURCE_DIR}/resources/icon/icon.svg")

# Editing the SVG reconfigures, so the icon is redrawn.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/icon/icon.svg")
if(WIN32)
    # JUCE makes icon.ico from the SVG when CMake configures, and compiles it into the exe through a resource file.
    # Neither step notices a new icon by itself (the exe kept the old one), so a new icon.ico recompiles the resources.
    get_target_property(juce_generated WorldsWorstDAW JUCE_GENERATED_SOURCES_DIRECTORY)
    set_source_files_properties("${juce_generated}/WorldsWorstDAW_resources.rc" PROPERTIES OBJECT_DEPENDS "${juce_generated}/icon.ico")
endif()

target_sources(WorldsWorstDAW PRIVATE
    Main.cpp
    Snapshot.cpp
    DemoSong.cpp
    ${WWD_PLATFORM_SOURCES}
    engine/AudioEngine.cpp
    engine/Settings.cpp
    engine/Automation.cpp
    engine/Beat.cpp
    engine/CellRecorder.cpp
    engine/ClipTime.cpp
    engine/RowChannels.cpp
    engine/Slicing.cpp
    engine/Clips.cpp
    engine/ComputerKeys.cpp
    engine/Browser.cpp
    engine/Devices.cpp
    engine/DrumSounds.cpp
    engine/Presets.cpp
    engine/Editing.cpp
    engine/Effects.cpp
    engine/Vocoder.cpp
    engine/Bounce.cpp
    engine/Join.cpp
    engine/Export.cpp
    engine/FollowActions.cpp
    engine/Instruments.cpp
    engine/Wavetable.cpp
    engine/MidiEffects.cpp
    engine/Grid.cpp
    engine/Guide.cpp
    engine/LoudnessMeter.cpp
    engine/MidiLearn.cpp
    engine/MidiMap.cpp
    engine/MixDevices.cpp
    engine/Controllers.cpp
    engine/Groove.cpp
    engine/Notes.cpp
    engine/Modulation.cpp
    engine/NoteDrives.cpp
    engine/SourceReading.cpp
    engine/RackChains.cpp
    engine/Racks.cpp
    engine/NoteLines.cpp
    engine/LoopTempo.cpp
    engine/Onsets.cpp
    engine/NoteAdjust.cpp
    engine/NoteLayers.cpp
    engine/TimeValue.cpp
    engine/MidiFiles.cpp
    engine/Mixer.cpp
    engine/PluginScanner.cpp
    engine/Preview.cpp
    engine/Recorder.cpp
    engine/Sampler.cpp
    engine/Session.cpp
    engine/Song.cpp
    engine/SongParts.cpp
    engine/SongPiece.cpp
    engine/TakeJournal.cpp
    engine/Takes.cpp
    engine/Tracks.cpp
    engine/Timeline.cpp
    engine/StockDsp.cpp
    engine/Transport.cpp
    engine/UtilityPlugin.cpp
    ui/Actions.cpp
    ui/FontList.cpp
    ui/LookPage.cpp
    ui/LookCode.cpp
    ui/LookEverything.cpp
    ui/ColourPicker.cpp
    ui/CommandPalette.cpp
    ui/ComputerKeyboard.cpp
    ui/CurveLaneEditor.cpp
    ui/LaneStack.cpp
    ui/InnerDock.cpp
    ui/KeysPage.cpp
    ui/Shortcuts.cpp
    ui/NotesLayout.cpp
    ui/ArrangementView.cpp
    ui/ArrangementViewActions.cpp
    ui/ArrangementViewDrops.cpp
    ui/ArrangementViewHeaders.cpp
    ui/ArrangementViewMouse.cpp
    ui/ArrangementViewPaint.cpp
    ui/ArrangementViewTakes.cpp
    ui/AudioView.cpp
    ui/BeatView.cpp
    ui/BrowserPanel.cpp
    ui/FrameTimeOverlay.cpp
    ui/GuideView.cpp
    ui/SoundDrop.cpp
    ui/SongWatcher.cpp
    ui/DockHost.cpp
    ui/PopOutWindow.cpp
    ui/WorkspaceBar.cpp
    ui/Workspace.cpp
    ui/DeviceFace.cpp
    ui/DeviceControls.cpp
    ui/DeviceLayout.cpp
    ui/DevicePanel.cpp
    ui/Knob.cpp
    ui/MapSpot.cpp
    ui/ModulationRail.cpp
    ui/RackHead.cpp
    ui/InsertList.cpp
    ui/MixerPortal.cpp
    ui/MixerView.cpp
    ui/NoteSelection.cpp
    ui/NoteAdjustments.cpp
    ui/NoteAdjustmentTabs.cpp
    ui/PortalIcons.cpp
    ui/PortalRows.cpp
    ui/PropertiesBeside.cpp
    ui/ClipRows.cpp
    ui/TrackRows.cpp
    ui/ArrangementPortal.cpp
    ui/BeatPortal.cpp
    ui/SessionPortal.cpp
    ui/ParameterRows.cpp
    ui/Portal.cpp
    ui/NotesView.cpp
    ui/NotesViewEdits.cpp
    ui/NotesViewLanes.cpp
    ui/NotesViewMouse.cpp
    ui/NotesViewPaint.cpp
    ui/NotesViewTools.cpp
    ui/NotesPortal.cpp
    ui/NoteToolOptions.cpp
    ui/PenRows.cpp
    ui/Tools.cpp
    ui/OperationCard.cpp
    ui/GrooveShape.cpp
    ui/GrooveButton.cpp
    ui/Container.cpp
    ui/Panel.cpp
    ui/PanelPicture.cpp
    ui/PluginWindow.cpp
    ui/PluginsSection.cpp
    ui/RoutingMatrix.cpp
    ui/Selection.cpp
    ui/SessionView.cpp
    ui/SettingRows.cpp
    ui/SettingsPage.cpp
    ui/StatusBar.cpp
    ui/StyleMenu.cpp
    ui/TimelineRuler.cpp
    ui/TransportBar.cpp
    ui/theme/Elements.cpp
    ui/theme/Look.cpp
    ui/theme/LookWords.cpp
    ui/theme/KeepingUp.cpp
    ui/theme/LookPaint.cpp
    ui/theme/Register.cpp
    ui/theme/Icons.cpp
    ui/theme/Fonts.cpp
    ui/theme/Material.cpp
    ui/theme/Pack.cpp
    ui/theme/PostEffect.cpp
    ui/theme/TrackMark.cpp
    ui/theme/RenderCaches.cpp
    ui/theme/Theme.cpp
    ui/theme/ThemedWindow.cpp
    ui/theme/ThemeText.cpp
    ui/theme/ThemeLookAndFeel.cpp
    ui/theme/ThemeManager.cpp)

target_include_directories(WorldsWorstDAW PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Tracktion's time stretcher, with Signalsmith Stretch behind it (docs/systems/time-and-pitch.md).
target_include_directories(WorldsWorstDAW PRIVATE ${PROJECT_SOURCE_DIR}/src/engine/stretch)
target_include_directories(WorldsWorstDAW SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/external/signalsmith-stretch)
target_compile_definitions(WorldsWorstDAW PRIVATE TRACKTION_ENABLE_TIMESTRETCH_RUBBERBAND=1)

# ASIO (Windows only): Steinberg's SDK headers, used under their GPLv3 option (see docs/decisions.md).
if(WIN32)
    target_include_directories(WorldsWorstDAW PRIVATE ${PROJECT_SOURCE_DIR}/external/asiosdk/common)
    target_compile_definitions(WorldsWorstDAW PRIVATE JUCE_ASIO=1)
endif()

target_compile_definitions(WorldsWorstDAW PRIVATE
    JUCE_PLUGINHOST_AU=$<BOOL:${APPLE}>   # host Audio Units on macOS (decisions.md 2026-12-09)
    JUCE_PLUGINHOST_VST3=1   # host VST3 plugins (the SDK ships inside JUCE)
    JUCE_WEB_BROWSER=0   # don't build JUCE's embedded web browser; nothing uses it
    JUCE_USE_MP3AUDIOFORMAT=1   # read MP3s (JUCE's own decoder; decisions.md 2026-12-11)
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:WorldsWorstDAW,JUCE_VERSION>")

target_link_libraries(WorldsWorstDAW
    PRIVATE
        tracktion::tracktion_engine
        WorldsWorstDAWResources
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
