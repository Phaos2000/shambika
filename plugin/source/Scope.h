// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <vector>

namespace ambika_plugin::scope
{
    // What a preview draws: one oscillator, the filter response, an LFO
    // shape, an envelope, the voice LFO, or both oscillators mixed.
    enum class Kind { Osc1, Osc2, Filter, Lfo, Envelope, VoiceLfo, Mix };

    // The curve for `kind` (index = envelope or LFO number, 1-3), `width`
    // points from 0 (bottom) to 1 (top); a point below 0 is not drawn.
    // `value` reads an engine parameter of the edited part. `caption`
    // receives the curve's name in capitals.
    std::vector<double> levels (Kind kind, int index, int width, const std::function<int (const juce::String&)>& value,
                                juce::String& caption);
}
