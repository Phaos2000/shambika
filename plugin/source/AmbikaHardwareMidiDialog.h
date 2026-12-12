#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ambika_plugin
{
    std::unique_ptr<juce::DialogWindow> createAmbikaHardwareMidiDialog (int part);
}
