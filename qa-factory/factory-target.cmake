# Added only to the disposable runner's copy of the frozen build config.
if(AMBIKA_BUILD_PLUGIN)
    message(FATAL_ERROR "AUD-005 must not configure the release plug-in")
endif()
add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
juce_add_console_app(ambika_factory_audit PRODUCT_NAME "ambika_factory_audit")
target_sources(ambika_factory_audit PRIVATE
    "../qa-factory/factory_audit.cpp"
    source/AmbikaImport.cpp source/PluginParameters.cpp source/Extras.cpp)
target_include_directories(ambika_factory_audit PRIVATE source)
target_compile_definitions(ambika_factory_audit PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX)
target_link_libraries(ambika_factory_audit PRIVATE ambika_engine
    juce::juce_audio_processors juce::juce_gui_basics juce::juce_cryptography
    juce::juce_recommended_config_flags)
