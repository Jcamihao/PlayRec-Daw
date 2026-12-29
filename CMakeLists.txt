cmake_minimum_required(VERSION 3.22)

project(daw VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_compile_definitions(JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
# Clipes de áudio em slot seguem o andamento do projeto: precisam de time stretch (SoundTouch, LGPL).
add_compile_definitions(TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)

add_subdirectory(third_party/JUCE)
add_subdirectory(third_party/tracktion_engine/modules)

add_library(daw_core INTERFACE)
target_include_directories(daw_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(daw_core INTERFACE cxx_std_20)

add_library(daw_engine STATIC
    engine/Backend.cpp
    engine/EngineContext.cpp
    engine/EventLoop.cpp
    engine/MixerParameters.cpp
    engine/NoteIds.cpp
    engine/PluginScan.cpp
    engine/PluginWindow.cpp
    engine/RecordingInputs.cpp
    engine/TracktionClips.cpp
    engine/TracktionDevices.cpp
    engine/TracktionExporter.cpp
    engine/TracktionGroups.cpp
    engine/TracktionHistory.cpp
    engine/TracktionMixer.cpp
    engine/TracktionNotes.cpp
    engine/TracktionPlugins.cpp
    engine/TracktionProject.cpp
    engine/TracktionSession.cpp
    engine/TracktionTracks.cpp
    engine/TracktionTransport.cpp
    engine/Takes.cpp
    engine/TracktionTakes.cpp)
target_link_libraries(daw_engine PUBLIC daw_core PRIVATE tracktion::tracktion_engine)

add_executable(daw_console
    app/main.cpp
    app/CommandRegistry.cpp
    app/ConsoleInput.cpp
    app/commands/clips.cpp
    app/commands/colours.cpp
    app/commands/devices.cpp
    app/commands/groups.cpp
    app/commands/export.cpp
    app/commands/history.cpp
    app/commands/mixer.cpp
    app/commands/notes.cpp
    app/commands/plugins.cpp
    app/commands/project.cpp
    app/commands/session.cpp
    app/commands/takes.cpp
    app/commands/tracks.cpp
    app/commands/transport.cpp)
target_link_libraries(daw_console PRIVATE daw_engine)
