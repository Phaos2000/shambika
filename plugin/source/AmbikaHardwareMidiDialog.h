#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace ambika_plugin
{
    struct HardwareMidiConfiguration
    {
        juce::String inputId, outputId;
        int part = 0;
        int monitorChannel = 17;

        bool operator== (const HardwareMidiConfiguration&) const = default;
    };

    std::unique_ptr<juce::DialogWindow> createAmbikaHardwareMidiDialog (
        int part, HardwareMidiConfiguration = {}, std::function<void (HardwareMidiConfiguration)> = {});
}
