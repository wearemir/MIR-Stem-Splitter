cmake_minimum_required(VERSION 3.22)
project(MIRStemSplitter VERSION 0.1.0)

include(FetchContent)
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MIRStemSplitter
  COMPANY_NAME "MIR"
  BUNDLE_ID "com.wearemir.stemsplitter"
  PLUGIN_MANUFACTURER_CODE MIR1
  PLUGIN_CODE MSEP
  FORMATS VST3
  PRODUCT_NAME "MIR Stem Splitter"
  DESCRIPTION "MIR AI Stem Splitter - four stem separation"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(MIRStemSplitter)

juce_add_binary_data(MIRBrandAssets SOURCES Resources/mir_logo.svg)

target_sources(MIRStemSplitter PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
)

target_compile_features(MIRStemSplitter PRIVATE cxx_std_17)
target_compile_definitions(MIRStemSplitter PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(MIRStemSplitter PRIVATE
  MIRBrandAssets
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_dsp
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags
)
