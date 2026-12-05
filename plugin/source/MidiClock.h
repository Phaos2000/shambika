// Shambika: tracks arrival of external MIDI clock events for automatic
// clock-source selection. No tempo prediction or synthetic clock ticks.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdint>

namespace ambika_plugin
{
    class MidiClockFollower
    {
    public:
        void reset (double newSampleRate)
        {
            sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
            lastEvent = -1;
            pendingPosition = 0;
            hasPosition = false;
        }

        bool handle (const juce::MidiMessage& m, int64_t time)
        {
            if (! (m.isMidiClock() || m.isMidiStart() || m.isMidiContinue()
                   || m.isMidiStop() || m.isSongPositionPointer()))
                return false;
            lastEvent = time;
            if (m.isSongPositionPointer())
            {
                pendingPosition = (uint32_t) m.getSongPositionPointerMidiBeat() * 6u;
                hasPosition = true;
            }
            else if (m.isMidiStart())
                hasPosition = false;
            return true;
        }

        bool present (int64_t now) const
        {
            return lastEvent >= 0 && (double) (now - lastEvent) < 0.5 * sampleRate;
        }

        // Explicit SPP is a DAW compatibility extension; stock Ambika's
        // Continue resets just like Start when there is no supplied position.
        uint32_t takePosition()
        {
            const auto result = hasPosition ? pendingPosition : 0u;
            hasPosition = false;
            return result;
        }

    private:
        double sampleRate = 44100.0;
        int64_t lastEvent = -1;
        uint32_t pendingPosition = 0;
        bool hasPosition = false;
    };
}
