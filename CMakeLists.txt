cmake_minimum_required(VERSION 3.22)
project(PLLTone VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(JUCE_DIR "" CACHE PATH "Carpeta local de JUCE (opcional)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(PLLTone
  COMPANY_NAME "PLL" PLUGIN_MANUFACTURER_CODE Pllt PLUGIN_CODE Pltn
  FORMATS VST3 Standalone
  PRODUCT_NAME "PLL-Tone"
  VST3_CATEGORIES Fx "Pitch Shift"
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  NEEDS_MIDI_INPUT FALSE)

juce_add_binary_data(PLLToneData SOURCES Resources/logo.png)

set(DSP Source/PitchDetector.cpp Source/NoteDetection.cpp Source/PitchCorrection.cpp
        Source/FormantProcessor.cpp Source/AudioAnalysis.cpp)
target_sources(PLLTone PRIVATE ${DSP}
  Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/AudioEngine.cpp Source/AudioFileManager.cpp
  Source/NoteEditor.cpp Source/CustomLookAndFeel.cpp Source/ParameterManager.cpp)
# vectoriza las sumas de YIN
set_source_files_properties(Source/PitchDetector.cpp PROPERTIES COMPILE_OPTIONS
  "$<IF:$<CXX_COMPILER_ID:MSVC>,/fp:fast,-ffast-math>")

target_compile_definitions(PLLTone PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 $<$<BOOL:${PLL_TESTS}>:JUCE_MODAL_LOOPS_PERMITTED=1>)
target_link_libraries(PLLTone PRIVATE PLLToneData juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(PLL_TESTS "Compilar pruebas" ON)
if(PLL_TESTS)
  add_executable(pll_tests Tests/dsp_tests.cpp ${DSP})
  target_include_directories(pll_tests PRIVATE Source)
  enable_testing()
  add_test(NAME dsp COMMAND pll_tests)
endif()

if(PLL_TESTS)
  add_executable(pll_host_test Tests/host_test.cpp)
  target_include_directories(pll_host_test PRIVATE Source)
  target_compile_definitions(pll_host_test PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(pll_host_test PRIVATE PLLTone juce::juce_audio_utils)
endif()
