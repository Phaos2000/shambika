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
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "avrlib/random.h"
#include "engine.h"

using ambika::plugin::Engine;

namespace {

// Host rate; NOTE_LEVEL_RATE=44100 for the diagnostic modes.
double HostRate() {
  const char* e = std::getenv("NOTE_LEVEL_RATE");
  return e && std::atoi(e) > 8000 ? std::atof(e) : 48000.0;
}
const double kRate = HostRate();
// Filter oversampling (the plug-in's 2x / 4x setting); NOTE_LEVEL_OS=4.
int Oversampling() {
  const char* e = std::getenv("NOTE_LEVEL_OS");
  return e && std::atoi(e) >= 4 ? 4 : 2;
}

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

Measure PlayNote(const Setting& s, int note, bool extras, bool match = true) {
  avrlib::Random::Seed(0x21);
  static Engine engine;   // large; keep it off the stack
  engine.SetOversampling(Oversampling());
  engine.Init(kRate);
  uint32_t additions = ambika::plugin::kLegacyExtras;
  if (!extras) additions &= ~(1u << ambika::plugin::kExtraFourPoleModes);
  // Diagnostics: NLT_NO_LEVEL_MATCH measures the cards at their own levels.
  if (!match || std::getenv("NLT_NO_LEVEL_MATCH"))
    additions &= ~(1u << ambika::plugin::kExtraLevelMatch);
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

// ---- Artefacts: energy away from the note's harmonics ----------------------

void Fft(std::vector<double>& re, std::vector<double>& im) {
  const size_t n = re.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    const double a = -2.0 * 3.14159265358979323846 / static_cast<double>(len);
    for (size_t i = 0; i < n; i += len) {
      for (size_t k = 0; k < len / 2; ++k) {
        const double c = std::cos(a * k), s = std::sin(a * k);
        const size_t p = i + k, q = p + len / 2;
        const double tr = re[q] * c - im[q] * s, ti = re[q] * s + im[q] * c;
        re[q] = re[p] - tr; im[q] = im[p] - ti;
        re[p] += tr; im[p] += ti;
      }
    }
  }
}

struct Artefact { double inharmonic_db; double worst_hz; double worst_db; };
bool g_print_peaks = false;
int g_balance_override = -1;

// Plays one note of the preset with only oscillator 1 (a saw) and no
// vibrato, so the clean output holds harmonics of the note and nothing
// else. Returns the share of energy more than 12 Hz from every harmonic
// (and from the filter's whistle when it self-oscillates: the strongest
// peak that is not a harmonic is reported separately and left out).
Artefact Inharmonic(const Setting& s, int note, int balance = 0,
                     int cutoff = -1, double grid = 1.0) {
  avrlib::Random::Seed(0x21);
  static Engine engine;
  engine.SetOversampling(Oversampling());
  engine.Init(kRate);
  engine.SetAdditions(ambika::plugin::kLegacyExtras);
  for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
    engine.SetVoiceCard(v, static_cast<uint8_t>(s.card), s.two_pole);
    engine.SetVoiceFourPoleExtras(v, static_cast<uint8_t>(s.pole_mix),
                                  static_cast<uint8_t>(s.flavour));
  }
  ambika::Patch patch = PresetPatch(engine);
  patch.filter[0].mode = static_cast<uint8_t>(s.mode);
  patch.filter[0].resonance = static_cast<uint8_t>(s.resonance);
  patch.mix_balance = static_cast<uint8_t>(g_balance_override >= 0 ? g_balance_override : balance);
  patch.modulation[13].amount = 0;   // LFO 4 vibrato
  if (cutoff >= 0) {
    patch.filter[0].cutoff = static_cast<uint8_t>(cutoff);
    patch.osc[1].detune = 0;
  }
  engine.part(0).SetPatch(patch);
  engine.NoteOn(0, static_cast<uint8_t>(note), 100);
  const size_t n = 16384;
  const int skip = static_cast<int>(kRate * 0.25);
  std::vector<float> left(256), right(256);
  std::vector<double> re, im(n, 0.0);
  for (int i = 0; re.size() < n; i += 256) {
    engine.Render(left.data(), right.data(), 256);
    for (int k = 0; k < 256 && re.size() < n; ++k)
      if (i + k >= skip) re.push_back(0.5 * (left[k] + right[k]));
  }
  for (size_t i = 0; i < n; ++i)
    re[i] *= 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * i / n);
  Fft(re, im);
  const double bin = kRate / n;
  const double f0 = grid * 440.0 * std::pow(2.0, (note - 69) / 12.0);
  std::vector<double> power(n / 2);
  std::vector<bool> harmonic(n / 2, false);
  double total = 0.0;
  for (size_t b = 1; b < n / 2; ++b) {
    power[b] = re[b] * re[b] + im[b] * im[b];
    total += power[b];
    const double f = b * bin;
    const double h = std::floor(f / f0 + 0.5);
    if (h >= 1.0 && std::fabs(f - h * f0) <= 12.0 + 0.003 * h * f0) harmonic[b] = true;
  }
  // Strongest non-harmonic peak, with its neighbourhood (the whistle).
  size_t worst = 1;
  for (size_t b = 2; b < n / 2; ++b)
    if (!harmonic[b] && power[b] > power[worst]) worst = b;
  double rest = 0.0, peak = 0.0;
  for (size_t b = 1; b < n / 2; ++b) {
    if (harmonic[b]) continue;
    if (b + 6 >= worst && b <= worst + 6) { peak += power[b]; continue; }
    rest += power[b];
  }
  if (g_print_peaks) {
    // Local maxima off the harmonics, strongest first.
    std::vector<std::pair<double, size_t>> pk;
    for (size_t b = 3; b + 3 < n / 2; ++b)
      if (!harmonic[b] && power[b] >= power[b - 1] && power[b] >= power[b + 1] &&
          power[b] >= power[b - 2] && power[b] >= power[b + 2])
        pk.push_back({ power[b], b });
    std::sort(pk.rbegin(), pk.rend());
    for (size_t i = 0; i < pk.size() && i < 10; ++i) {
      const double fr = pk[i].second * bin;
      std::printf("    %8.1f Hz  %6.1f dB  (%.3f x f0)\n", fr,
                  10.0 * std::log10(pk[i].first / (total > 0 ? total : 1e-30)), fr / f0);
    }
  }
  const double t = total > 0.0 ? total : 1e-30;
  return { 10.0 * std::log10(rest / t + 1e-15), worst * bin,
           10.0 * std::log10(peak / t + 1e-15) };
}

}  // namespace

