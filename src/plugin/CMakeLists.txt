include(FetchContent)
# Patched: the VST3 wrapper reports each MIDI CC parameter back to the host, so a repeated CC value arrives
# (ext/patches/0001-juce-vst3-cc-repeat.patch, issue #6). The patch hash in the command re-patches on a change.
set(_juce_patch "${CMAKE_SOURCE_DIR}/ext/patches/0001-juce-vst3-cc-repeat.patch")
file(SHA256 "${_juce_patch}" _juce_patch_hash)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.9
  GIT_SHALLOW TRUE
  PATCH_COMMAND ${CMAKE_COMMAND} -DPATCH=${_juce_patch} -DPATCH_HASH=${_juce_patch_hash} -DRESET=modules -P ${CMAKE_SOURCE_DIR}/cmake/apply_patch.cmake)
FetchContent_MakeAvailable(JUCE)

# Copy each built plugin into the user's plugin folders (macOS ~/Library/Audio/Plug-Ins, Linux ~/.vst3). Off by
# default on Windows, where the system VST3 folder needs administrator rights.
if(WIN32)
  option(MNM_COPY_PLUGINS "Copy the plugins to the system plugin folders after building" OFF)
else()
  option(MNM_COPY_PLUGINS "Copy the plugins to the user's plugin folders after building" ON)
endif()

set(MNM_HARDENED_OPTS com.apple.security.cs.allow-jit com.apple.security.cs.allow-unsigned-executable-memory com.apple.security.cs.disable-library-validation)

# Instrument: every machine (synths + FX) in one plugin, FX machines fed from the side-chain input. The UI is drawn
# in the hardware's LCD style; the glyphs and fonts are read from the user's OS file at run time (one/RomArt.*).
juce_add_plugin(MnmOne
  PRODUCT_NAME "Monomodule One"
  COMPANY_NAME "Shnolk"
  BUNDLE_ID "world.shnolk.mnm.one"
  PLUGIN_MANUFACTURER_CODE Shnk
  PLUGIN_CODE Mnm6
  FORMATS AU VST3 Standalone
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD ${MNM_COPY_PLUGINS}
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  HARDENED_RUNTIME_ENABLED TRUE
  HARDENED_RUNTIME_OPTIONS ${MNM_HARDENED_OPTS}
  MICROPHONE_PERMISSION_ENABLED FALSE)

# Monomodule Six: the same processor and editor running six tracks (multitimbral: MIDI channels 1-6 address
# tracks 1-6, one stereo output bus per track, FX machines fed from the previous track or the side-chain).
juce_add_plugin(MnmSix
  PRODUCT_NAME "Monomodule Six"
  COMPANY_NAME "Shnolk"
  BUNDLE_ID "world.shnolk.mnm.six"
  PLUGIN_MANUFACTURER_CODE Shnk
  PLUGIN_CODE Mnm7
  FORMATS AU VST3 Standalone
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD ${MNM_COPY_PLUGINS}
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  HARDENED_RUNTIME_ENABLED TRUE
  HARDENED_RUNTIME_OPTIONS ${MNM_HARDENED_OPTS}
  MICROPHONE_PERMISSION_ENABLED FALSE)

# Monomodule FX: the same processor and editor as an audio effect. One track that offers the FX machines only
# (THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER, FLANGER) and processes the plugin's main input.
juce_add_plugin(MnmFx
  PRODUCT_NAME "Monomodule FX"
  COMPANY_NAME "Shnolk"
  BUNDLE_ID "world.shnolk.mnm.modulefx"
  PLUGIN_MANUFACTURER_CODE Shnk
  PLUGIN_CODE Mnm8
  FORMATS AU VST3
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD ${MNM_COPY_PLUGINS}
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx
  HARDENED_RUNTIME_ENABLED TRUE
  HARDENED_RUNTIME_OPTIONS ${MNM_HARDENED_OPTS}
  MICROPHONE_PERMISSION_ENABLED FALSE)

