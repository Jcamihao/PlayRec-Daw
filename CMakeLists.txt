cmake_minimum_required(VERSION 3.22)

project(daw VERSION 0.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_compile_definitions(JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
# Clipes de áudio em slot seguem o andamento do projeto: precisam de time stretch (SoundTouch, LGPL).
add_compile_definitions(TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)

# ASIO: o SDK da Steinberg não vem no repositório (a licença exige aceite). Desligado por padrão.
# Ligar: cmake -DDAW_ASIO=ON -DDAW_ASIO_SDK_DIR=<pasta do SDK, fora do repo>
option(DAW_ASIO "Inclui o driver ASIO (exige o ASIO SDK em DAW_ASIO_SDK_DIR)" OFF)
set(DAW_ASIO_SDK_DIR "" CACHE PATH "Pasta do ASIO SDK da Steinberg (fora do repositório)")
if(DAW_ASIO)
    file(GLOB_RECURSE DAW_ASIO_IASIODRV "${DAW_ASIO_SDK_DIR}/*iasiodrv.h")
    if(NOT DAW_ASIO_IASIODRV)
        message(FATAL_ERROR "DAW_ASIO=ON: iasiodrv.h não achado em DAW_ASIO_SDK_DIR='${DAW_ASIO_SDK_DIR}'")
    endif()
    list(GET DAW_ASIO_IASIODRV 0 DAW_ASIO_IASIODRV)
    get_filename_component(DAW_ASIO_INCLUDE "${DAW_ASIO_IASIODRV}" DIRECTORY)
    add_compile_definitions(JUCE_ASIO=1)
    include_directories("${DAW_ASIO_INCLUDE}" "${DAW_ASIO_SDK_DIR}/common" "${DAW_ASIO_SDK_DIR}/host")
endif()

add_subdirectory(third_party/JUCE)
add_subdirectory(third_party/tracktion_engine/modules)

add_library(daw_core INTERFACE)
target_include_directories(daw_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(daw_core INTERFACE cxx_std_20)

# NeuralAmpModelerCore (MIT) e o Eigen dele (MPL2). Biblioteca de objetos e ligada direto nos executáveis:
# as arquiteturas se registram em objetos estáticos, que uma biblioteca estática descartaria.
set(NAM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore)
file(GLOB NAM_SOURCES CONFIGURE_DEPENDS ${NAM_DIR}/NAM/*.cpp ${NAM_DIR}/NAM/*/*.cpp ${NAM_DIR}/NAM/*/*/*.cpp)
add_library(nam_core OBJECT ${NAM_SOURCES})
target_include_directories(nam_core SYSTEM PUBLIC
    ${NAM_DIR} ${NAM_DIR}/NAM ${NAM_DIR}/Dependencies/eigen ${NAM_DIR}/Dependencies/nlohmann)
target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST EIGEN_MPL2_ONLY NOMINMAX)

add_library(daw_engine STATIC
    engine/AmpModel.cpp
    engine/NamAmpPlugin.cpp
    engine/Backend.cpp
    engine/EngineContext.cpp
    engine/EventLoop.cpp
    engine/ExportJob.cpp
    engine/Mp3Writer.cpp
    engine/MixerParameters.cpp
    engine/MonitorPlugin.cpp
    engine/NoteIds.cpp
    engine/PluginScan.cpp
    engine/PluginWindow.cpp
    engine/ProjectFiles.cpp
    engine/RecordingInputs.cpp
    engine/TracktionAudioSetup.cpp
    engine/TracktionAutomation.cpp
    engine/TracktionClipboard.cpp
    engine/TracktionClips.cpp
    engine/TracktionWaveforms.cpp
    engine/BandEqPlugin.cpp
    engine/CabinetPlugin.cpp
    engine/DrivePlugin.cpp
    engine/TracktionDevices.cpp
    engine/TracktionEffects.cpp
    engine/TracktionExporter.cpp
    engine/TracktionGroups.cpp
    engine/TracktionHistory.cpp
    engine/TracktionLevels.cpp
    engine/TracktionMixer.cpp
    engine/TracktionMonitor.cpp
    engine/TracktionNotes.cpp
    engine/TracktionPlugins.cpp
    engine/TracktionPreview.cpp
    engine/FolderIcon.cpp
    engine/TracktionProject.cpp
    engine/TracktionSession.cpp
    engine/TracktionStepClips.cpp
    engine/TracktionSamplers.cpp
    engine/InstrumentPlugin.cpp
    engine/TracktionInstruments.cpp
    engine/StemRunner.cpp
    engine/TracktionStems.cpp
    engine/TracktionTracks.cpp
    engine/TracktionTimbres.cpp
    engine/TracktionTransport.cpp
    engine/Takes.cpp
    engine/TracktionTakes.cpp
    engine/Updater.cpp)
target_link_libraries(daw_engine PUBLIC daw_core PRIVATE tracktion::tracktion_engine nam_core)

# Atualização do app: o manifesto assinado da última release. Único lugar com o endereço.
set(DAW_UPDATE_URL "https://github.com/Jcamihao/PlayRec-Daw/releases/latest/download/playrec-update.txt")

# Teste da atualização contra um servidor local falso (tests/update/teste_updater.py).
add_executable(daw_update_probe tests/update/updater_probe.cpp engine/Updater.cpp)
target_link_libraries(daw_update_probe PRIVATE daw_core)

# Teste do modelo .nam, sem dispositivo de áudio: daw_amp_test <pasta example_models do NAM>
add_executable(daw_amp_test tests/nam/amp_model_test.cpp engine/AmpModel.cpp)
target_link_libraries(daw_amp_test PRIVATE daw_core nam_core)

add_executable(daw_console
    app/main.cpp
    app/CommandRegistry.cpp
    app/ConsoleInput.cpp
    app/commands/audio.cpp
    app/commands/automation.cpp
    app/commands/clipboard.cpp
    app/commands/clips.cpp
    app/commands/colours.cpp
    app/commands/devices.cpp
    app/commands/effects.cpp
    app/commands/groups.cpp
    app/commands/levels.cpp
    app/commands/export.cpp
    app/commands/instruments.cpp
    app/commands/history.cpp
    app/commands/mixer.cpp
    app/commands/notes.cpp
    app/commands/plugins.cpp
    app/commands/project.cpp
    app/commands/session.cpp
    app/commands/steps.cpp
    app/commands/samplers.cpp
    app/commands/stems.cpp
    app/commands/takes.cpp
    app/commands/timbres.cpp
    app/commands/tracks.cpp
    app/commands/transport.cpp
    app/commands/mapping.cpp)
target_link_libraries(daw_console PRIVATE daw_engine nam_core)

# Interface gráfica PlayRec DAW (ui/): camada de apresentação, só usa core/ e o Backend.
juce_add_gui_app(PlayRecDAW
    PRODUCT_NAME "PlayRec DAW"
    COMPANY_NAME "PlayRec"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/playrec-256.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/playrec-32.png")
juce_add_binary_data(PlayRecDAWAssets SOURCES
    assets/temas/tema-mercurio.json
    assets/temas/tema-espaco.json
    assets/temas/tema-realeza.json
    assets/temas/tema-marinho.json
    assets/temas/tema-royal.json
    assets/fonts/IBMPlexSans-Regular.ttf
    assets/fonts/IBMPlexSans-Medium.ttf
    assets/fonts/IBMPlexSans-SemiBold.ttf
    assets/fonts/IBMPlexSans-Bold.ttf
    assets/fonts/Doto-Black.ttf
    assets/fonts/Archivo-ExtraBold-W120.ttf)
target_sources(PlayRecDAW PRIVATE
    ui/app/MainWindow.cpp
    ui/app/PlayRecApplication.cpp
    ui/app/Snapshot.cpp
    ui/chain/AddMenu.cpp
    ui/clip/ClipEditor.cpp
    ui/chain/ChainOrder.cpp
    ui/chain/ChainView.cpp
    ui/drum/DrumView.cpp
    ui/instrument/InstrumentCard.cpp
    ui/instrument/InstrumentController.cpp
    ui/instrument/InstrumentMenu.cpp
    ui/instrument/InstrumentView.cpp
    ui/instrument/InstrumentViews.cpp
    ui/options/OptionsController.cpp
    ui/options/OptionsView.cpp
    ui/options/PreferencesStore.cpp
    ui/sampler/SamplerView.cpp
    ui/fx/FxEq.cpp
    ui/fx/FxGlue.cpp
    ui/fx/amp/AmpWindow.cpp
    ui/fx/FxGraphs.cpp
    ui/fx/FxKnob.cpp
    ui/fx/FxView.cpp
    ui/dialogs/Dialogs.cpp
    ui/dialogs/ExportWindow.cpp
    ui/footer/FooterBar.cpp
    ui/mixer/BottomPanel.cpp
    ui/mixer/EffectsPopup.cpp
    ui/mixer/MixerMaster.cpp
    ui/mixer/MixerPaint.cpp
    ui/mixer/MixerRows.cpp
    ui/mixer/MixerStrips.cpp
    ui/mixer/MixerTela.cpp
    ui/mixer/MixerView.cpp
    ui/session/SessionGrid.cpp
    ui/session/SessionModel.cpp
    ui/session/SessionView.cpp
    ui/shell/CentralView.cpp
    ui/stems/StemsBar.cpp
    ui/stems/StemsDialog.cpp
    ui/shell/MainView.cpp
    ui/shell/MainViewOptions.cpp
    ui/shell/navigator/NavContent.cpp
    ui/shell/navigator/NavData.cpp
    ui/shell/navigator/NavFooter.cpp
    ui/shell/navigator/NavRail.cpp
    ui/shell/navigator/Navigator.cpp
    ui/shell/timbres/TimbresPanel.cpp
    ui/dialogs/timbres/TimbreDialogs.cpp
    ui/shell/ThemePicker.cpp
    ui/shell/TitleRow.cpp
    ui/shell/menubar/AppMenu.cpp
    ui/shell/menubar/MainViewMenus.cpp
    ui/shortcuts/ShortcutsView.cpp
    ui/theme/Fonts.cpp
    ui/theme/Resources.cpp
    ui/theme/Theme.cpp
    ui/theme/ThemeStore.cpp
    ui/timeline/TimelineShapes.cpp
    ui/timeline/TimelineBody.cpp
    ui/timeline/TimelineEdit.cpp
    ui/timeline/TimelinePopups.cpp
    ui/timeline/TimelineView.cpp
    ui/transport/CpuMeter.cpp
    ui/transport/TransportBar.cpp
    ui/widgets/ContextMenu.cpp
    ui/widgets/Notice.cpp
    ui/transport/TransportModel.cpp
    ui/widgets/Banner.cpp
    ui/widgets/Icons.cpp
    ui/widgets/KeyButton.cpp
    ui/widgets/LcdField.cpp
    ui/widgets/MenuList.cpp
    ui/widgets/Scrim.cpp
    ui/widgets/Text.cpp
    ui/widgets/Toast.cpp
    ui/update/Updates.cpp
    ui/update/UpdateWindow.cpp
    ui/splash/Splash.cpp
    ui/widgets/Disc.cpp)
target_include_directories(PlayRecDAW PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# A versão do app sai só do project() acima.
target_compile_definitions(PlayRecDAW PRIVATE DAW_VERSION="${PROJECT_VERSION}" DAW_UPDATE_URL="${DAW_UPDATE_URL}")
target_link_libraries(PlayRecDAW PRIVATE daw_engine nam_core PlayRecDAWAssets juce::juce_gui_basics)
set_target_properties(PlayRecDAW PROPERTIES OUTPUT_NAME "PlayRecDAW")
target_compile_options(PlayRecDAW PRIVATE "/utf-8")