int main(int argc, char** argv) {
  const bool table = argc > 1 && std::strcmp(argv[1], "table") == 0;
  const char* only = argc > 2 ? argv[2] : nullptr;
  const int step = argc > 3 ? std::atoi(argv[3]) : 12;
  const char* kFlavours[] = { "liquid", "ms", "wobbly", "whacky" };
  std::vector<Setting> settings;
  // The ctest check runs at resonance 0 and 63; the diagnostic modes can
  // also name 32, 40, 48 and 56.
  const bool diag = argc > 1 && std::strcmp(argv[1], "table") != 0;
  std::vector<int> resos = { 0, 63 };
  if (diag) resos = { 0, 32, 40, 48, 56, 63 };
  for (int reso : resos) {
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

  if (argc > 1 && std::strcmp(argv[1], "clicks") == 0) {
    // Crackle: sparse spikes in the second difference of the full preset.
    for (const Setting& s : settings) {
      if (only && s.name.find(only) == std::string::npos) continue;
      std::printf("%s\n", s.name.c_str());
      for (int note = 24; note <= 96; note += step) {
        avrlib::Random::Seed(0x21);
        static Engine engine;
        engine.SetOversampling(Oversampling());
  engine.Init(kRate);
        engine.SetAdditions(ambika::plugin::kLegacyExtras);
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
        std::vector<float> left(256), right(256);
        std::vector<double> x;
        for (int i = 0; i < static_cast<int>(kRate * 1.5); i += 256) {
          engine.Render(left.data(), right.data(), 256);
          for (int k = 0; k < 256; ++k)
            if (i + k >= kRate * 0.2) x.push_back(0.5 * (left[k] + right[k]));
        }
        double sum = 0.0, mx = 0.0, sum4 = 0.0, xs = 0.0;
        int at = 0;
        for (size_t i = 2; i < x.size(); ++i) {
          const double d = x[i] - 2.0 * x[i - 1] + x[i - 2];
          sum += d * d; sum4 += d * d * d * d; xs += x[i] * x[i];
          if (std::fabs(d) > mx) { mx = std::fabs(d); at = static_cast<int>(i); }
        }
        const double m = static_cast<double>(x.size() - 2);
        const double rms = std::sqrt(sum / m);
        std::printf("  note %2d  level %6.1f dB  d2 crest %5.1f  d2 kurtosis %7.1f  at %.3f s\n",
                    note, Db(std::sqrt(xs / m)), mx / rms,
                    (sum4 / m) / ((sum / m) * (sum / m)), 0.2 + at / kRate);
      }
    }
    return 0;
  }

  if (argc > 4 && std::strcmp(argv[1], "dump") == 0) {
    // dump <setting name> <file> <note> [note ...]: the full preset, each
    // note held 0.45 s (legato order, one engine), raw mono float32.
    for (const Setting& s : settings) {
      if (s.name != argv[2]) continue;
      avrlib::Random::Seed(0x21);
      static Engine engine;
      engine.SetOversampling(Oversampling());
      engine.Init(kRate);
      // DUMP_PLAIN_4P=1: the 4-pole additions (pole mix, flavour) off;
      // DUMP_TWO_POLE=1: the card's 2-pole switch on.
      uint32_t additions = ambika::plugin::kLegacyExtras;
      if (std::getenv("DUMP_PLAIN_4P"))
        additions &= ~(1u << ambika::plugin::kExtraFourPoleModes);
      engine.SetAdditions(additions);
      for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
        engine.SetVoiceCard(v, static_cast<uint8_t>(s.card),
                            s.two_pole || std::getenv("DUMP_TWO_POLE") != nullptr);
        engine.SetVoiceFourPoleExtras(v, static_cast<uint8_t>(s.pole_mix),
                                      static_cast<uint8_t>(s.flavour));
      }
      ambika::Patch patch = PresetPatch(engine);
      patch.filter[0].mode = static_cast<uint8_t>(s.mode);
      patch.filter[0].resonance = static_cast<uint8_t>(s.resonance);
      engine.part(0).SetPatch(patch);
      FILE* f = std::fopen(argv[3], "wb");
      std::vector<float> left(256), right(256), mono(256);
      for (int a = 4; a < argc; ++a) {
        const uint8_t note = static_cast<uint8_t>(std::atoi(argv[a]));
        engine.NoteOn(0, note, 100);
        for (int i = 0; i < static_cast<int>(kRate * 0.45); i += 256) {
          engine.Render(left.data(), right.data(), 256);
          for (int k = 0; k < 256; ++k) mono[k] = 0.5f * (left[k] + right[k]);
          std::fwrite(mono.data(), sizeof(float), 256, f);
        }
        engine.NoteOff(0, note);
        for (int i = 0; i < static_cast<int>(kRate * 0.05); i += 256) {
          engine.Render(left.data(), right.data(), 256);
          for (int k = 0; k < 256; ++k) mono[k] = 0.5f * (left[k] + right[k]);
          std::fwrite(mono.data(), sizeof(float), 256, f);
        }
      }
      std::fclose(f);
    }
    return 0;
  }

  if (argc > 5 && std::strcmp(argv[1], "render") == 0) {
    // render <setting name> <file> <seconds> <note> [note ...]: the full
    // preset, each note on a fresh engine, held; raw mono float32, notes
    // one after another.
    for (const Setting& s : settings) {
      if (s.name != argv[2]) continue;
      FILE* f = std::fopen(argv[3], "wb");
      const int len = static_cast<int>(kRate * std::atof(argv[4]));
      for (int a = 5; a < argc; ++a) {
        avrlib::Random::Seed(0x21);
        static Engine engine;
        engine.SetOversampling(Oversampling());
        engine.Init(kRate);
        engine.SetAdditions(ambika::plugin::kLegacyExtras);
        for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
          engine.SetVoiceCard(v, static_cast<uint8_t>(s.card), s.two_pole);
          engine.SetVoiceFourPoleExtras(v, static_cast<uint8_t>(s.pole_mix),
                                        static_cast<uint8_t>(s.flavour));
        }
        ambika::Patch patch = PresetPatch(engine);
        patch.filter[0].mode = static_cast<uint8_t>(s.mode);
        patch.filter[0].resonance = static_cast<uint8_t>(s.resonance);
        if (const char* c = std::getenv("RENDER_CUTOFF"))
          patch.filter[0].cutoff = static_cast<uint8_t>(std::atoi(c));
        engine.part(0).SetPatch(patch);
        engine.NoteOn(0, static_cast<uint8_t>(std::atoi(argv[a])), 100);
        std::vector<float> left(256), right(256), mono(256);
        for (int i = 0; i < len; i += 256) {
          engine.Render(left.data(), right.data(), 256);
          for (int k = 0; k < 256; ++k) mono[k] = 0.5f * (left[k] + right[k]);
          std::fwrite(mono.data(), sizeof(float), std::min(256, len - i), f);
        }
      }
      std::fclose(f);
    }
    return 0;
  }

  if (argc > 7 && std::strcmp(argv[1], "play") == 0) {
    // play <setting name> <file> <hold s> <gap s> <svf notes> <note> ...:
    // one engine, notes one after another as a host plays them (note on,
    // hold, note off, gap). The first <svf notes> play on the SVF card, then
    // every voice switches to the setting's card, as when the card is
    // changed while playing. Raw mono float32, hold + gap per note.
    for (const Setting& s : settings) {
      if (s.name != argv[2]) continue;
      FILE* f = std::fopen(argv[3], "wb");
      const int hold = static_cast<int>(kRate * std::atof(argv[4]));
      const int gap = static_cast<int>(kRate * std::atof(argv[5]));
      const int svf_notes = std::atoi(argv[6]);
      avrlib::Random::Seed(0x21);
      static Engine engine;
      engine.SetOversampling(Oversampling());
      engine.Init(kRate);
      // PLAY_EXTRAS: the EXTRAS mask as a number (default: a new engine's).
      const char* px = std::getenv("PLAY_EXTRAS");
      engine.SetAdditions(px ? static_cast<uint32_t>(std::strtoul(px, nullptr, 0))
                             : ambika::plugin::kLegacyExtras);
      auto set_card = [&](bool svf) {
        for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
          engine.SetVoiceCard(v, static_cast<uint8_t>(svf ? 0 : s.card), !svf && s.two_pole);
          engine.SetVoiceFourPoleExtras(v, static_cast<uint8_t>(s.pole_mix),
                                        static_cast<uint8_t>(s.flavour));
        }
      };
      set_card(svf_notes > 0);
      ambika::Patch patch = PresetPatch(engine);
      patch.filter[0].mode = static_cast<uint8_t>(s.mode);
      patch.filter[0].resonance = static_cast<uint8_t>(s.resonance);
      engine.part(0).SetPatch(patch);
      std::vector<float> left(256), right(256), mono(256);
      auto run = [&](int len) {
        for (int i = 0; i < len; i += 256) {
          engine.Render(left.data(), right.data(), 256);
          for (int k = 0; k < 256; ++k) mono[k] = 0.5f * (left[k] + right[k]);
          std::fwrite(mono.data(), sizeof(float), std::min(256, len - i), f);
        }
      };
      // PLAY_OVERLAP (seconds): legato playing; each key goes down that long
      // before the previous key is released (hold and gap then mean the
      // time between key-downs, gap unused).
      const char* po = std::getenv("PLAY_OVERLAP");
      const int overlap = po ? static_cast<int>(kRate * std::atof(po)) : 0;
      int prev = -1;
      for (int a = 7; a < argc; ++a) {
        if (a - 7 == svf_notes && svf_notes > 0) set_card(false);
        const uint8_t note = static_cast<uint8_t>(std::atoi(argv[a]));
        engine.NoteOn(0, note, 100);
        if (overlap > 0) {
          if (prev >= 0) { run(overlap); engine.NoteOff(0, static_cast<uint8_t>(prev)); }
          run(hold - (prev >= 0 ? overlap : 0));
          prev = note;
          continue;
        }
        run(hold);
        engine.NoteOff(0, note);
        run(gap);
      }
      if (prev >= 0) { engine.NoteOff(0, static_cast<uint8_t>(prev)); run(gap); }
      std::fclose(f);
    }
    return 0;
  }

  if (argc > 1 && std::strcmp(argv[1], "peaks") == 0) {
    // peaks <setting name> <note> [balance]: the strongest off-harmonic lines.
    g_print_peaks = true;
    if (argc > 4) g_balance_override = std::atoi(argv[4]);
    for (const Setting& s : settings) {
      if (s.name != argv[2]) continue;
      const int note = std::atoi(argv[3]);
      std::printf("%s note %d\n", s.name.c_str(), note);
      Inharmonic(s, note, 0, -1, g_balance_override > 0 ? 0.5 : 1.0);
    }
    return 0;
  }

  if (argc > 1 && std::strcmp(argv[1], "scan") == 0) {
    // scan <setting name> <note> <cutoff from> <cutoff to>: off-harmonic
    // energy as the patch cutoff moves under a fixed note.
    for (const Setting& s : settings) {
      if (s.name != argv[2]) continue;
      const int note = std::atoi(argv[3]);
      for (int c = std::atoi(argv[4]); c <= std::atoi(argv[5]); ++c) {
        const Artefact a = Inharmonic(s, note, 0, c);
        std::printf("  note %d cutoff %3d  rest %6.1f dB  whistle %7.0f Hz (%.3f x f0) %6.1f dB\n",
                    note, c, a.inharmonic_db, a.worst_hz,
                    a.worst_hz / (440.0 * std::pow(2.0, (note - 69) / 12.0)), a.worst_db);
      }
    }
    return 0;
  }

  if (argc > 1 && std::strcmp(argv[1], "osc") == 0) {
    // Oscillators alone through the open SVF: osc 1, osc 2 (one octave
    // down, so the grid is half the note), then both.
    const Setting open = { 0, false, 0, 0, 0, 0, "open" };
    const int s2 = argc > 2 ? std::atoi(argv[2]) : 1;
    for (int note = 24; note <= 108; note += s2) {
      const Artefact a = Inharmonic(open, note, 0, 127, 1.0);
      const Artefact b = Inharmonic(open, note, 63, 127, 0.5);
      const Artefact c = Inharmonic(open, note, 32, 127, 0.5);
      std::printf("  note %3d  osc1 %6.1f (%6.0f Hz %6.1f)  osc2 %6.1f (%6.0f Hz %6.1f)  both %6.1f\n",
                  note, a.inharmonic_db, a.worst_hz, a.worst_db,
                  b.inharmonic_db, b.worst_hz, b.worst_db, c.inharmonic_db);
    }
    return 0;
  }

  if (argc > 1 && std::strcmp(argv[1], "artefacts") == 0) {
    for (const Setting& s : settings) {
      if (only && s.name.find(only) == std::string::npos) continue;
      std::printf("%s\n", s.name.c_str());
      for (int note = 24; note <= 96; note += step) {
        const Artefact a = Inharmonic(s, note);
        std::printf("  note %2d  rest %6.1f dB   strongest off-harmonic %7.0f Hz %6.1f dB\n",
                    note, a.inharmonic_db, a.worst_hz, a.worst_db);
      }
    }
    return 0;
  }

  if (argc > 1 && std::strcmp(argv[1], "level-sweep") == 0) {
    for (const Setting& s : settings) {
      if (s.card == 1 || (s.card == 0 && s.mode != 0)) continue;
      double sum = 0.0, max_peak = 0.0;
      for (int note = 36; note <= 84; note += 12) {
        const Measure m = PlayNote(s, note, true);
        if (!m.finite) return 1;
        sum += Db(m.rms);
        max_peak = std::max(max_peak, m.peak);
      }
      std::printf("%-25s mean RMS %6.2f dB, peak %.3f\n", s.name.c_str(), sum / 5.0, max_peak);
    }
    return 0;
  }

  // The level spread is checked from note 24 to note 84 on the settings that
  // pass the fundamental. The high-pass, notch and phaser responses lose
  // level as the cutoff tracks up past the audio band (the cutoff sits near
  // the 10th harmonic), and every response drops on the top notes where the
  // firmware's cutoff byte clips at 255; both are the hardware's behaviour.
  // Every setting must stay finite and below kPeakLimit on every note.
  const double kSpreadLimit = 4.5;   // dB
  // Exact 4PM (AMBIKA_4PM_EXACT=1): the self-oscillating Liquid whistle level
  // follows the cutoff as on the hardware (VOL take 1: -4.9 dB from cutoff 80
  // to 40), so the Liquid resonance-63 spread gets its own limit.
  const double kExactWhistleSpreadLimit = 6.5;   // dB
  // LP3 (3-cell loop) sits just over onset at resonance 63: MZD's 4PM card
  // whistles at cutoff 60-100 and is silent at 40, so low notes lose it.
  const double kSlpWhistleSpreadLimit = 8.0;   // dB
  const bool mission_exact = ambika_filters::FourPmExactEnabled();
  const double kPeakLimit = 0.5;     // DAC full scale = 1
  const int kSpreadTop = 84;
  auto spread_checked = [](const Setting& s) {
    if (s.card == 0) return s.mode < 2;   // LP, BP
    if (s.card == 2) return true;
    // The published 4PM wobbly flavour feeds LP1 through an RC into the
    // cutoff summer. Its pitch-spread depends on the patch waveform and the
    // resulting modulation, so a static-note level target is not meaningful.
    // Finite output and peak bounds still apply, and its small-signal pole
    // response is checked separately against the published resistor network.
    if (s.flavour == 2) return false;
    static const bool passes_bass[15] = {
      true, true, true, false, false, false, false, true, true,
      false, false, false, false, true, true };   // 11, 12: hp2, hp3 + lp1
    return passes_bass[s.pole_mix];
  };

  // Common LP target at resonance 63 (mean of notes 36..84).
  // Hidden 4P retains the original independent legacy gain target.
  const double kCardLimit = 3.0;   // dB
  auto card_checked = [](const Setting& s) {
    if (s.resonance != 63) return false;
    if (s.card == 0) return s.mode == 0;
    if (s.card == 1) return false; // hidden 4P retains independent legacy gains
    return true;
  };
  double card_lo = 1e9, card_hi = -1e9;
  std::string card_lo_name, card_hi_name;

  int failures = 0;
  for (const Setting& s : settings) {
    if (only && s.name.find(only) == std::string::npos) continue;
    double card_sum = 0.0;
    int card_count = 0;
    double lo = 1e9, hi = -1e9, max_peak = 0.0;
    int lo_note = 0, hi_note = 0;
    bool finite = true;
    std::string row;
    for (int note = 24; note <= 96; note += step) {
      const Measure m = PlayNote(s, note, true);
      finite = finite && m.finite;
      const double db = Db(m.rms);
      if (note >= 36 && note <= 84) { card_sum += db; ++card_count; }
      if (note <= kSpreadTop) {
        if (db < lo) { lo = db; lo_note = note; }
        if (db > hi) { hi = db; hi_note = note; }
      }
      if (m.peak > max_peak) max_peak = m.peak;
      char cell[32];
      std::snprintf(cell, sizeof(cell), " %d:%.1f/%.2f", note, db, m.peak);
      row += cell;
    }
    const double spread_limit =
        (mission_exact && s.card == 1 && s.flavour == 0 && s.resonance == 63)
            ? (s.pole_mix == 1 ? kSlpWhistleSpreadLimit : kExactWhistleSpreadLimit) : kSpreadLimit;
    const bool spread_bad = spread_checked(s) && hi - lo > spread_limit;
    const bool bad = !finite || max_peak > kPeakLimit || spread_bad;
    std::printf("%-30s spread %5.1f dB (low %5.1f @%d, high %5.1f @%d) peak %.2f%s%s\n",
                s.name.c_str(), hi - lo, lo, lo_note, hi, hi_note, max_peak,
                finite ? "" : " NOT FINITE", bad ? "  FAIL" : "");
    if (table) std::printf("   %s\n", row.c_str());
    if (bad) ++failures;
    if (card_checked(s) && card_count > 0) {
      const double mean = card_sum / card_count;
      if (mean < card_lo) { card_lo = mean; card_lo_name = s.name; }
      if (mean > card_hi) { card_hi = mean; card_hi_name = s.name; }
    }
  }
  if (card_hi >= card_lo) {
    const bool card_bad = card_hi - card_lo > kCardLimit;
    std::printf("card levels at resonance 63: spread %.1f dB (low %.1f %s, high %.1f %s)%s\n",
                card_hi - card_lo, card_lo, card_lo_name.c_str(), card_hi,
                card_hi_name.c_str(), card_bad ? "  FAIL" : "");
    if (card_bad) ++failures;
  }
  // Check signed gains, unchanged modes, legacy Ambika 4P and peak bounds.
  if (!only && !std::getenv("NLT_NO_LEVEL_MATCH")) {
    struct Point { int card; bool two; int mode; int resonance; double lo, hi; bool mission; };
    // SVF LP trim at resonance 63: -9 dB with the production clamp (AMBIKA_PAIR_LAW=0),
    // -2.6 dB with the pair law (same matched level).
    const char* pair_env = std::getenv("AMBIKA_PAIR_LAW");
    const double svf63 = (pair_env && pair_env[0] == '0') ? -9.0 : -2.6;
    const Point points[] = {
      {0,false,0,0,-0.03,0.03,false}, {0,false,0,32,-2.03,-1.97,false},
      {0,false,0,63,svf63-0.03,svf63+0.03,false}, {0,false,1,63,-0.03,0.03,false},
      {0,false,2,63,-0.03,0.03,false}, {0,false,3,63,-0.03,0.03,false}, // patch clamps 3 to HP
      {2,false,0,0,-1.50,-1.10,false}, {2,true,0,0,-1.80,-1.30,false},
      {2,false,0,63,3.95,4.05,false}, {2,true,0,63,1.40,2.50,false},
      {1,false,0,63,7.25,7.35,false},
      {1,false,0,63,-0.03,0.03,true}
    };
    for (const auto& point : points) {
      const Setting card = {point.card, point.two, point.mode, 0, 0, point.resonance, "gain"};
      const auto dry = PlayNote(card, 60, point.mission, false);
      const auto wet = PlayNote(card, 60, point.mission, true);
      const double actual = Db(wet.rms) - Db(dry.rms);
      const bool ok = dry.finite && wet.finite && actual >= point.lo &&
                      actual <= point.hi && wet.peak <= 0.5;
      std::printf("Level match card %d mission %d two %d mode %d reso %2d: %.2f dB (%.2f..%.2f), peak %.3f %s\n",
                  point.card, point.mission, point.two, point.mode, point.resonance, actual,
                  point.lo, point.hi, wet.peak, ok ? "PASS" : "FAIL");
      if (!ok) ++failures;
    }
  }
  std::printf("%d failing setting(s)\n", failures);
  return failures ? 1 : 0;
}
