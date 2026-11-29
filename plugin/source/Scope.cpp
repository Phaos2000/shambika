// Modified 2026 by Phaos: new file, part of Shambika (based on eureka). The
// curves were drawn inside the pixel faceplate's drawScope before.

#include "Scope.h"

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

#include "preview.h"

namespace ambika_plugin::scope
{
    namespace
    {
        double shaped (double t)
        {
            return (1.0 - std::exp (-4.0 * t)) / (1.0 - std::exp (-4.0));
        }
    }

    std::vector<double> levels (Kind kind, int index, int w, const std::function<int (const juce::String&)>& value,
                                juce::String& caption)
    {
        std::vector<double> level ((size_t) juce::jmax (0, w), -1.0);
        if (w < 2)
            return level;
        constexpr int n = 280;
        uint8_t buffer[n];
        auto plotBuffer = [&]
        {
            for (int i = 0; i < w; ++i)
                level[(size_t) i] = buffer[i * n / w] / 255.0;
        };
        auto oscillator = [&] (int o, uint8_t* out)
        {
            const juce::String p = "osc" + juce::String (o);
            ambika::plugin::RenderOscillatorPreview ((uint8_t) value (p + "_shape"), (uint8_t) value (p + "_parameter"),
                                                     (int8_t) value (p + "_range"), out, n);
        };
        const juce::String e (index);
        switch (kind)
        {
            case Kind::Osc1:
            case Kind::Osc2:
            {
                const int o = kind == Kind::Osc1 ? 1 : 2;
                oscillator (o, buffer);
                plotBuffer();
                caption = "OSC " + juce::String (o);
                break;
            }
            case Kind::Filter:
            {
                const int cutoff = value ("filter_cutoff"), resonance = value ("filter_resonance"), mode = value ("filter_mode");
                constexpr double minHz = 20.0, maxHz = 20000.0;
                for (int i = 0; i < w; ++i)
                {
                    const double t = (double) i / (w - 1);
                    const double magnitude = ambika::plugin::FilterResponse ((uint8_t) cutoff, (uint8_t) resonance, (uint8_t) mode,
                                                                             minHz * std::pow (maxHz / minHz, t));
                    const double db = juce::Decibels::gainToDecibels (magnitude, -100.0);
                    level[(size_t) i] = juce::jlimit (0.0, 1.0, (db + 36.0) / 54.0);
                }
                caption = "FILTER 20HZ-20KHZ";
                break;
            }
            case Kind::Lfo:
                ambika::plugin::RenderLfoPreview ((uint8_t) value ("lfo" + e + "_shape"), buffer, n);
                plotBuffer();
                caption = "LFO " + e;
                break;
            case Kind::Envelope:
            {
                const double wa = std::sqrt (ambika::plugin::EnvelopeSegmentSeconds ((uint8_t) value ("env" + e + "_attack")));
                const double wd = std::sqrt (ambika::plugin::EnvelopeSegmentSeconds ((uint8_t) value ("env" + e + "_decay")));
                const double wr = std::sqrt (ambika::plugin::EnvelopeSegmentSeconds ((uint8_t) value ("env" + e + "_release")));
                const double sustain = value ("env" + e + "_sustain") / 127.0;
                const double hold = w * 0.18;
                const double scale = (w - hold) / juce::jmax (wa + wd + wr, 2.4);
                const double xa = wa * scale, xd = xa + wd * scale, xs = xd + hold, xr = xs + wr * scale;
                for (int i = 0; i < w; ++i)
                {
                    const double px = i;
                    double v = 0.0;
                    if (px < xa)
                        v = shaped (px / juce::jmax (1.0, xa));
                    else if (px < xd)
                        v = 1.0 + (sustain - 1.0) * shaped ((px - xa) / juce::jmax (1.0, xd - xa));
                    else if (px < xs)
                        v = sustain;
                    else if (px < xr)
                        v = sustain * (1.0 - shaped ((px - xs) / juce::jmax (1.0, xr - xs)));
                    level[(size_t) i] = v;
                }
                caption = "ENVELOPE " + e;
                break;
            }
            case Kind::VoiceLfo:
                ambika::plugin::RenderLfoPreview ((uint8_t) value ("voice_lfo_shape"), buffer, n);
                plotBuffer();
                caption = "VOICE LFO";
                break;
            case Kind::Mix:
            default:
            {
                uint8_t second[n];
                oscillator (1, buffer);
                oscillator (2, second);
                const int balance = value ("mix_balance");
                for (int i = 0; i < n; ++i)
                    buffer[i] = (uint8_t) ((buffer[i] * (63 - balance) + second[i] * balance) / 63);
                plotBuffer();
                caption = "OSC 1 + OSC 2";
                break;
            }
        }
        return level;
    }
}
