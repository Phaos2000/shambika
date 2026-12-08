cmake_minimum_required(VERSION 3.22)
project(ShambikaExactHostQA VERSION 0.2.5 LANGUAGES C CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Windows x64 only")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
add_subdirectory("../../plugin/third_party/JUCE" juce)
juce_add_console_app(shambika_exact_host PRODUCT_NAME "ShambikaExactHostQA")
target_sources(shambika_exact_host PRIVATE main.cpp StudioAsioTrial.cpp)
target_compile_definitions(shambika_exact_host PRIVATE
  JUCE_PLUGINHOST_VST3=1 JUCE_ASIO=1 JUCE_USE_CURL=0
  JUCE_WEB_BROWSER=0 NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(shambika_exact_host PRIVATE
  juce::juce_audio_processors juce::juce_audio_devices
  juce::juce_gui_basics juce::juce_cryptography psapi advapi32
  juce::juce_recommended_config_flags)
set_target_properties(shambika_exact_host PROPERTIES OUTPUT_NAME shambika_exact_host)
