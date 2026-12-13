cmake_minimum_required(VERSION 3.22)
project(ShambikaPhysicalAsioAB VERSION 0.2.6 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_subdirectory("${JUCE_SOURCE}" juce)
juce_add_console_app(shambika_physical_asio_ab PRODUCT_NAME "ShambikaPhysicalAsioAB")
target_sources(shambika_physical_asio_ab PRIVATE physical-asio-host.cpp)
target_compile_definitions(shambika_physical_asio_ab PRIVATE
  JUCE_PLUGINHOST_VST3=1 JUCE_ASIO=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
  JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(shambika_physical_asio_ab PRIVATE
  juce::juce_audio_processors juce::juce_audio_devices juce::juce_gui_basics
  juce::juce_cryptography juce::juce_recommended_config_flags)
