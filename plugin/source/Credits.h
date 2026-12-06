// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

// The ABOUT panel's credits, in one place. To credit someone, add a line to
// kCredits: { "name or handle", "what they did" }. Text is UTF-8; of the
// accented letters only É and é are drawn (written "\xc3\x89" and
// "\xc3\xa9" here, so every compiler reads them the same), so keep to plain
// ASCII otherwise. Public handles only: no e-mail addresses or other
// personal details. The panel shows the lines in this order and wraps long
// ones.

namespace ambika_plugin::credits
{
    struct Credit
    {
        const char* name;
        const char* role;
        bool special = false;  // drawn highlighted, with "special thanks"
    };

    inline constexpr Credit kCredits[] {
        { "\xc3\x89milie Gillet / Mutable Instruments", "original Ambika design, firmware and manual" },
        { "Milkman8008 (Tootable Instruments)", "eureka!, the plug-in Shambika grew from" },
        { "Phaos", "Shambika: the hardware-parity engine, filter models, CPU work, both themes, presets and Help" },
        { "MZD", "hardware filter recordings that the filter models are matched against", true },
        { "Piszpunta", "testing and bug reports (window scaling, Panel preset display, init filter), the knob value readouts and A/B filter comparisons" },
        { "Pink Cheese", "Ambika, SMR4 and 4PM hardware advice, and the per-voice filter and output ideas" },
    };

    inline constexpr const char* kTitle = "SHAMBIKA";
    inline constexpr const char* kTagline = "A six-part hybrid polysynth by Phaos, based on the Mutable Instruments Ambika.";

    // The licence lines under the credits.
    inline constexpr const char* kLicences[] {
        "Shambika is free software under the GNU General Public License v3.",
        "Ambika firmware (c) \xc3\x89milie Gillet, GPL v3. Made with JUCE.",
        "The help text is adapted from the Ambika manual by \xc3\x89milie Gillet,",
        "licensed CC BY-SA 3.0. The adapted text is shared under the same licence.",
    };
}
