#pragma once

#include "AmbikaHardwareMidi.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace ambika_plugin
{
    struct HardwareMidiConfiguration
    {
        juce::String inputId, outputId;
        int part = 0;
        int monitorChannel = 17;
        stock_ambika::Firmware firmware = stock_ambika::Firmware::stock;

        bool operator== (const HardwareMidiConfiguration&) const = default;
    };

    struct HardwareMidiPanelAccess
    {
        std::function<std::optional<int> (int part, int offset, stock_ambika::Firmware)> read;
        std::function<bool (int part, int offset, int value, stock_ambika::Firmware)> apply;
        std::function<std::optional<stock_ambika::Patch> (int, stock_ambika::Object, const stock_ambika::Patch&, stock_ambika::Firmware)> readControls;
        std::function<bool (int, stock_ambika::Object, const stock_ambika::Patch&, stock_ambika::Firmware)> applyControls;
    };

    std::unique_ptr<juce::DialogWindow> createAmbikaHardwareMidiDialog (
        int part, HardwareMidiConfiguration = {}, std::function<void (HardwareMidiConfiguration)> = {},
        HardwareMidiPanelAccess = {});
}