set(MNM_ONE_SOURCES one/OneProcessor.cpp one/OneEditor.cpp one/LcdWidgets.cpp one/MachinePicker.cpp one/LibraryUi.cpp one/Lcd.cpp one/SkinDialog.cpp one/SpecData.cpp one/RomArt.cpp)
target_sources(MnmOne PRIVATE one/OneFactory.cpp ${MNM_ONE_SOURCES} Overlays.cpp)
target_sources(MnmSix PRIVATE one/SixFactory.cpp ${MNM_ONE_SOURCES} Overlays.cpp)
target_sources(MnmFx PRIVATE one/FxFactory.cpp ${MNM_ONE_SOURCES} Overlays.cpp)
foreach(t MnmOne MnmSix MnmFx)
  target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${t} PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
  target_link_libraries(${t} PRIVATE mnmcore mnmlibrary juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endforeach()

# ModuleDrum: the Machinedrum's synthesis voices from the user's MD OS file (src/md). 16 tracks on the MD's
# trig notes, knobs converted by the OS's own control handlers. Hosts know a plugin by its two codes,
# and on macOS by the bundle id too: those stay as they were, or saved projects lose it. The maker's name only decides
# where it is listed, and the folder of a host's own preset menu (.vstpreset, .aupreset).
juce_add_plugin(MnmMd
  PRODUCT_NAME "ModuleDrum"
  COMPANY_NAME "KX"
  BUNDLE_ID "world.shnolk.mnm.md"
  PLUGIN_MANUFACTURER_CODE Shnk
  PLUGIN_CODE MnmD
  FORMATS AU VST3 Standalone
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD ${MNM_COPY_PLUGINS}
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  HARDENED_RUNTIME_ENABLED TRUE
  HARDENED_RUNTIME_OPTIONS ${MNM_HARDENED_OPTS}
  MICROPHONE_PERMISSION_ENABLED FALSE)
set(MNM_MD_PROC_SOURCES md/MdProcessor.cpp md/MdProcessorSeq.cpp md/MdProcessorMidi.cpp md/MdProcessorSamples.cpp md/MdProcessorState.cpp)
set(MNM_MD_UI_SOURCES md/MdEditor.cpp md/MdEditorWidgets.cpp md/MdEditorEdits.cpp md/MdEditorLibrary.cpp md/MdEditorWiring.cpp md/MdLibrary.cpp md/MdKitStrip.cpp md/MdSeqBar.cpp md/MdMidiPanel.cpp md/MdMixer.cpp md/MdSeqView.cpp md/MdSamplePanel.cpp md/MdPoolPanel.cpp md/MdSongEditor.cpp md/MdLibraryDrop.cpp md/MdSaveDialog.cpp md/MdLibraryPanel.cpp one/SkinDialog.cpp Overlays.cpp one/LcdWidgets.cpp one/Lcd.cpp one/RomArt.cpp one/SpecData.cpp)
target_sources(MnmMd PRIVATE ${MNM_MD_PROC_SOURCES} ${MNM_MD_UI_SOURCES})
target_include_directories(MnmMd PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(MnmMd PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(MnmMd PRIVATE mdcore mnmlibrary juce::juce_audio_utils juce::juce_audio_devices
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Headless check of ModuleDrum (a development tool, not installed)
juce_add_console_app(MnmMdTest PRODUCT_NAME "md-plugintest")
target_sources(MnmMdTest PRIVATE md/MdPluginTest.cpp md/test/MdTestSeq.cpp md/test/MdTestEdit.cpp md/test/MdTestMidi.cpp md/test/MdTestEngine.cpp md/test/MdTestExtras.cpp md/test/MdTestExtras2.cpp md/test/MdTestPool.cpp md/test/MdTestSeqX.cpp md/test/MdTonalScan.cpp md/test/MdTestEditX.cpp md/test/MdTestLfoX.cpp md/test/MdTestGnd.cpp md/test/MdTestSeqView.cpp md/test/MdTestSoak.cpp md/test/MdTestTools.cpp md/test/MdDemo.cpp md/test/MdDemoReel.cpp md/test/MdDemoSeq.cpp md/test/MdDemoDub.cpp md/test/MdManual.cpp ${MNM_MD_PROC_SOURCES} ${MNM_MD_UI_SOURCES})
target_include_directories(MnmMdTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/md)
target_compile_definitions(MnmMdTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
  JucePlugin_Name="ModuleDrum" JUCE_STANDALONE_APPLICATION=1 JucePlugin_VersionString="${PROJECT_VERSION}")
target_link_libraries(MnmMdTest PRIVATE mdcore mnmlibrary juce::juce_audio_utils juce::juce_recommended_config_flags)

# Offscreen editor renderer for UI review (a development tool, not installed)
juce_add_console_app(MnmUiSnapshot PRODUCT_NAME "mnm-uisnapshot")
target_sources(MnmUiSnapshot PRIVATE UiSnapshot.cpp Overlays.cpp ${MNM_ONE_SOURCES})
target_include_directories(MnmUiSnapshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(MnmUiSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_MODAL_LOOPS_PERMITTED=0 JucePlugin_VersionString="${PROJECT_VERSION}"
  JucePlugin_Name="Monomodule" JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(MnmUiSnapshot PRIVATE mnmcore mnmlibrary juce::juce_audio_utils juce::juce_recommended_config_flags)

# Audio capture harness: fixed scenarios rendered through the processor to WAV files, for before/after comparisons of
# the audio path (a development tool, not installed; see Capture.cpp)
juce_add_console_app(MnmCapture PRODUCT_NAME "mnm-capture")
target_sources(MnmCapture PRIVATE Capture.cpp Overlays.cpp ${MNM_ONE_SOURCES})
target_include_directories(MnmCapture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(MnmCapture PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_MODAL_LOOPS_PERMITTED=0 JucePlugin_VersionString="${PROJECT_VERSION}"
  JucePlugin_Name="Monomodule" JUCE_STANDALONE_APPLICATION=1 MNM_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(MnmCapture PRIVATE mnmcore mnmlibrary juce::juce_audio_utils juce::juce_cryptography juce::juce_recommended_config_flags)
if(MNM_BUILD_TESTS)
  # Monomodule FX must pass THRU flat: its filters must not track the effect's fixed trig note (issue #5). Needs the
  # OS file (MNM_OS or -DMNM_OS_SYX=...), else reported as skipped, like the unit tests.
  add_test(NAME fx-thru-flat COMMAND MnmCapture --check-fx-flat)
  set_tests_properties(fx-thru-flat PROPERTIES SKIP_RETURN_CODE 77)
  # Monomodule FX is trigged once: the knobs that act only on a trig must not close it (issue #2); One keeps the
  # hardware's behaviour
  add_test(NAME fx-continuous COMMAND MnmCapture --check-fx-continuous)
  set_tests_properties(fx-continuous PROPERTIES SKIP_RETURN_CODE 77)
  # a note-off the audio thread receives while the engine is locked waits for the next block (upstream issue #8)
  add_test(NAME midi-lock COMMAND MnmCapture --check-midi-lock)
  set_tests_properties(midi-lock PROPERTIES SKIP_RETURN_CODE 77)
  # a silent track rests (no DSP) and wakes at once on a note, a knob or input
  add_test(NAME resting COMMAND MnmCapture --check-resting)
  set_tests_properties(resting PROPERTIES SKIP_RETURN_CODE 77)
  # Library previews through the sample-rate converter (no OS file needed), and the reported latency against what
  # bypass and (with the OS file) THRU really do
  add_test(NAME preview-resampling COMMAND MnmCapture --check-preview)
  add_test(NAME reported-latency COMMAND MnmCapture --check-latency)
  # Issue #6: the built Monomodule One .vst3 loaded as a host would, a repeated MIDI CC must get through (the JUCE
  # patch). Windows only: the loader is LoadLibrary.
  if(WIN32)
    set(_vst3_sdk "${juce_SOURCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK")
    add_executable(test-vst3-cc-repeat ${CMAKE_SOURCE_DIR}/tests/test_vst3_cc_repeat.cpp
      ${_vst3_sdk}/pluginterfaces/base/funknown.cpp)
    target_include_directories(test-vst3-cc-repeat PRIVATE ${_vst3_sdk})
    target_compile_features(test-vst3-cc-repeat PRIVATE cxx_std_17)
    add_dependencies(test-vst3-cc-repeat MnmOne_VST3)
    add_test(NAME vst3-cc-repeat COMMAND test-vst3-cc-repeat $<TARGET_FILE:MnmOne_VST3>)
  endif()
endif()
