// Modified 2026 by Phaos: new file, part of Shambika.

// Level of one held note across the keyboard, for every filter card, filter
// mode, 4-Pole Mission pole mix and flavour, with a user's preset
// (TESTSHIT: resonance at maximum, cutoff 96, envelope 3 on the VCA).
//
//   ambika_note_level_test            the test (exit code 0 = pass)
//   ambika_note_level_test table [name [step]]
//                                     prints every note of the settings whose
//                                     name contains "name" (default step 12)

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "avrlib/random.h"
#include "engine.h"

using ambika::plugin::Engine;

namespace {

const double kRate = 48000.0;

ambika::Patch PresetPatch(const Engine& engine) {
  ambika::Patch p = engine.part(0).patch();
  p.osc[0] = { 1, 0, 0, 0 };          // saw
  p.osc[1] = { 2, 32, -12, 12 };      // square, pw 32, -12 st, +12 detune
  p.mix_balance = 32; p.mix_op = 0; p.mix_parameter = 31;
  p.mix_sub_osc_shape = 0; p.mix_sub_osc = 0; p.mix_noise = 0;
  p.mix_fuzz = 0; p.mix_crush = 0;
  p.filter[0] = { 96, 63, 0 };
  p.filter_env = 0; p.filter_lfo = 0;
  const uint8_t env[3][4] = { { 0, 40, 20, 60 }, { 0, 40, 0, 40 }, { 0, 40, 100, 40 } };
  const uint8_t lfo[3][2] = { { 0, 39 }, { 0, 47 }, { 0, 63 } };
  for (int i = 0; i < 3; ++i) {
    p.env_lfo[i].attack = env[i][0]; p.env_lfo[i].decay = env[i][1];
    p.env_lfo[i].sustain = env[i][2]; p.env_lfo[i].release = env[i][3];
    p.env_lfo[i].shape = lfo[i][0]; p.env_lfo[i].rate = lfo[i][1];
    p.env_lfo[i].retrigger_mode = 0;
  }
  p.voice_lfo_shape = 0; p.voice_lfo_rate = 72;
  const int8_t mod[14][3] = {
    { 0, 0, 0 }, { 0, 1, 0 }, { 3, 2, 0 }, { 3, 3, 0 }, { 4, 0, 0 }, { 4, 1, 0 },
    { 5, 6, 0 }, { 6, 12, 0 }, { 11, 12, 0 }, { 12, 6, 0 },
    { 2, 18, 63 }, { 14, 18, 16 }, { 16, 4, 32 }, { 6, 4, 16 } };
  for (int i = 0; i < 14; ++i) {
    p.modulation[i].source = static_cast<uint8_t>(mod[i][0]);
    p.modulation[i].destination = static_cast<uint8_t>(mod[i][1]);
    p.modulation[i].amount = mod[i][2];
  }
  const uint8_t modifier[4][3] = { { 3, 4, 0 }, { 4, 5, 0 }, { 5, 11, 0 }, { 11, 12, 0 } };
  for (int i = 0; i < 4; ++i) {
    p.modifier[i].operands[0] = modifier[i][0];
    p.modifier[i].operands[1] = modifier[i][1];
    p.modifier[i].op = modifier[i][2];
  }
  return p;
}

struct Setting {
  int card;          // 0 SVF, 1 4P, 2 SMR4
  bool two_pole;
  int mode;          // patch filter mode (SVF)
  int pole_mix;      // 4P
  int flavour;       // 4P
  int resonance;
  std::string name;
};

struct Measure { double rms; double peak; bool finite; };

Measure PlayNote(const Setting& s, int note, bool extras) {
  avrlib::Random::Seed(0x21);
  static Engine engine;   // large; keep it off the stack
  engine.Init(kRate);
  uint32_t additions = ambika::plugin::kDefaultExtras;
  if (!extras) additions &= ~(1u << ambika::plugin::kExtraFourPoleModes);
  engine.SetAdditions(additions);
  for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
    engine.SetVoiceCard(v, static_cast<uint8_t>(s.card), s.two_pole);
    engine.SetVoiceFourPoleExtras(v, static_cast<uint8_t>(s.pole_mix),
                                  static_cast<uint8_t>(s.flavour));
  }
  ambika::Patch patch = PresetPatch(engine);
  patch.filter[0].mode = static_cast<uint8_t>(s.mode);
  patch.filter[0].resonance = static_cast<uint8_t>(s.resonance);
  engine.part(0).SetPatch(patch);
  engine.NoteOn(0, static_cast<uint8_t>(note), 100);
  const int total = static_cast<int>(kRate * 0.4);
  const int from = static_cast<int>(kRate * 0.2);
  std::vector<float> left(256), right(256);
  double sum = 0.0, peak = 0.0;
  bool finite = true;
  int count = 0;
  for (int i = 0; i < total; i += 256) {
    engine.Render(left.data(), right.data(), 256);
    for (int k = 0; k < 256; ++k) {
      const double x = 0.5 * (left[k] + right[k]);
      if (!std::isfinite(x)) finite = false;
      if (i + k >= from) {
        sum += x * x;
        ++count;
        if (std::fabs(x) > peak) peak = std::fabs(x);
      }
    }
  }
  return { std::sqrt(sum / count), peak, finite };
}

