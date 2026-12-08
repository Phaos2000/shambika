#pragma once
// QA-only physical Studio 1810c ASIO callback transport.
// NEVER compile into the frozen Shambika release VST3 or standalone.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <filesystem>

int RunStudioAsioTrial (juce::AudioIODeviceType& asio,
                        juce::AudioPluginInstance& plugin,
                        const std::filesystem::path& evidenceDirectory,
                        bool freshProcessRestore);
