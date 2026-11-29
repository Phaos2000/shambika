// Shambika: follows incoming MIDI clock (24 ticks per quarter note, start,
// continue, stop and song position) where no host transport exists, as in
// the standalone app. Audio thread only.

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
            lastTick = -1;
            interval = 0.0;
            ticks = -1.0;
            isRunning = false;
        }

        // A message at `time`, in samples since the stream began. Returns
        // whether it was a clock message.
        bool handle (const juce::MidiMessage& m, int64_t time)
        {
            if (m.isMidiClock())
            {
                if (lastTick >= 0)
                {
                    const auto dt = (double) (time - lastTick);
                    // A gap of a second or more is a new clock, not a tempo.
                    if (dt > 0.0 && dt < sampleRate)
                        interval = interval > 0.0 ? interval * 0.9 + dt * 0.1 : dt;
                }
                lastTick = time;
                if (isRunning)
                    ticks += 1.0;
                return true;
            }
            if (m.isMidiStart())
            {
                isRunning = true;
                ticks = -1.0;  // the next tick is the first of the song
                return true;
            }
            if (m.isMidiContinue())
            {
                isRunning = true;
                return true;
            }
            if (m.isMidiStop())
            {
                isRunning = false;
                return true;
            }
            if (m.isSongPositionPointer())
            {
                // In sixteenth notes; the next tick plays at that position.
                ticks = m.getSongPositionPointerMidiBeat() * 6.0 - 1.0;
                return true;
            }
            return false;
        }

        // Ticks arrived within the last half second.
        bool present (int64_t now) const { return lastTick >= 0 && (double) (now - lastTick) < 0.5 * sampleRate; }
        bool running() const { return isRunning; }
        double bpm() const
        {
            return interval > 0.0 ? juce::jlimit (20.0, 300.0, 60.0 * sampleRate / (24.0 * interval)) : 120.0;
        }
        // Song position in quarter notes at `now`, between ticks by the tick
        // spacing; negative before the first tick after a start.
        double ppq (int64_t now) const
        {
            if (ticks < 0.0)
                return ticks / 24.0;
            const double fraction = interval > 0.0 ? juce::jlimit (0.0, 1.0, (double) (now - lastTick) / interval) : 0.0;
            return (ticks + fraction) / 24.0;
        }

    private:
        double sampleRate = 44100.0;
        int64_t lastTick = -1;
        double interval = 0.0;  // samples per tick, smoothed
        double ticks = -1.0;    // song position of the last tick
        bool isRunning = false;
    };
}