double Db(double x) { return 20.0 * std::log10(x > 1e-9 ? x : 1e-9); }

}  // namespace

int main(int argc, char** argv) {
  const bool table = argc > 1 && std::strcmp(argv[1], "table") == 0;
  const char* only = argc > 2 ? argv[2] : nullptr;
  const int step = argc > 3 ? std::atoi(argv[3]) : 12;
  const char* kFlavours[] = { "liquid", "ms", "wobbly", "whacky" };
  std::vector<Setting> settings;
  for (int reso : { 0, 63 }) {
    for (int mode = 0; mode < 4; ++mode)
      settings.push_back({ 0, false, mode, 0, 0, reso, "SVF mode " + std::to_string(mode) });
    for (int pm = 0; pm < 15; ++pm)
      for (int fl = 0; fl < 4; ++fl)
        settings.push_back({ 1, false, 0, pm, fl, reso,
                             "4P mix " + std::to_string(pm) + " " + kFlavours[fl] });
    settings.push_back({ 2, false, 0, 0, 0, reso, "SMR4" });
    settings.push_back({ 2, true, 0, 0, 0, reso, "SMR4 2-pole" });
  }
  for (Setting& s : settings) s.name += " reso " + std::to_string(s.resonance);

  // The level spread is checked from note 24 to note 84 on the settings that
  // pass the fundamental. The high-pass, notch and phaser responses lose
  // level as the cutoff tracks up past the audio band (the cutoff sits near
  // the 10th harmonic), and every response drops on the top notes where the
  // firmware's cutoff byte clips at 255; both are the hardware's behaviour.
  // Every setting must stay finite and below kPeakLimit on every note.
  const double kSpreadLimit = 4.5;   // dB
  const double kPeakLimit = 0.5;     // DAC full scale = 1
  const int kSpreadTop = 84;
  auto spread_checked = [](const Setting& s) {
    if (s.card == 0) return s.mode < 2;   // LP, BP
    if (s.card == 2) return true;
    static const bool passes_bass[15] = {
      true, true, true, false, false, false, false, true, true,
      false, false, false, false, true, true };   // 11, 12: hp2, hp3 + lp1
    return passes_bass[s.pole_mix];
  };

  int failures = 0;
  for (const Setting& s : settings) {
    if (only && s.name.find(only) == std::string::npos) continue;
    double lo = 1e9, hi = -1e9, max_peak = 0.0;
    int lo_note = 0, hi_note = 0;
    bool finite = true;
    std::string row;
    for (int note = 24; note <= 96; note += step) {
      const Measure m = PlayNote(s, note, true);
      finite = finite && m.finite;
      const double db = Db(m.rms);
      if (note <= kSpreadTop) {
        if (db < lo) { lo = db; lo_note = note; }
        if (db > hi) { hi = db; hi_note = note; }
      }
      if (m.peak > max_peak) max_peak = m.peak;
      char cell[32];
      std::snprintf(cell, sizeof(cell), " %d:%.1f/%.2f", note, db, m.peak);
      row += cell;
    }
    const bool spread_bad = spread_checked(s) && hi - lo > kSpreadLimit;
    const bool bad = !finite || max_peak > kPeakLimit || spread_bad;
    std::printf("%-30s spread %5.1f dB (low %5.1f @%d, high %5.1f @%d) peak %.2f%s%s\n",
                s.name.c_str(), hi - lo, lo, lo_note, hi, hi_note, max_peak,
                finite ? "" : " NOT FINITE", bad ? "  FAIL" : "");
    if (table) std::printf("   %s\n", row.c_str());
    if (bad) ++failures;
  }
  std::printf("%d failing setting(s)\n", failures);
  return failures ? 1 : 0;
}
