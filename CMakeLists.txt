cmake_minimum_required(VERSION 3.22)

project(MonolithAnalyzer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_subdirectory(third_party/JUCE)

# Shared OBELISK DSP embedded Google Fonts (SIL OFL) & InSound audio vector mark
juce_add_binary_data(ObeliskFonts
    NAMESPACE ObeliskFonts
    SOURCES
        libs/obelisk_ui/assets/fonts/Urbanist-Bold.ttf
        libs/obelisk_ui/assets/fonts/Urbanist-SemiBold.ttf
        libs/obelisk_ui/assets/fonts/Montserrat-SemiBold.ttf
        libs/obelisk_ui/assets/fonts/Poppins-Medium.ttf
        libs/obelisk_ui/assets/fonts/Poppins-SemiBold.ttf
        libs/obelisk_ui/assets/insound_logo.svg
)

# Platform-aware plugin formats (VST3 on Windows; no Standalone)
if(APPLE)
    set(MONOLITH_FORMATS AU VST3)
elseif(UNIX)
    set(MONOLITH_FORMATS VST3 LV2)
else()
    set(MONOLITH_FORMATS VST3)
endif()

# Headless DSP + State + AudioProcessor static core library (shared by plugin & integration tests)
add_library(MonolithAnalyzerCore STATIC
    src/dsp/LoudnessMeter.cpp
    src/dsp/LevelDynamicsMeter.cpp
    src/dsp/BandAuditionFilter.cpp
    src/dsp/SpectrumAnalyzer.cpp
    src/dsp/AnalyzerEngine.cpp
    src/state/Localization.cpp
    src/state/PluginState.cpp
    src/state/PresetManager.cpp
    src/PluginProcessor.cpp
)

target_include_directories(MonolithAnalyzerCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs"
)

target_compile_definitions(MonolithAnalyzerCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    NOMINMAX
)

target_compile_options(MonolithAnalyzerCore PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)

target_link_libraries(MonolithAnalyzerCore PUBLIC
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

# Main Audio Plugin target (VST3 / AU / LV2)
juce_add_plugin(MonolithAnalyzer
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "InSound audio"
    COMPANY_WEBSITE "https://insoundaudio.com"
    BUNDLE_ID "com.insoundaudio.monolithanalyzer"
    PLUGIN_MANUFACTURER_CODE Obel
    PLUGIN_CODE Mana
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${MONOLITH_FORMATS}
    PRODUCT_NAME "MONOLITH ANALYZER"
    LV2URI "https://obeliskdsp.org/plugins/monolith-analyzer"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
)

target_sources(MonolithAnalyzer PRIVATE
    libs/obelisk_ui/ObeliskLookAndFeel.cpp
    libs/obelisk_ui/AnalogVuMeter.cpp
    src/ui/SpectrumView.cpp
    src/ui/StereoView.cpp
    src/ui/PeakLufsDock.cpp
    src/ui/LoudnessView.cpp
    src/ui/HelpDialogOverlay.cpp
    src/ui/SettingsOverlay.cpp
    src/PluginEditor.cpp
    src/ui/PluginEditorFactory.cpp
)

target_link_libraries(MonolithAnalyzer
    PRIVATE
        MonolithAnalyzerCore
        ObeliskFonts
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Automated end-to-end integration tests
enable_testing()

juce_add_console_app(MonolithAnalyzerTests
    PRODUCT_NAME "MonolithAnalyzerTests"
)

target_sources(MonolithAnalyzerTests PRIVATE
    tests/MonolithAnalyzerTests.cpp
)

target_link_libraries(MonolithAnalyzerTests
    PRIVATE
        MonolithAnalyzerCore
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_test(NAME MonolithAnalyzerIntegrationTests COMMAND MonolithAnalyzerTests)

juce_add_console_app(MonolithAnalyzerUiSmokeTest
    PRODUCT_NAME "MonolithAnalyzerUiSmokeTest"
)

target_sources(MonolithAnalyzerUiSmokeTest PRIVATE
    libs/obelisk_ui/ObeliskLookAndFeel.cpp
    libs/obelisk_ui/AnalogVuMeter.cpp
    src/ui/SpectrumView.cpp
    src/ui/StereoView.cpp
    src/ui/PeakLufsDock.cpp
    src/ui/LoudnessView.cpp
    src/ui/HelpDialogOverlay.cpp
    src/ui/SettingsOverlay.cpp
    src/PluginEditor.cpp
    src/ui/PluginEditorFactory.cpp
    tests/MonolithAnalyzerEditorSmokeTest.cpp
)

target_link_libraries(MonolithAnalyzerUiSmokeTest
    PRIVATE
        MonolithAnalyzerCore
        ObeliskFonts
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_test(NAME MonolithAnalyzerUiSmokeTest COMMAND MonolithAnalyzerUiSmokeTest)
