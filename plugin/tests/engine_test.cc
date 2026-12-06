// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Smoke tests for the plug-in engine (no JUCE needed).

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <complex>
#include <string>
#include <vector>

#include "ambika_filters.h"
#include "analog.h"
#include "avrlib/random.h"
#include "engine.h"
#include "parameters.h"
#include "preview.h"
#include "yam_oscillator.h"

using ambika::plugin::Engine;
using ambika::plugin::PartSettings;

bool AnyGateOpen(const Engine& engine);

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
  std::printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
  if (!condition) {
    ++g_failures;
  }
}

struct Stats {
  double rms = 0.0;
  double peak = 0.0;
  bool finite = true;
};

Stats Measure(const std::vector<float>& buffer) {
  Stats stats;
  double sum = 0.0;
  for (float x : buffer) {
    if (!std::isfinite(x)) {
      stats.finite = false;
      continue;
    }
    sum += static_cast<double>(x) * x;
    stats.peak = std::max(stats.peak, static_cast<double>(std::fabs(x)));
  }
  stats.rms = buffer.empty() ? 0.0 : std::sqrt(sum / buffer.size());
  return stats;
}

struct StereoBuffer {
  std::vector<float> left, right;
};

StereoBuffer RenderStereo(Engine& engine, double rate, double seconds) {
  StereoBuffer out;
  out.left.resize(static_cast<size_t>(rate * seconds));
  out.right.resize(out.left.size());
  // Render in host-sized chunks, as a DAW would.
  const int chunk = 256;
  for (size_t i = 0; i < out.left.size(); i += chunk) {
    const int n = static_cast<int>(std::min<size_t>(chunk, out.left.size() - i));
    engine.Render(out.left.data() + i, out.right.data() + i, n);
  }
  return out;
}

// Mid signal (L+R)/2: at centre pan this matches the earlier mono output.
std::vector<float> Render(Engine& engine, double rate, double seconds) {
  StereoBuffer stereo = RenderStereo(engine, rate, seconds);
  std::vector<float> mid(stereo.left.size());
  for (size_t i = 0; i < mid.size(); ++i) {
    mid[i] = 0.5f * (stereo.left[i] + stereo.right[i]);
  }
  return mid;
}

// Dominant period of the signal, by autocorrelation, in samples.
double EstimatePeriod(const std::vector<float>& x, int min_lag, int max_lag) {
  double best = -1e30;
  int best_lag = min_lag;
  for (int lag = min_lag; lag <= max_lag; ++lag) {
    double sum = 0.0;
    for (size_t i = 0; i + lag < x.size(); ++i) {
      sum += x[i] * x[i + lag];
    }
    if (sum > best) {
      best = sum;
      best_lag = lag;
    }
  }
  return best_lag;
}

void TestSilenceAndNote(double rate) {
  char label[128];
  Engine engine;
  engine.Init(rate);

  Stats silence = Measure(Render(engine, rate, 0.2));
  std::snprintf(label, sizeof(label), "%.0f Hz: silent before any note", rate);
  Check(silence.finite && silence.peak < 1e-4, label);

  engine.NoteOn(0, 57, 100);  // A3, 220 Hz.
  std::vector<float> held = Render(engine, rate, 0.5);
  Stats note = Measure(held);
  std::snprintf(label, sizeof(label),
                "%.0f Hz: note produces sound (rms %.3f, peak %.3f)",
                rate, note.rms, note.peak);
  Check(note.finite && note.rms > 0.01 && note.peak < 1.0, label);

  // Pitch: the default patch is saw + square one octave down, so the period
  // should match 220 Hz (or 110 Hz from the lower oscillator).
  std::vector<float> tail(held.end() - static_cast<long>(rate * 0.2), held.end());
  const double period = EstimatePeriod(tail, static_cast<int>(rate / 400),
                                       static_cast<int>(rate / 90));
  const double frequency = rate / period;
  std::snprintf(label, sizeof(label), "%.0f Hz: pitch near 220 or 110 Hz (%.1f Hz)",
                rate, frequency);
  Check(std::fabs(frequency - 220.0) < 6.0 || std::fabs(frequency - 110.0) < 3.0,
        label);

  engine.NoteOff(0, 57);
  Render(engine, rate, 1.5);  // Default release is short.
  Stats after = Measure(Render(engine, rate, 0.2));
  std::snprintf(label, sizeof(label), "%.0f Hz: silent after release (peak %.5f)",
                rate, after.peak);
  Check(after.finite && after.peak < 1e-3, label);
}

void TestNoteBeforeFirstBlock() {
  // A host can send a note in the very first processBlock.
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);
  engine.NoteOn(0, 60, 100);
  Stats stats = Measure(Render(engine, rate, 0.1));
  Check(stats.finite && stats.rms > 0.01, "note sent before the first block sounds");
}

void TestPolyphony() {
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);
  for (int i = 0; i < 6; ++i) {
    engine.NoteOn(0, 48 + i * 4, 100);
  }
  Render(engine, rate, 0.1);
  int active = 0;
  for (int i = 0; i < 6; ++i) {
    active += engine.voice_level(i) > 0;
  }
  Check(active == 6, "poly: six notes use six voices");

  // A seventh note steals a voice rather than adding one.
  engine.NoteOn(0, 80, 100);
  Render(engine, rate, 0.05);
  Stats stats = Measure(Render(engine, rate, 0.1));
  Check(stats.finite && stats.peak < 1.0, "poly: voice stealing stays in range");
  engine.AllSoundOff();
}

void TestMonoAndUnison() {
  const double rate = 44100.0;
  Engine engine;
  engine.Init(rate);

  PartSettings settings = engine.part(0).settings();
  settings.polyphony_mode = ambika::plugin::POLYPHONY_MONO;
  engine.part(0).SetSettings(settings);
  engine.NoteOn(0, 60, 100);
  engine.NoteOn(0, 64, 100);
  Render(engine, rate, 0.1);
  int active = 0;
  for (int i = 0; i < 6; ++i) {
    active += engine.voice_level(i) > 0;
  }
  // Mono mode stacks every allocated voice on the same note.
  Check(active == 6, "mono: all voices follow the single note");
  engine.NoteOff(0, 64);
  engine.NoteOff(0, 60);
  Render(engine, rate, 1.5);

  settings.polyphony_mode = ambika::plugin::POLYPHONY_UNISON_2X;
  engine.part(0).SetSettings(settings);
  engine.NoteOn(0, 60, 100);
  Render(engine, rate, 0.1);
  active = 0;
  for (int i = 0; i < 6; ++i) {
    active += engine.voice_level(i) > 0;
  }
  Check(active == 2, "unison 2x: one note uses two voices");
}

// Ragas (part setting, as the firmware): the shift of each pitch class in
// 1/128 semitone, and pitch classes outside the raga play nothing.
double RagaPitch(int raga, uint8_t note) {
  const double rate = 44100.0;
  Engine engine;
  engine.Init(rate);
  PartSettings settings = engine.part(0).settings();
  settings.raga = static_cast<uint8_t>(raga);
  engine.part(0).SetSettings(settings);
  engine.NoteOn(0, note, 100);
  std::vector<float> held = Render(engine, rate, 0.5);
  std::vector<float> tail(held.end() - static_cast<long>(rate * 0.2), held.end());
  return rate / EstimatePeriod(tail, static_cast<int>(rate / 400), static_cast<int>(rate / 90));
}

void TestRagas() {
  // 1/4 ea: A a quarter tone (64/128 semitone) flat.
  const double ratio = RagaPitch(5, 57) / RagaPitch(0, 57);
  char label[128];
  std::snprintf(label, sizeof(label), "raga: 1/4 ea plays A a quarter tone flat (ratio %.4f)", ratio);
  Check(std::fabs(ratio - std::pow(2.0, -0.5 / 12.0)) < 0.006, label);
  Check(std::fabs(RagaPitch(5, 60) / RagaPitch(0, 60) - 1.0) < 0.006, "raga: 1/4 ea leaves C in tune");

  const double rate = 44100.0;
  Engine engine;
  engine.Init(rate);
  PartSettings settings = engine.part(0).settings();
  settings.raga = 6;  // bhairav: no D
  engine.part(0).SetSettings(settings);
  engine.NoteOn(0, 62, 100);
  Render(engine, rate, 0.1);
  int active = 0;
  for (int i = 0; i < 6; ++i) {
    active += engine.voice_level(i) > 0;
  }
  Check(active == 0, "raga: bhairav ignores D, a note outside the raga");
  engine.NoteOn(0, 60, 100);
  Render(engine, rate, 0.1);
  active = 0;
  for (int i = 0; i < 6; ++i) {
    active += engine.voice_level(i) > 0;
  }
  Check(active > 0, "raga: bhairav plays C");
}

void TestRagaReleaseAfterChange() {
  using namespace ambika::plugin;
  constexpr double rate = 44100.0;
  for (int mode = POLYPHONY_MONO; mode < POLYPHONY_MODE_LAST; ++mode) {
    for (int pedal = 0; pedal < 2; ++pedal) {
      Engine engine;
      engine.Init(rate);
      auto settings = engine.part(0).settings();
      settings.polyphony_mode = static_cast<uint8_t>(mode);
      settings.raga = 0;
      engine.part(0).SetSettings(settings);
      engine.NoteOn(0, 62, 100);
      Render(engine, rate, 0.08);
      Check(AnyGateOpen(engine), "raga transition: D sounds initially");
      if (pedal) engine.ControlChange(0, 64, 127);
      settings.raga = 6;  // Bhairav excludes D.
      engine.part(0).SetSettings(settings);
      engine.NoteOff(0, 62);
      if (pedal) {
        Check(AnyGateOpen(engine), "raga transition: sustain holds excluded D");
        engine.ControlChange(0, 64, 0);
      }
      char label[128];
      std::snprintf(label, sizeof(label), "raga transition: release excluded D mode=%d sustain=%d", mode, pedal);
      Check(!AnyGateOpen(engine) && engine.part(0).num_pressed_keys() == 0, label);
      Render(engine, rate, 0.08);
      engine.NoteOn(0, 62, 100);
      Check(!AnyGateOpen(engine) && engine.part(0).num_pressed_keys() == 0,
            "raga transition: new excluded D remains rejected");
    }
  }
  for (int mode = VOICE_MODE_PER_PART; mode < VOICE_MODE_LAST; ++mode) {
    for (int dir : {ARPEGGIO_DIRECTION_UP, ARPEGGIO_DIRECTION_CHORD}) {
      Engine engine;
      engine.Init(rate);
      engine.SetVoiceMode(static_cast<uint8_t>(mode), 1);
      auto settings = engine.part(0).settings();
      settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
      settings.arp_direction = static_cast<uint8_t>(dir);
      settings.raga = 0;
      engine.part(0).SetSettings(settings);
      engine.NoteOn(0, 62, 100);
      Render(engine, rate, 0.3);
      settings.raga = 6;
      engine.part(0).SetSettings(settings);
      engine.NoteOff(0, 62);
      Render(engine, rate, 0.3);
      char label[128];
      std::snprintf(label, sizeof(label), "raga transition: arp release mode=%d dir=%d", mode, dir);
      Check(!AnyGateOpen(engine) && engine.part(0).num_pressed_keys() == 0, label);
    }
  }
}

void TestIndependentInstances() {
  // Two engines must not share state (the firmware uses globals).
  const double rate = 48000.0;
  Engine a;
  Engine b;
  a.Init(rate);
  b.Init(rate);
  a.NoteOn(0, 60, 100);
  Render(a, rate, 0.2);
  Stats quiet = Measure(Render(b, rate, 0.2));
  Check(quiet.peak < 1e-4, "instances: a note on one engine is silent on another");
  // Noise and random modulation expose a shared RNG even when ordinary saw
  // tests are silent on the second instance. Compare exact DAC bytes.
  ambika::plugin::VoiceCard v, w, interferer;
  auto init = [](ambika::plugin::VoiceCard& card) {
    card.Init();
    auto p = card.patch();
    p.mix_noise = 63;
    card.set_patch(p);
    card.Trigger(60*128, 200, 0);
  };
  avrlib::Random::Seed(0x21); init(v);
  avrlib::Random::Seed(0x21); init(w);
  init(interferer);
  bool exact = true, active = false;
  for(int i=0;i<1024;++i) {
    v.ProcessBlock();
    interferer.ProcessBlock();
    interferer.ProcessBlock();
    w.ProcessBlock();
    exact &= v.modulation_source(ambika::MOD_SRC_NOISE) == w.modulation_source(ambika::MOD_SRC_NOISE);
    for(int j=0;j<ambika::kAudioBlockSize;++j) {
      exact &= v.output()[j] == w.output()[j];
      active |= v.output()[j] != 128;
    }
  }
  Check(exact && active,"instances: independent voicecard RNG and exact noise DAC stream");

  // Same original LFSR polynomial and period, scoped state restored even
  // after nested firmware calls and UI preview rendering.
  uint16_t expected = 0x21, state = expected, inner = 0x5a5a;
  avrlib::Random::Seed(0x1234);
  bool sequence = true;
  {
    avrlib::Random::ScopedState scope(state);
    for (int i = 0; i < 65535; ++i) {
      expected = (expected >> 1) ^ (-(expected & 1) & 0xb400);
      sequence &= avrlib::Random::GetWord() == expected;
      if (i == 100) {
        {
          avrlib::Random::ScopedState nested(inner);
          avrlib::Random::GetWord();
        }
        uint8_t wave[160];
        ambika::plugin::RenderLfoPreview(ambika::LFO_WAVEFORM_S_H, wave, 160);
        sequence &= avrlib::Random::state() == expected;
      }
    }
  }
  Check(sequence && state == 0x21 && avrlib::Random::state() == 0x1234,
        "instances: original 65535-step LFSR and nested/preview scope isolation");

  // Controller RNG is one state shared by the parts of one instrument,
  // but independent from other controllers and voicecards.
  auto setup = [](Engine& e) {
    using namespace ambika::plugin;
    e.Init(48000.);
    e.SetExternalClock(true);
    auto& p=e.part(0);
    auto s=p.settings();
    s.arp_mode=ARP_SEQUENCER_MODE_ARPEGGIATOR;
    s.arp_direction=ARPEGGIO_DIRECTION_RANDOM;
    s.arp_divider=14;
    s.arp_octave=2;
    s.arp_pattern=0;
    p.SetSettings(s);
    auto patch=p.patch();
    patch.mix_noise=63;
    patch.env_lfo[0].shape=ambika::LFO_WAVEFORM_S_H;
    patch.env_lfo[0].rate=127;
    p.SetPatch(patch);
    e.ExternalClockStart();
    for (int n : {48,55,60}) e.NoteOn(0,n,100);
  };
  Engine x,y,z;
  setup(x);setup(y);setup(z);
  bool same=true, heard=false;
  float l[128],r[128],ll[128],rr[128],trashL[128],trashR[128];
  for(int i=0;i<256;++i) {
    x.ExternalClockTick();x.Render(l,r,128);
    z.ExternalClockTick();z.Render(trashL,trashR,128);
    z.ExternalClockTick();z.Render(trashL,trashR,128);
    y.ExternalClockTick();y.Render(ll,rr,128);
    for(int j=0;j<128;++j){same &= l[j]==ll[j] && r[j]==rr[j];heard |= std::abs(l[j])>1e-4f;}
    for(int v=0;v<6;++v) same &= x.voice(v).pitch_target()==y.voice(v).pitch_target()
        && x.voice(v).modulation_source(ambika::MOD_SRC_LFO_1)==y.voice(v).modulation_source(ambika::MOD_SRC_LFO_1);
  }
  Check(same && heard,"instances: controller random arp/S&H and noisy audio independent across engines");
}

void TestPatchEdits() {
  // Sweep every patch byte through its range while a note plays: nothing may
  // crash or produce non-finite output.
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);
  engine.NoteOn(0, 60, 127);
  bool finite = true;
  for (uint8_t address = 0; address < 104; ++address) {
    const uint8_t original = engine.part(0).GetPatchValue(address);
    for (int value = 0; value < 256; value += 51) {
      engine.part(0).SetPatchValue(address, static_cast<uint8_t>(value));
      Stats stats = Measure(Render(engine, rate, 0.003));
      finite = finite && stats.finite;
    }
    engine.part(0).SetPatchValue(address, original);
  }
  Check(finite, "patch: every byte/value combination renders finite audio");
}


int ActiveVoices(const Engine& engine, uint8_t mask) {
  int active = 0;
  for (int i = 0; i < 6; ++i) {
    if ((mask & (1 << i)) && engine.voice_level(i) > 0) ++active;
  }
  return active;
}

void TestMultiPart() {
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);

  // Part 1 on channel 1 with voices 1-3, part 2 on channel 2 with voices 4-6.
  ambika::plugin::PartMapping mapping;
  mapping.midi_channel = 1;
  engine.SetPartMapping(0, mapping);
  mapping.midi_channel = 2;
  engine.SetPartMapping(1, mapping);
  const uint8_t split[6] = { 0, 0, 0, 1, 1, 1 };
  engine.SetVoiceAssignment(split);
  Check(engine.part(0).num_voices() == 3 && engine.part(1).num_voices() == 3,
        "multi: voices split 3/3 between parts 1 and 2");

  engine.NoteOn(1, 60, 100);  // MIDI channel 2.
  Render(engine, rate, 0.1);
  Check(ActiveVoices(engine, 0x07) == 0 && ActiveVoices(engine, 0x38) == 1,
        "multi: a channel 2 note plays on a part 2 voice only");
  engine.NoteOn(0, 64, 100);  // MIDI channel 1.
  Render(engine, rate, 0.1);
  Check(ActiveVoices(engine, 0x07) == 1, "multi: a channel 1 note plays on part 1");

  // Each part keeps its own patch: close part 2's filter only.
  engine.part(1).SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF, 0);
  Check(engine.part(0).GetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF) != 0,
        "multi: editing part 2 leaves part 1's patch alone");
  engine.AllSoundOff();
  Render(engine, rate, 0.3);  // Let the output coupling settle.

  // Key split on one channel: part 1 below C4, part 2 from C4.
  mapping.midi_channel = 0;
  mapping.keyrange_low = 0;
  mapping.keyrange_high = 59;
  engine.SetPartMapping(0, mapping);
  mapping.keyrange_low = 60;
  mapping.keyrange_high = 127;
  engine.SetPartMapping(1, mapping);
  engine.NoteOn(5, 40, 100);
  engine.NoteOn(5, 72, 100);
  Render(engine, rate, 0.1);
  Check(ActiveVoices(engine, 0x07) == 1 && ActiveVoices(engine, 0x38) == 1,
        "multi: key split sends low and high notes to different parts");
  engine.AllSoundOff();
  Render(engine, rate, 0.3);  // Let the output coupling settle.

  // A part without voices is silent; moving a voice to it makes it play.
  mapping = ambika::plugin::PartMapping();
  mapping.midi_channel = 1;
  engine.SetPartMapping(0, mapping);
  mapping.midi_channel = 2;
  engine.SetPartMapping(1, mapping);
  mapping.midi_channel = 3;
  engine.SetPartMapping(2, mapping);
  engine.NoteOn(2, 60, 100);
  Stats silent = Measure(Render(engine, rate, 0.1));
  Check(silent.peak < 1e-4, "multi: a part with no voices is silent");
  engine.NoteOff(2, 60);
  const uint8_t moved[6] = { 0, 0, 0, 1, 1, 2 };
  engine.SetVoiceAssignment(moved);
  engine.NoteOn(2, 60, 100);
  Render(engine, rate, 0.1);
  Check(engine.voice_level(5) > 0 && ActiveVoices(engine, 0x1f) == 0,
        "multi: a voice moved to part 3 plays part 3's notes");
}


void TestRetiredFilterModels() {
  // Patch bytes 104/105 held the Surge (1..8) and Ripples (9) filter model
  // and variant. Loading such a patch plays the Ambika SVF and keeps mode,
  // cutoff and resonance.
  Engine engine;
  engine.Init(48000.0);
  auto& part = engine.part(0);
  bool cleared = true;
  for (int model : { 1, 3, 8, 9, 10, 200 }) {
    ambika::Patch patch = part.patch();
    uint8_t* bytes = reinterpret_cast<uint8_t*>(&patch);
    bytes[ambika::plugin::kPatchRetiredFilterModel] = static_cast<uint8_t>(model);
    bytes[ambika::plugin::kPatchRetiredFilterVariant] = 3;
    patch.filter[0].mode = ambika::FILTER_MODE_HP;
    patch.filter[0].cutoff = 50;
    patch.filter[0].resonance = 40;
    part.SetPatch(patch);
    cleared = cleared && part.GetPatchValue(ambika::plugin::kPatchRetiredFilterModel) == 0
              && part.GetPatchValue(ambika::plugin::kPatchRetiredFilterVariant) == 0
              && part.patch().filter[0].mode == ambika::FILTER_MODE_HP
              && part.patch().filter[0].cutoff == 50 && part.patch().filter[0].resonance == 40;
  }
  Check(cleared, "filter: retired models 1..8, 9 and 10+ load as the Ambika SVF, mode/cutoff/resonance kept");
  part.SetPatchValue(ambika::plugin::kPatchRetiredFilterModel, 3);
  Check(part.GetPatchValue(ambika::plugin::kPatchRetiredFilterModel) == 0,
        "filter: the retired model byte cannot be set");
}


// ---- Filter cards (ambika_filters.h) ---------------------------------------

namespace af = ambika_filters;

const double kFilterRate = 78400.0;

// Runs one card the way AnalogVoice does: one control tick per two samples.
struct FilterRun {
  af::VoiceFilter filter;
  int phase = 0;
  FilterRun(af::Card card, int cutoff, int resonance, int mode = 0) {
    filter.Init(kFilterRate, kFilterRate / 2.0, 2);
    filter.SetCard(card);
    filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(resonance),
                       static_cast<uint8_t>(mode), 1.0f);
  }
  float Step(float in) {
    if ((phase++ & 1) == 0) {
      filter.Tick();
    }
    return filter.Process(in);
  }
};

// Pitch and level of a card left alone with silence at its input: one second
// to settle (or settle_seconds), one second measured (rising zero crossings,
// interpolated). tuned: with the in-tune whistle addition on.
void SelfOscillation(af::Card card, int cutoff, int resonance, double* hz, double* rms,
                     bool tuned = false, double settle_seconds = 1.0) {
  FilterRun run(card, cutoff, resonance);
  run.filter.SetTunedWhistle(tuned);
  const int n = static_cast<int>(kFilterRate);
  const int settle = static_cast<int>(kFilterRate * settle_seconds);
  for (int i = 0; i < settle; ++i) {
    run.Step(0.0f);
  }
  double sum = 0.0, first = -1.0, last = -1.0;
  int crossings = 0;
  float previous = 0.0f;
  for (int i = 0; i < n; ++i) {
    const float y = run.Step(0.0f);
    if (i > 0 && previous <= 0.0f && y > 0.0f) {
      const double t = (i - 1) + previous / (previous - y);
      if (first < 0.0) {
        first = t;
      }
      last = t;
      ++crossings;
    }
    previous = y;
    sum += static_cast<double>(y) * y;
  }
  *hz = crossings > 1 ? (crossings - 1) * kFilterRate / (last - first) : 0.0;
  *rms = std::sqrt(sum / n);
}

// Gain of the output stage with the VCA fully open: the SVF's table tops out
// at 0.99 (to the power 1.154), the 4P and SMR4 are louder by their VCA gain.
double FullLevelGain(af::Card card) {
  return card == af::CARD_SVF ? std::pow(0.99, 1.154) : af::ConstantsFor(card).vca_gain;
}

// A sine through one card: output rms over input rms, and the output peak,
// measured over the second half of a second.
struct SineResult { double gain; double peak; };
SineResult SineThrough(af::Card card, int cutoff, int resonance, double hz, float volts, float level = 1.0f) {
  FilterRun run(card, cutoff, resonance);
  run.filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(resonance), 0, level);
  const int n = static_cast<int>(kFilterRate / 2);
  double sum = 0.0, peak = 0.0;
  for (int i = 0; i < 2 * n; ++i) {
    const float y = run.Step(volts * static_cast<float>(std::sin(2.0 * af::kPi * hz * i / kFilterRate)));
    if (i >= n) {
      sum += static_cast<double>(y) * y;
      peak = std::max(peak, std::fabs(static_cast<double>(y)));
    }
  }
  return { std::sqrt(sum / n) / (volts / std::sqrt(2.0)), peak };
}

// Gain in dB for a small sine, resonance 0, relative to the card's own gain
// with the VCA fully open (so this is the filter's response alone).
double FilterGainDb(af::Card card, int cutoff, double hz, int mode = 0, bool two_pole = false) {
  FilterRun run(card, cutoff, 0, mode);
  run.filter.SetTwoPole(two_pole);
  const int n = static_cast<int>(kFilterRate / 2);
  double sum = 0.0;
  for (int i = 0; i < 2 * n; ++i) {
    const float y = run.Step(0.1f * static_cast<float>(std::sin(2.0 * af::kPi * hz * i / kFilterRate)));
    if (i >= n) {
      sum += static_cast<double>(y) * y;
    }
  }
  return 20.0 * std::log10(std::sqrt(sum / n) / (0.1 / std::sqrt(2.0)) / FullLevelGain(card) + 1e-12);
}

bool Near(double value, double target, double tolerance) {
  return std::fabs(value - target) <= tolerance;
}

std::complex<double> MissionPoleMixResponse(double frequency_hz, double cutoff_hz,
                                            int mode, uint8_t resonance = 0) {
  // Independently transcribed from the 4PM pole-mixing paper and resistor
  // network: gains are 22k/R10 for each selected LP tap.
  static const double gains[af::PM_COUNT][4] = {
      {0,0,0,22.0/68.0}, {0,0,0,22.0/68.0},
      {0,22.0/82.0*0.5800,0,0}, {0,22.0/82.0,0,0},
      {0.22,0.22,0,0}, {0.22,22.0/49.9,0.22,0},
      {0.22,22.0/33.2,22.0/33.2,0.22}, {0.22*0.5585,0.22*0.5585,0,0},
      {0,0.22,22.0/49.9,0.22},
      {0.22,22.0/49.9,22.0/49.9,0},
      {0.22,22.0/33.2,22.0/16.5,22.0/24.9},
      {0.22*0.8035,22.0/49.9*0.8035,0.22*0.8035,0},
      {0.22,22.0/33.2,22.0/33.2,0.22},
      {0.22,22.0/49.9,22.0/49.9,0},
      {0.22*0.7320,22.0/33.2*0.7320,22.0/16.5*0.7320,22.0/24.9*0.7320},
  };
  // LP2, BP2, HP2+LP1, PHASER+LP1 carry the output trims fitted to MZD's
  // card (-4.73, -5.06, -1.90, -2.71 dB).
  static const bool first_on[af::PM_COUNT] = {
      true,false,true,false,false,false,false,true,true,false,false,
      true,true,true,true};
  const std::complex<double> s(0.0, 2.0 * af::kPi * frequency_hz);
  const double w = 2.0 * af::kPi * cutoff_hz;
  const std::complex<double> input_hp = s / (s + 2.0 * af::kPi * 0.33863);
  const std::complex<double> input = -0.33 * input_hp / (1.0 + s / (2.0 * af::kPi * 48229.0));
  const double mission_loop = af::FourPoleMissionLoopGain(resonance / 255.0f);
  const std::complex<double> hp_ff = s / (s + 2.0 * af::kPi * 7.1627);
  std::complex<double> poles[4];
  // SLP: C21 path, pole ratio and cell gain fitted to MZD's card (5, 1.03).
  const double first_w = first_on[mode] ? w : af::FourPmFastRatio() * w;
  const double first_g = first_on[mode] ? 1.0 : af::FourPmFastGain();
  const std::complex<double> first_cell = -first_g * first_w / (s + first_w);
  const std::complex<double> cell = -w / (s + w);
  const std::complex<double> loop = first_cell * cell * cell * cell;
  const std::complex<double> x = input *
      (1.0 + mission_loop * (0.00990099 / 0.0909091) * hp_ff) /
      (1.0 + mission_loop * loop);
  poles[0] = first_cell * x;
  for (int i = 1; i < 4; ++i) {
    poles[i] = cell * poles[i - 1];
  }
  std::complex<double> output(0.0, 0.0);
  for (int i = 0; i < 4; ++i) output -= gains[mode][i] * poles[i];
  output *= s / (s + 2.0 * af::kPi * 3.078);
  output *= 1.0 / (1.0 + s / (2.0 * af::kPi * 48229.0));
  output *= 16.0 * (0.3 - 0.018);
  return output;
}

double RipplesResonanceCurrent(double resonance) {
  // Original Eureka/Milkman RipplesEngine::VtoIConverter, source revision
  // 6329a29. The path is the 47k/22k/62k current converter in that model.
  constexpr double feedback_r = 47000.0;
  constexpr double control_r = 22000.0;
  constexpr double pot_r = 62000.0;
  const double vp = 12.0 * resonance;
  const double vnom = -vp * feedback_r / pot_r;
  const double vout = std::max(vnom, -10.0);
  const double nrc = pot_r * feedback_r;
  const double nrp = control_r * feedback_r;
  const double nrfb = control_r * pot_r;
  const double vneg = (vp * nrp + vout * nrfb) / (nrc + nrp + nrfb);
  return std::max((vneg - vout) / feedback_r, 0.0);
}

std::complex<double> OriginalRipplesLinearResponse(double frequency_hz,
                                                   double cutoff_hz,
                                                   double resonance) {
  // Exact small-signal LP4 formula from ripples_core.h at 6329a29. This is a
  // source-based response comparison; it excludes the separate lp4vca output.
  constexpr double cell_r = 33000.0;
  constexpr double input_gain = 33000.0 / 100000.0;
  constexpr double feedback_gain = 1000.0 / 23000.0;
  constexpr double feedforward_gain = 1000.0 / 301000.0;
  constexpr double feedforward_r = 301000.0;
  constexpr double feedforward_c = 220e-9;
  constexpr double vt2 = 2.0 * 8.617333262145e-5 * (40.0 + 273.15);
  const double ota = cell_r * RipplesResonanceCurrent(resonance) / vt2;
  const std::complex<double> s(0.0, 2.0 * af::kPi * frequency_hz);
  const double w = 2.0 * af::kPi * cutoff_hz;
  const std::complex<double> cell = -w / (s + w);
  const std::complex<double> hp_ff = s / (s + 1.0 / (feedforward_r * feedforward_c));
  const std::complex<double> a = input_gain + ota * feedforward_gain * hp_ff;
  const double b = ota * feedback_gain;
  const std::complex<double> cell4 = cell * cell * cell * cell;
  const std::complex<double> u = a / (1.0 + b * cell4);
  return (-100000.0 / 33000.0) * cell4 * u;
}

struct MissionRingdownStats {
  double rms = 0.0;
  double cutoff_fundamental = 0.0;
  double crossing_hz = 0.0;
};

// Exact 4PM (AMBIKA_4PM_EXACT=1, filter-4pm-exact3 section 14): the cells sit
// at the V2164 cutoff law frequency and the input carries the Shruthi
// oscillator scale (2.5/2.048 x 0.5 x 0.931 = 0.568); the firmware scales the
// resonance byte by 92/256, so the onset moves to bytes 184/188 (codes 66/67)
// and the slower build-up near that onset needs a longer probe. The LP4
// loop oscillates at the cell frequency.
bool MissionExact() { return af::FourPmExactEnabled(); }
double MissionCellHz(double cutoff) {
  return MissionExact() && af::FourPmExactVca()
      ? static_cast<double>(af::FourPmExactCellHz(static_cast<float>(cutoff)))
      : af::FourPoleMissionCutoffToHz(cutoff);
}
double MissionInputScale() {
  return MissionExact() ? static_cast<double>(af::FourPmExactInputGain()) : 1.0;
}
MissionRingdownStats MeasureMissionRingdown(uint8_t resonance, double reference_hz = 384.0,
                                            uint8_t cutoff = 120,
                                            int total = 72000) {
  af::VoiceFilter filter;
  filter.Init(48000.0, 39200.0, 2);
  filter.SetCard(af::CARD_4P);
  filter.SetExtras(true, af::PM_LP4, af::FLAVOUR_LIQUID);
  filter.SetControls(cutoff, resonance, 0, 1.0f);
  for (int i = 0; i < 4000; ++i) filter.Tick();
  const int first = total - 24000;
  const int count = total - first;
  double sum_sq = 0.0, si = 0.0, co = 0.0;
  int crossings = 0;
  float previous = 0.0f;
  for (int n = 0; n < total; ++n) {
    const float y = filter.Process(n == 0 ? 0.005f : 0.0f);
    if (n < first) continue;
    sum_sq += static_cast<double>(y) * y;
    const double phase = 2.0 * af::kPi * reference_hz * n / 48000.0;
    si += y * std::sin(phase);
    co += y * std::cos(phase);
    if ((y < 0.0f && previous >= 0.0f) || (y >= 0.0f && previous < 0.0f)) ++crossings;
    previous = y;
  }
  return {std::sqrt(sum_sq / count), 2.0 * std::hypot(si, co) / count,
          crossings / (2.0 * (count / 48000.0))};
}
void TestMissionPoleMixResponses() {
  constexpr double sample_rate = 48000.0;
  constexpr double input_amplitude = 0.001;
  constexpr uint8_t cutoff = 120;
  constexpr double cutoff_hz = 12.0 * 32.0;
  const double cell_hz = MissionCellHz(cutoff);
  const double input_scale = MissionInputScale();
  const double frequencies[] = {234.375, 527.34375, 1171.875};
  bool accurate = af::FourPoleMissionLoopGain(1.0f) == 16.0f &&
      Near(af::FourPoleMissionCutoffToHz(120.0), cutoff_hz, 1e-9);
  double worst = 0.0;
  int measured = 0;
  for (int mode = 0; mode < af::PM_COUNT; ++mode) {
    for (int flavour = 0; flavour < af::FLAVOUR_COUNT; ++flavour) {
      for (double frequency : frequencies) {
        af::VoiceFilter signal, noise_only;
        signal.Init(sample_rate, 39200.0, 2);
        noise_only.Init(sample_rate, 39200.0, 2);
        signal.SetCard(af::CARD_4P);
        noise_only.SetCard(af::CARD_4P);
        signal.SetExtras(true, static_cast<af::PoleMixMode>(mode),
                         static_cast<af::Flavour>(flavour));
        noise_only.SetExtras(true, static_cast<af::PoleMixMode>(mode),
                             static_cast<af::Flavour>(flavour));
        signal.SetControls(cutoff, 0, 0, 0.3f);
        noise_only.SetControls(cutoff, 0, 0, 0.3f);
        for (int i = 0; i < 1200; ++i) {
          signal.Tick();
          noise_only.Tick();
        }
        double si = 0.0, co = 0.0;
        const int total = 8192;
        const int warm = total / 2;
        for (int n = 0; n < total; ++n) {
          const double phase = 2.0 * af::kPi * frequency * n / sample_rate;
          const float input = static_cast<float>(input_amplitude * std::sin(phase));
          const float y = signal.Process(input);
          const float baseline = noise_only.Process(0.0f);
          if (n >= warm) {
            const double sample = y - baseline;
            si += sample * std::sin(phase);
            co += sample * std::cos(phase);
          }
        }
        const double measured_amplitude = 2.0 * std::hypot(si, co) / warm;
        const double expected_amplitude = input_amplitude * input_scale *
            std::abs(MissionPoleMixResponse(frequency, cell_hz, mode));
        const double error = std::fabs(measured_amplitude / expected_amplitude - 1.0);
        worst = std::max(worst, error);
        accurate &= std::isfinite(error) && error < 0.10;
        ++measured;
      }
    }
  }
  std::printf("Shruthi 4PM transfer response: %d mode/flavour/frequency cases, worst %.2f%% "
              "(exact %d, cell %.2f Hz, input scale %.4f)\n",
              measured, worst * 100.0, MissionExact() ? 1 : 0, cell_hz, input_scale);
  Check(accurate, "filter: 4PM all 15 modes x 4 flavours match published linear responses and 10p switched cell");

  // Directly compare with the historic Eureka Ripples small-signal response.
  // Match a stable small-signal feedback-loop setting, then level-match LP4 at
  // fc. A loop gain at or above 4 reaches self-oscillation for this four-cell
  // denominator and is not a valid linear transfer anchor.
  constexpr uint8_t mission_resonance_byte = 32;
  constexpr double mission_resonance = mission_resonance_byte / 255.0;
  const double mission_loop = af::FourPoleMissionLoopGain(mission_resonance);
  const double ripples_loop_per_control =
      33000.0 * RipplesResonanceCurrent(1.0) /
      (2.0 * 8.617333262145e-5 * (40.0 + 273.15)) * (1000.0 / 23000.0);
  const double ripples_resonance = mission_loop / ripples_loop_per_control;
  const auto new_at_fc = MissionPoleMixResponse(cutoff_hz, cutoff_hz, af::PM_LP4, mission_resonance_byte);
  const auto old_at_fc = OriginalRipplesLinearResponse(cutoff_hz, cutoff_hz,
                                                        ripples_resonance);
  const double level_match = std::abs(old_at_fc / new_at_fc);
  double worst_level_matched_db = 0.0;
  for (double ratio : {0.25, 0.5, 1.0, 2.0, 4.0}) {
    const double frequency = cutoff_hz * ratio;
    const auto mission = MissionPoleMixResponse(frequency, cutoff_hz,
                                                af::PM_LP4, mission_resonance_byte);
    const auto ripples = OriginalRipplesLinearResponse(
        frequency, cutoff_hz, ripples_resonance);
    const double db = 20.0 * std::log10(
        std::max(1e-15, level_match * std::abs(mission) / std::abs(ripples)));
    worst_level_matched_db = std::max(worst_level_matched_db, std::fabs(db));
  }
  std::printf("Ripples source-response comparison: loop matched %.4f (Ripples control %.3f); "
              "LP4 level-matched at %.1f Hz; worst shape delta %.2f dB over 0.25-4x fc\n",
              mission_loop, ripples_resonance, cutoff_hz, worst_level_matched_db);
  Check(mission_loop < 4.0 && ripples_resonance < 1.0 && std::isfinite(worst_level_matched_db) && worst_level_matched_db <= 0.05, "filter: stable level-matched 4PM/Ripples LP4 small-signal shape");
  // The four-cell LP4 loop crosses unity near loop gain 4. Verify that the
  // nonlinear path decays just below onset and sustains a cutoff-pitched ring
  // just above it. This is a model stability regression, not a hardware fit.
  const uint8_t below_byte = MissionExact() ? 188 : 63;
  const uint8_t above_byte = MissionExact() ? 192 : 65;
  // Exact mode probes at cutoff byte 160 (cutoff 80 on note 64), where VOL's
  // second session shows the edge: resonance 48 (byte 192) holds a whistle,
  // 47 (byte 188) does not (section 16). The low-frequency leak raises the
  // onset at lower cutoffs, so the edge is cutoff-dependent.
  const uint8_t probe_cutoff = MissionExact() ? 160 : 120;
  const double whistle_hz = MissionExact() ? MissionCellHz(160.0) : 384.0;
  const double whistle_tolerance_hz = MissionExact() ? 0.01 * whistle_hz : 2.0;
  const int probe_samples = MissionExact() ? 480000 : 72000;
  const MissionRingdownStats below_onset =
      MeasureMissionRingdown(below_byte, whistle_hz, probe_cutoff, probe_samples);
  const MissionRingdownStats above_onset =
      MeasureMissionRingdown(above_byte, whistle_hz, probe_cutoff, probe_samples);
  // The fundamental is read at the measured whistle pitch: near the onset the
  // leak pulls it a few hertz from the cell frequency, which is enough to
  // cancel a fixed-frequency correlation over the 0.5 s window.
  const double fundamental = MissionExact()
      ? MeasureMissionRingdown(above_byte, above_onset.crossing_hz, probe_cutoff, probe_samples)
            .cutoff_fundamental
      : above_onset.cutoff_fundamental;
  std::printf("4PM ringdown onset probe: byte %d tail %.6g V; byte %d tail %.4f V at %.1f Hz (expected %.1f Hz, fundamental %.4f V)\n",
              below_byte, below_onset.rms, above_byte, above_onset.rms,
              above_onset.crossing_hz, whistle_hz, fundamental);
  // Exact mode (refit to VOL's second session, section 15): just above
  // onset the whistle is weaker (about 0.08 V here), as on the hardware,
  // where resonance 48 already sits 10 dB under resonance 63.
  const double above_min_rms = MissionExact() ? 0.03 : 0.1;
  Check(below_onset.rms < 0.001 && above_onset.rms > above_min_rms &&
        std::fabs(above_onset.crossing_hz - whistle_hz) < whistle_tolerance_hz &&
        fundamental > above_onset.rms,
        "filter: 4PM self-oscillation onset brackets bytes 63-65 near cutoff");

  // The Ambika tuner table is calibrated for the Ambika circuit. Selecting
  // the distinct 4PM board must not apply that unrelated resonance trim.
  af::VoiceFilter mission_raw, mission_tuned;
  mission_raw.Init(48000.0, 39200.0, 2);
  mission_tuned.Init(48000.0, 39200.0, 2);
  mission_raw.SetCard(af::CARD_4P);
  mission_tuned.SetCard(af::CARD_4P);
  mission_raw.SetExtras(true, af::PM_LP4, af::FLAVOUR_LIQUID);
  mission_tuned.SetExtras(true, af::PM_LP4, af::FLAVOUR_LIQUID);
  mission_raw.SetControls(144, 255, 0, 0.4f);
  mission_tuned.SetControls(144, 255, 0, 0.4f);
  mission_tuned.SetTunedWhistle(true);
  for (int i = 0; i < 1200; ++i) {
    mission_raw.Tick();
    mission_tuned.Tick();
  }
  bool mission_table_isolated = true;
  for (int i = 0; i < 12000; ++i) {
    const float input = 0.4f * static_cast<float>(
        std::sin(2.0 * af::kPi * 320.0 * i / 48000.0));
    mission_table_isolated &= mission_raw.Process(input) ==
                               mission_tuned.Process(input);
  }
  Check(mission_table_isolated,
        "filter: the Ambika whistle table does not retune the distinct 4PM circuit");
}

void TestFilterCards() {
  using ambika::plugin::AnalogVoice;
  const char* names[] = { "SVF", "4P", "SMR4" };
  char what[160];

  // Firmware cutoff value to hertz: 2 steps per semitone. With nominal parts
  // value 0 is 12.7 Hz on the SVF and 4P cards and 16.2 Hz on the SMR4, so
  // value 120 is 406 Hz or 518 Hz. No card has a trimmer for this figure.
  const double at_120[] = { 406.4, 406.4, 518.4 };
  bool law = Near(AnalogVoice::CutoffToHz(120.0), 406.4, 0.01)
             && Near(AnalogVoice::CutoffToHz(144.0), 812.8, 0.02)
             && Near(AnalogVoice::CutoffToHz(122.0) / AnalogVoice::CutoffToHz(120.0),
                     std::pow(2.0, 1.0 / 12.0), 1e-9);
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    law = law && Near(af::CutoffToHz(static_cast<af::Card>(c), 120.0), at_120[c], 0.01);
  }
  Check(law, "filter: cutoff value 120 is 406 Hz (SVF, 4P) or 518 Hz (SMR4), 2 steps per semitone");

  double worst = 0.0;
  for (int i = -8000; i <= 8000; ++i) {
    const float x = i * 0.001f;
    worst = std::max(worst, std::fabs(static_cast<double>(af::FastTanh(x)) - std::tanh(static_cast<double>(x))));
  }
  Check(worst < 2e-4, "filter: the fast tanh is within 2e-4 of tanh");
  double exp2_error = 0.0;
  for (int i = -3000; i <= 3000; ++i) {
    const double x = i * 0.001;
    exp2_error = std::max(exp2_error, std::fabs(
        static_cast<double>(af::FastCutoffExp2(static_cast<float>(x))) /
        std::exp2(x) - 1.0));
  }
  Check(exp2_error < 1e-3,
        "filter: the 4PM cutoff-modulation lookup stays within 0.1% of exp2");

  // Self-oscillation at full resonance: tracks the cutoff value an octave per
  // 24 steps. The SVF sits on the cutoff law; the 4P and SMR4 are pulled off
  // it by their limiters (by a constant amount, under a semitone).
  const double pitch_tolerance[] = { 20.0, 100.0, 100.0 };
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    const af::Card card = static_cast<af::Card>(c);
    bool tracks = true, on_law = true, sounds = true;
    double previous_hz = 0.0;
    for (int cutoff = 96; cutoff <= 168; cutoff += 24) {
      double hz, rms;
      SelfOscillation(card, cutoff, 252, &hz, &rms);
      const double cents = hz > 0.0 ? 1200.0 * std::log2(hz / af::CutoffToHz(card, cutoff)) : 1e9;
      std::printf("  %s cutoff %d: %.1f Hz, %+.1f cents, %.2f V rms\n", names[c], cutoff, hz, cents, rms);
      sounds = sounds && rms > 0.1;
      on_law = on_law && std::fabs(cents) < pitch_tolerance[c];
      if (previous_hz > 0.0) {
        tracks = tracks && std::fabs(1200.0 * std::log2(hz / previous_hz) - 1200.0) < 12.0;
      }
      previous_hz = hz;
    }
    std::snprintf(what, sizeof(what), "filter %s: self-oscillates at full resonance", names[c]);
    Check(sounds, what);
    std::snprintf(what, sizeof(what), "filter %s: self-oscillation tracks an octave per 24 cutoff steps", names[c]);
    Check(tracks, what);
    std::snprintf(what, sizeof(what), "filter %s: self-oscillation pitch within %.0f cents of the cutoff value",
                  names[c], pitch_tolerance[c]);
    Check(on_law, what);
  }

  // In-tune whistle (an addition, off by default): with it on, the 4P and the
  // SMR4 whistle on the cutoff law; the SVF, and any card below the onset of
  // oscillation, is left exactly as it is.
  for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
    const af::Card card = static_cast<af::Card>(c);
    double worst_cents = 0.0;
    bool sounds = true;
    for (int cutoff = 96; cutoff <= 192; cutoff += 48) {
      for (int resonance : { 236, 255 }) {
        double hz, rms;
        SelfOscillation(card, cutoff, resonance, &hz, &rms, true, 4.0);
        const double cents = hz > 0.0 ? 1200.0 * std::log2(hz / af::CutoffToHz(card, cutoff)) : 1e9;
        std::printf("  %s in tune, cutoff %d resonance %d: %+.2f cents, %.2f V rms\n",
                    names[c], cutoff, resonance, cents, rms);
        worst_cents = std::max(worst_cents, std::fabs(cents));
        sounds = sounds && rms > 0.1;
      }
    }
    std::snprintf(what, sizeof(what), "filter %s: with the in-tune whistle on, it whistles within 2 cents of the cutoff", names[c]);
    Check(sounds && worst_cents < 2.0, what);
  }
  {
    double off_hz, on_hz, off_rms, on_rms;
    SelfOscillation(af::CARD_SVF, 120, 252, &off_hz, &off_rms);
    SelfOscillation(af::CARD_SVF, 120, 252, &on_hz, &on_rms, true);
    bool untouched = off_hz == on_hz && off_rms == on_rms;
    for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
      // Resonance 120 is under both onsets and under the fade-in of the switch.
      FilterRun off(static_cast<af::Card>(c), 120, 120), on(static_cast<af::Card>(c), 120, 120);
      on.filter.SetTunedWhistle(true);
      for (int i = 0; i < 20000; ++i) {
        const float in = 1.0f * static_cast<float>(std::sin(2.0 * af::kPi * 300.0 * i / kFilterRate));
        untouched = untouched && off.Step(in) == on.Step(in);
      }
    }
    Check(untouched, "filter: the in-tune whistle leaves the SVF and resonance below the onset alone");
  }

  // Resonance value where each card starts to oscillate (from the schematics:
  // SVF PWM 181, 4P 158, SMR4 211).
  const int onset[] = { 181, 158, 211 };
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    double hz, below, above;
    SelfOscillation(static_cast<af::Card>(c), 120, onset[c] - 16, &hz, &below);
    SelfOscillation(static_cast<af::Card>(c), 120, onset[c] + 16, &hz, &above);
    std::snprintf(what, sizeof(what), "filter %s: quiet below resonance %d, oscillating above",
                  names[c], onset[c]);
    Check(below < 0.01 && above > 0.05, what);
  }

  // Slopes at resonance 0, cutoff value 120 (406 Hz on the SVF).
  const double fc = 406.4;
  Check(Near(FilterGainDb(af::CARD_SVF, 120, fc / 8), 0.0, 0.5)
        && Near(FilterGainDb(af::CARD_SVF, 120, 2 * fc), -14.3, 1.0)
        && Near(FilterGainDb(af::CARD_SVF, 120, 4 * fc), -24.7, 1.5),
        "filter SVF: low-pass falls 12 dB per octave");
  Check(Near(FilterGainDb(af::CARD_SVF, 120, fc, 1), -6.4, 1.0)
        && FilterGainDb(af::CARD_SVF, 120, fc / 8, 1) < -15.0
        && FilterGainDb(af::CARD_SVF, 120, fc * 8, 1) < -15.0,
        "filter SVF: band-pass peaks at the cutoff");
  Check(Near(FilterGainDb(af::CARD_SVF, 120, 8 * fc, 2), 0.0, 0.5)
        && Near(FilterGainDb(af::CARD_SVF, 120, fc / 4, 2), -24.7, 1.5),
        "filter SVF: high-pass rises 12 dB per octave");
  {
    FilterRun lp(af::CARD_SVF, 120, 100, 0), code3(af::CARD_SVF, 120, 100, 3);
    bool same = true;
    for (int i = 0; i < 4000; ++i) {
      const float x = (i / 90) & 1 ? 1.0f : -1.0f;
      same = same && lp.Step(x) == code3.Step(x);
    }
    Check(same, "filter SVF: mode code 3 plays low-pass (the card has no notch)");
  }
  for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
    const af::Card card = static_cast<af::Card>(c);
    const double card_fc = at_120[c];
    std::snprintf(what, sizeof(what), "filter %s: low-pass falls 24 dB per octave", names[c]);
    Check(Near(FilterGainDb(card, 120, card_fc / 8), 0.0, 0.5)
          && Near(FilterGainDb(card, 120, card_fc), -12.0, 1.0)
          && Near(FilterGainDb(card, 120, 2 * card_fc), -28.0, 1.5)
          && Near(FilterGainDb(card, 120, 4 * card_fc), -49.2, 2.0), what);
  }
  Check(Near(FilterGainDb(af::CARD_SMR4, 120, 4 * at_120[af::CARD_SMR4], 0, true), -24.6, 1.5),
        "filter SMR4: the 2-pole jumper gives 12 dB per octave");

  // VCA law. SVF: the firmware table through the V2164 cell gives
  // (9e-5 + 0.99 level)^1.154, a little under linear. 4P and SMR4: linear.
  {
    const float half = 128.0f / 255.0f;
    const double svf = SineThrough(af::CARD_SVF, 255, 0, 200.0, 0.1f, half).gain
                       / SineThrough(af::CARD_SVF, 255, 0, 200.0, 0.1f).gain;
    std::snprintf(what, sizeof(what), "filter SVF: VCA at half level gives 0.45 of full (%.3f)", svf);
    Check(Near(svf, 0.4515, 0.01), what);
    Check(SineThrough(af::CARD_SVF, 255, 0, 200.0, 1.0f, 0.0f).peak == 0.0,
          "filter SVF: VCA at level 0 is shut completely");
    for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
      const af::Card card = static_cast<af::Card>(c);
      const double ratio = SineThrough(card, 255, 0, 200.0, 0.1f, half).gain
                           / SineThrough(card, 255, 0, 200.0, 0.1f).gain;
      std::snprintf(what, sizeof(what), "filter %s: VCA is linear in the level (%.3f at half)", names[c], ratio);
      Check(Near(ratio, 0.502, 0.005), what);
    }
  }

  // Output stage of the 4P and SMR4: the LM13700 VCA rounds a full-level
  // signal, gain * S * tanh(2.04 V / S) with S = 3.70 V and 2.415 V.
  {
    const double expected[] = { 0.0, 1.16 * 3.70 * std::tanh(2.04 / 3.70), 1.185 * 2.415 * std::tanh(2.04 / 2.415) };
    for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
      const double peak = SineThrough(static_cast<af::Card>(c), 255, 0, 100.0, af::kDacVolts).peak;
      std::snprintf(what, sizeof(what), "filter %s: full-level sine peaks at %.2f V after the VCA (%.3f)",
                    names[c], expected[c], peak);
      Check(Near(peak, expected[c], 0.03), what);
    }
  }

  // Loudness feedforward of the 4P and SMR4 is AC coupled (33 Hz and 71 Hz):
  // with the loop gain at 3 the passband is (1 + ff * 3) / 4 of the input
  // well above the corner and 1 / 4 well below it.
  {
    const int resonance[] = { 0, 118, 158 };          // loop gain 3
    const double expected[] = { 0.0, 1.58, 1.68 };    // gain at 500 Hz over 8 Hz
    for (int c = af::CARD_4P; c <= af::CARD_SMR4; ++c) {
      const af::Card card = static_cast<af::Card>(c);
      // The two 4.7 uF couplings (1.03 Hz, 3.39 Hz) also take some 8 Hz away.
      const double fc = c == af::CARD_SMR4 ? 3.386 : 1.026;
      const double coupling = 64.0 / (64.0 + fc * fc);
      const double ratio = coupling * SineThrough(card, 200, resonance[c], 500.0, 0.02f).gain
                           / SineThrough(card, 200, resonance[c], 8.0, 0.02f).gain;
      std::snprintf(what, sizeof(what), "filter %s: loudness compensation fades out in the low bass (%.2f)",
                    names[c], ratio);
      Check(Near(ratio, expected[c], 0.15), what);
    }
  }

  // Coupling capacitors: 4.7 uF at the input and before the VCA (corners
  // 1.03 Hz on the SVF and 4P, 3.39 Hz on the SMR4). A held 1 V step passes
  // at first and has died away three seconds later.
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    FilterRun run(static_cast<af::Card>(c), 200, 0);
    double early = 0.0, late = 0.0;
    const int n = static_cast<int>(kFilterRate * 3.0);
    for (int i = 0; i < n; ++i) {
      const double y = std::fabs(run.Step(1.0f));
      if (i == static_cast<int>(kFilterRate * 0.005)) early = y;
      if (i == n - 1) late = y;
    }
    std::snprintf(what, sizeof(what), "filter %s: DC is blocked by the coupling capacitors (%.3f V, then %.5f V)",
                  names[c], early, late);
    Check(early > 0.5 && late < 0.002, what);
  }

  // Output op-amp's 100 pF feedback capacitor: the SVF's 47k gives 33.9 kHz,
  // which is 1.3 dB down at 20 kHz. The rest of the open high-pass loss there
  // is the converter hold and the decimator, not the SVF core: Process() holds
  // its input over the core samples (in the engine that continues the DAC's
  // 39.2 kHz hold, as on the card), and this test feeds it at 78.4 kHz, so it
  // sees a 78.4 kHz hold, sinc(20 / 78.4) = -0.95 dB; the decimator is about -0.2 dB.
  {
    const double drop = FilterGainDb(af::CARD_SVF, 0, 20000.0, 2) - FilterGainDb(af::CARD_SVF, 0, 1000.0, 2);
    const double x = af::kPi * 20000.0 / kFilterRate;
    const double hold = 20.0 * std::log10(std::sin(x) / x);
    const double pole = -10.0 * std::log10(1.0 + std::pow(20000.0 / 33863.0, 2.0));
    const double decimator = -10.0 * std::log10(1.0 + std::pow(20000.0 / 24000.0, 16.0));
    std::snprintf(what, sizeof(what),
                  "filter SVF: open high-pass at 20 kHz is %.2f dB = hold %.2f + output pole %.2f + decimator %.2f",
                  drop, hold, pole, decimator);
    Check(Near(drop, hold + pole + decimator, 0.2), what);  // decimator: 8th-order Butterworth estimate
  }

  // Nothing blows up at the corners, with every 4-Pole Mission mode and
  // flavour, driven by a full-level square.
  bool bounded = true;
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    const int mixes = c == af::CARD_4P ? af::PM_COUNT : 1;
    const int flavours = c == af::CARD_4P ? af::FLAVOUR_COUNT : 1;
    for (int mix = 0; mix < mixes; ++mix) {
      for (int flavour = 0; flavour < flavours; ++flavour) {
        for (int corner = 0; corner < 4; ++corner) {
          FilterRun run(static_cast<af::Card>(c), corner & 1 ? 255 : 0, corner & 2 ? 255 : 0, corner);
          run.filter.SetExtras(true, static_cast<af::PoleMixMode>(mix), static_cast<af::Flavour>(flavour));
          for (int i = 0; i < 12000; ++i) {
            const float y = run.Step((i / 390) & 1 ? af::kDacVolts : -af::kDacVolts);
            bounded = bounded && std::isfinite(y) && std::fabs(y) < 12.0f;
          }
        }
      }
    }
  }
  Check(bounded, "filter: finite and bounded at the corners on every card, mode and flavour");

  // The whole analog stage: level through an open filter, silence with the
  // VCA closed.
  for (int c = 0; c < af::CARD_COUNT; ++c) {
    AnalogVoice analog;
    analog.SetCard(c);
    analog.Init(kFilterRate, 2);
    uint8_t samples[40];
    std::vector<float> open, closed;
    for (int block = 0; block < 600; ++block) {
      for (int i = 0; i < 40; ++i) {
        samples[i] = ((block * 40 + i) / 98) & 1 ? 192 : 64;   // 200 Hz square
      }
      float out[80] = { 0.0f };
      const bool is_open = block < 200;
      analog.Process(samples, 40, 255, 0, 0, is_open ? 255 : 0, 1, out);
      if (block >= 100 && block < 200) {
        open.insert(open.end(), out, out + 80);
      } else if (block >= 500) {   // long after the VCA has closed
        closed.insert(closed.end(), out, out + 80);
      }
    }
    const Stats open_stats = Measure(open), closed_stats = Measure(closed);
    // Half scale, times the card's gain with the VCA open (SVF 0.99; the 4P
    // and SMR4 are 13 and 12 percent louder than the SVF at this level).
    const double level[] = { 0.494, 0.566, 0.560 };
    std::snprintf(what, sizeof(what), "analog %s: half-scale square comes out at %.3f of full scale (%.3f rms)",
                  names[c], level[c], open_stats.rms);
    Check(analog.card() == c && open_stats.finite && Near(open_stats.rms, level[c], 0.04), what);
    std::snprintf(what, sizeof(what), "analog %s: silent with the VCA closed", names[c]);
    Check(closed_stats.finite && closed_stats.peak < 1e-4, what);
  }
}


// ---- Filter card per voice (Engine) ----------------------------------------

// How far two renders are apart: rms of the difference over the rms of a.
double RelativeDifference(const std::vector<float>& a, const std::vector<float>& b) {
  double difference = 0.0, reference = 0.0;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
    const double d = static_cast<double>(a[i]) - b[i];
    difference += d * d;
    reference += static_cast<double>(a[i]) * a[i];
  }
  if (reference <= 0.0) return difference > 0.0 ? 1.0 : 0.0;
  return std::sqrt(difference / reference);
}

// One held note through a half-open, resonant filter on a fresh engine. The
// noise generator is reseeded so two renders can be compared sample by sample.
template <typename Setup>
std::vector<float> RenderCards(Setup setup, int* sounding_voice = nullptr) {
  const double rate = 48000.0;
  avrlib::Random::Seed(0x21);
  Engine engine;
  engine.Init(rate);
  engine.SetAdditions(ambika::plugin::kLegacyExtras);
  ambika::Patch patch = engine.part(0).patch();
  patch.filter[0].mode = ambika::FILTER_MODE_LP;
  patch.filter[0].cutoff = 70;
  patch.filter[0].resonance = 40;
  engine.part(0).SetPatch(patch);
  setup(engine);
  engine.NoteOn(0, 48, 110);
  std::vector<float> out = Render(engine, rate, 0.3);
  if (sounding_voice) {
    *sounding_voice = -1;
    for (int v = 0; v < ambika::plugin::kNumVoices; ++v) {
      if (engine.voice_level(v) > 0) *sounding_voice = v;
    }
  }
  return out;
}

void TestVoiceCards() {
  const int voices = ambika::plugin::kNumVoices;
  const auto all = [voices](int card, bool two_pole) {
    return [=](Engine& engine) {
      for (int v = 0; v < voices; ++v) {
        engine.SetVoiceCard(static_cast<uint8_t>(v), static_cast<uint8_t>(card), two_pole);
      }
    };
  };
  const auto extras = [voices](int pole_mix, int flavour) {
    return [=](Engine& engine) {
      for (int v = 0; v < voices; ++v) {
        engine.SetVoiceCard(static_cast<uint8_t>(v), af::CARD_4P, false);
        engine.SetVoiceFourPoleExtras(static_cast<uint8_t>(v), static_cast<uint8_t>(pole_mix),
                                      static_cast<uint8_t>(flavour));
      }
    };
  };

  {
    Engine engine;
    engine.Init(48000.0);
    bool svf = true;
    for (int v = 0; v < voices; ++v) {
      svf = svf && engine.voice_card(static_cast<uint8_t>(v)) == af::CARD_SVF
            && !engine.voice_two_pole(static_cast<uint8_t>(v));
    }
    Check(svf, "cards: every voice starts with the SVF card");
    engine.SetVoiceCard(2, 9, false);
    engine.SetVoiceCard(9, af::CARD_4P, false);
    engine.SetVoiceFourPoleExtras(2, 200, 200);
    engine.SetVoiceFourPoleExtras(9, 1, 1);
    Check(engine.voice_card(2) == af::CARD_SVF && engine.voice_card(9) == af::CARD_SVF,
          "cards: an unknown card or voice number is refused");
  }

  // The four settings of the card choice sound different.
  int sounding = -1;
  const std::vector<float> svf = RenderCards([](Engine&) {}, &sounding);
  const std::vector<float> again = RenderCards(all(af::CARD_SVF, false));
  const std::vector<float> four_pole = RenderCards(all(af::CARD_4P, false));
  const std::vector<float> smr4 = RenderCards(all(af::CARD_SMR4, false));
  const std::vector<float> smr4_two_pole = RenderCards(all(af::CARD_SMR4, true));
  Check(sounding >= 0 && RelativeDifference(svf, again) < 1e-6,
        "cards: (two renders of the same setup match)");
  const std::vector<float>* renders[] = { &svf, &four_pole, &smr4, &smr4_two_pole };
  bool sound = true, differ = true;
  for (int a = 0; a < 4; ++a) {
    const Stats stats = Measure(*renders[a]);
    sound = sound && stats.finite && stats.rms > 0.01 && stats.peak < 4.0;
    for (int b = a + 1; b < 4; ++b) {
      const double d = RelativeDifference(*renders[a], *renders[b]);
      if (d < 0.02) {
        differ = false;
        std::printf("      cards %d and %d differ by only %g\n", a, b, d);
      }
    }
  }
  Check(sound, "cards: SVF, 4P, SMR4 and SMR4 2-pole all play, finite and bounded");
  Check(differ, "cards: SVF, 4P, SMR4 and SMR4 2-pole each sound different");

  // The card belongs to one voice: changing another voice's card changes
  // nothing, changing the sounding voice's card is the whole change.
  const int other = sounding == 0 ? 1 : 0;
  const std::vector<float> other_voice = RenderCards([other](Engine& engine) {
    engine.SetVoiceCard(static_cast<uint8_t>(other), af::CARD_4P, false);
  });
  const std::vector<float> this_voice = RenderCards([sounding](Engine& engine) {
    engine.SetVoiceCard(static_cast<uint8_t>(sounding), af::CARD_4P, false);
  });
  Check(RelativeDifference(svf, other_voice) < 1e-6 && RelativeDifference(four_pole, this_voice) < 1e-6,
        "cards: a card change reaches its own voice only");

  // The cards are the engine's, not the patch's: Init() keeps them.
  {
    Engine engine;
    engine.Init(44100.0);
    engine.SetVoiceCard(0, af::CARD_4P, false);
    engine.SetVoiceCard(1, af::CARD_SMR4, true);
    engine.SetVoiceCard(5, af::CARD_SMR4, false);
    engine.Init(48000.0);
    Check(engine.voice_card(0) == af::CARD_4P && engine.voice_card(1) == af::CARD_SMR4
              && engine.voice_two_pole(1) && engine.voice_card(5) == af::CARD_SMR4
              && !engine.voice_two_pole(5) && engine.voice_card(3) == af::CARD_SVF,
          "cards: a change of sample rate keeps every voice's card");
  }
  const std::vector<float> reinitialised = RenderCards([&](Engine& engine) {
    all(af::CARD_SMR4, true)(engine);
    engine.Init(48000.0);
    ambika::Patch patch = engine.part(0).patch();
    patch.filter[0].mode = ambika::FILTER_MODE_LP;
    patch.filter[0].cutoff = 70;
    patch.filter[0].resonance = 40;
    engine.part(0).SetPatch(patch);
    avrlib::Random::Seed(0x21);
  });
  Check(RelativeDifference(smr4_two_pole, reinitialised) < 1e-6,
        "cards: after a change of sample rate the voices still play their card");

  // 4-Pole Mission modes and flavours: an addition, so heard only with the
  // additions on, and kept while they are off.
  const std::vector<float> hp3 = RenderCards(extras(af::PM_COUNT > 6 ? 6 : 0, 0));
  const std::vector<float> wobbly = RenderCards(extras(0, 2));
  Check(Measure(hp3).finite && RelativeDifference(four_pole, hp3) > 0.05,
        "cards: a 4P pole-mix mode changes the sound");
  Check(Measure(wobbly).finite && RelativeDifference(four_pole, wobbly) > 0.001,
        "cards: a 4P flavour changes the sound");
  bool modes_finite = true;
  for (int mode = 0; mode < af::PM_COUNT; ++mode) {
    for (int flavour = 0; flavour < af::FLAVOUR_COUNT; ++flavour) {
      const Stats stats = Measure(RenderCards(extras(mode, flavour)));
      modes_finite = modes_finite && stats.finite && stats.peak < 8.0;
    }
  }
  Check(modes_finite, "cards: all 15 modes x 4 flavours render finite, bounded audio");
  const auto hardware = [](Engine& engine) { engine.SetAdditions(0u); };
  const std::vector<float> plain_off = RenderCards([&](Engine& engine) {
    all(af::CARD_4P, false)(engine);
    hardware(engine);
  });
  const std::vector<float> extras_off = RenderCards([&](Engine& engine) {
    extras(6, 2)(engine);
    hardware(engine);
  });
  const std::vector<float> extras_set_while_off = RenderCards([&](Engine& engine) {
    hardware(engine);
    extras(6, 2)(engine);
  });
  Check(RelativeDifference(plain_off, extras_off) < 1e-6
            && RelativeDifference(plain_off, extras_set_while_off) < 1e-6,
        "cards: with the additions off a 4P card is the hardware's 4-pole low-pass");
  const std::vector<float> back_on = RenderCards([&](Engine& engine) {
    extras(6, 0)(engine);
    engine.SetAdditions(0u);
    engine.SetAdditions(ambika::plugin::kLegacyExtras);
  });
  Check(RelativeDifference(hp3, back_on) < 1e-6,
        "cards: the 4P mode comes back when the additions are switched on again");

  // In-tune whistle: an addition too, off by default, kept by Init().
  const auto whistling = [voices](int card, bool tuned, bool additions) {
    return [=](Engine& engine) {
      for (int v = 0; v < voices; ++v) {
        engine.SetVoiceCard(static_cast<uint8_t>(v), static_cast<uint8_t>(card), false);
      }
      ambika::Patch patch = engine.part(0).patch();
      patch.filter[0].resonance = 63;
      engine.part(0).SetPatch(patch);
      uint32_t mask = additions ? ambika::plugin::kAllExtras : 0u;
      if (card == af::CARD_4P) {
        mask &= ~(1u << ambika::plugin::kExtraFourPoleModes);
      }
      engine.SetAdditions(mask);
      if (additions) engine.SetTunedWhistle(tuned);
    };
  };
  for (int card = af::CARD_4P; card <= af::CARD_SMR4; ++card) {
    const std::vector<float> circuit = RenderCards(whistling(card, false, true));
    const std::vector<float> tuned = RenderCards(whistling(card, true, true));
    const std::vector<float> circuit_off = RenderCards(whistling(card, false, false));
    const std::vector<float> tuned_off = RenderCards(whistling(card, true, false));
    char what[120];
    std::snprintf(what, sizeof(what), "cards: the in-tune whistle changes a %s card at full resonance",
                  card == af::CARD_4P ? "4P" : "SMR4");
    Check(Measure(tuned).finite && RelativeDifference(circuit, tuned) > 0.05, what);
    std::snprintf(what, sizeof(what), "cards: with the additions off the %s card whistles as the circuit does",
                  card == af::CARD_4P ? "4P" : "SMR4");
    Check(RelativeDifference(circuit_off, tuned_off) < 1e-6, what);
  }
  {
    Engine engine;
    engine.Init(48000.0);
    const bool starts_off = !engine.tuned_whistle();
    engine.SetTunedWhistle(true);
    engine.Init(44100.0);
    Check(starts_off && engine.tuned_whistle(), "cards: the in-tune whistle starts off and survives a change of sample rate");
  }
}

// ---- Internal rate: 2x by default, 4x as the quality setting -----------------

void TestOversampling() {
  const int voices = ambika::plugin::kNumVoices;
  {
    Engine engine;
    engine.Init(48000.0);
    const int latency_2x = engine.latency_samples();
    const bool starts_2x = engine.oversampling() == 2;
    engine.SetOversampling(1);
    const bool low = engine.oversampling() == 2;
    engine.SetOversampling(7);
    const bool high = engine.oversampling() == 4;
    Check(starts_2x && low && high, "oversampling: 2x by default, any other request lands on 2x or 4x");
    std::printf("  latency at 48 kHz: %d samples at 2x, %d at 4x\n", latency_2x, engine.latency_samples());
    Check(std::abs(engine.latency_samples() - latency_2x) <= 1, "oversampling: the latency is the same at 2x and 4x");
    engine.Init(44100.0);
    Check(engine.oversampling() == 4, "oversampling: a change of sample rate keeps the setting");
  }

  // The same note at 2x and 4x: the same sound, in step, on every card.
  const char* names[] = { "SVF", "4P", "SMR4" };
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    const auto setup = [voices, card](int factor) {
      return [=](Engine& engine) {
        for (int v = 0; v < voices; ++v) {
          engine.SetVoiceCard(static_cast<uint8_t>(v), static_cast<uint8_t>(card), false);
        }
        engine.SetOversampling(factor);
      };
    };
    const std::vector<float> at_2x = RenderCards(setup(2));
    const std::vector<float> at_4x = RenderCards(setup(4));
    const Stats a = Measure(at_2x), b = Measure(at_4x);
    const double difference = RelativeDifference(at_2x, at_4x);
    std::printf("  %s: rms %.4f at 2x, %.4f at 4x, difference %.4f\n", names[card], a.rms, b.rms, difference);
    char what[120];
    std::snprintf(what, sizeof(what), "oversampling: a %s card sounds the same at 4x (level within 5 %%, in step)", names[card]);
    Check(b.finite && a.rms > 0.01 && std::fabs(b.rms / a.rms - 1.0) < 0.05 && difference > 1e-6 && difference < 0.3, what);
  }

  // Switching while a note is held: the note, the patch and the cards stay.
  {
    const double rate = 48000.0;
    Engine engine;
    engine.Init(rate);
    ambika::Patch patch = engine.part(0).patch();
    patch.filter[0].cutoff = 70;
    patch.filter[0].resonance = 40;
    engine.part(0).SetPatch(patch);
    engine.SetVoiceCard(0, af::CARD_4P, false);
    engine.SetVoiceCard(1, af::CARD_SMR4, true);
    engine.NoteOn(0, 48, 110);
    const Stats before = Measure(Render(engine, rate, 0.2));
    engine.SetOversampling(4);
    const Stats after = Measure(Render(engine, rate, 0.2));
    engine.SetOversampling(2);
    const Stats back = Measure(Render(engine, rate, 0.2));
    std::printf("  held note: rms %.4f before, %.4f at 4x, %.4f back at 2x\n", before.rms, after.rms, back.rms);
    Check(before.rms > 0.01 && after.finite && after.rms > 0.5 * before.rms,
          "oversampling: a held note keeps sounding through the switch");
    Check(back.finite && back.rms > 0.5 * before.rms, "oversampling: and back to 2x");
    // The voice outputs are a setting too (the sounding voice leaves the main
    // mix with them, so they are set after the note was measured).
    engine.SetDirectOutputs(0x15);
    engine.SetOversampling(4);
    Check(engine.part(0).patch().filter[0].cutoff == 70 && engine.voice_card(0) == af::CARD_4P
              && engine.voice_card(1) == af::CARD_SMR4 && engine.voice_two_pole(1)
              && engine.direct_outputs() == 0x15,
          "oversampling: the switch keeps the patch, the cards and the outputs");
  }
}

void TestPan() {
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);
  engine.SetAdditions(ambika::plugin::kLegacyExtras);
  auto settings = engine.part(0).settings();
  ambika::plugin::SetPartField(&settings, ambika::plugin::PART_PAN, -64);  // Hard left.
  engine.part(0).SetSettings(settings);
  engine.NoteOn(0, 60, 100);
  RenderStereo(engine, rate, 0.1);
  StereoBuffer left = RenderStereo(engine, rate, 0.2);
  Stats l = Measure(left.left), r = Measure(left.right);
  char label[160];
  std::snprintf(label, sizeof(label), "pan: hard left part is silent on the right (L %.3f, R %.5f)",
                l.rms, r.rms);
  Check(l.rms > 0.02 && r.rms < 1e-3, label);

  // Centre: both sides equal.
  ambika::plugin::SetPartField(&settings, ambika::plugin::PART_PAN, 0);
  engine.part(0).SetSettings(settings);
  RenderStereo(engine, rate, 0.1);
  StereoBuffer centre = RenderStereo(engine, rate, 0.2);
  l = Measure(centre.left);
  r = Measure(centre.right);
  Check(std::fabs(l.rms - r.rms) < 0.02 * l.rms, "pan: centred part is equal on both sides");
  engine.AllSoundOff();

  // Modulation: velocity -> pan. A soft note sits left of a loud one.
  auto& part = engine.part(0);
  part.SetPatchValue(ambika::PRM_PATCH_MOD_SOURCE + 0 * 3, ambika::MOD_SRC_VELOCITY);
  part.SetPatchValue(ambika::PRM_PATCH_MOD_DESTINATION + 0 * 3, ambika::plugin::kModDstPan);
  part.SetPatchValue(ambika::PRM_PATCH_MOD_AMOUNT + 0 * 3, 63);
  RenderStereo(engine, rate, 0.3);
  engine.NoteOn(0, 60, 127);
  RenderStereo(engine, rate, 0.1);
  StereoBuffer loud = RenderStereo(engine, rate, 0.2);
  const double loud_balance = Measure(loud.right).rms / std::max(1e-9, Measure(loud.left).rms);
  Check(loud_balance > 2.0, "pan: the mod matrix can route velocity to pan");

  // The pan and the pan modulation are separate EXTRAS.
  using ambika::plugin::kLegacyExtras;
  const auto balance = [rate](uint32_t mask, int part_pan, bool velocity_to_pan) {
    Engine e;
    e.Init(rate);
    e.SetAdditions(mask);
    auto s = e.part(0).settings();
    ambika::plugin::SetPartField(&s, ambika::plugin::PART_PAN, part_pan);
    e.part(0).SetSettings(s);
    if (velocity_to_pan) {
      e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_SOURCE, ambika::MOD_SRC_VELOCITY);
      e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_DESTINATION, ambika::plugin::kModDstPan);
      e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_AMOUNT, 63);
    }
    e.NoteOn(0, 60, 127);
    RenderStereo(e, rate, 0.1);
    StereoBuffer b = RenderStereo(e, rate, 0.2);
    return Measure(b.right).rms / std::max(1e-9, Measure(b.left).rms);
  };
  const uint32_t no_pan = kLegacyExtras & ~(1u << ambika::plugin::kExtraPan);
  const uint32_t no_pan_mod = kLegacyExtras & ~(1u << ambika::plugin::kExtraPanMod);
  Check(std::fabs(balance(no_pan, -64, false) - 1.0) < 0.02, "pan: with the pan EXTRA off a hard-left part is centred");
  Check(balance(no_pan_mod, -64, false) < 1e-2, "pan: the pan EXTRA works without the pan modulation EXTRA");
  Check(std::fabs(balance(no_pan_mod, 0, true) - 1.0) < 0.02, "pan: with the pan modulation EXTRA off velocity does not pan");
  Check(balance(no_pan, 0, true) > 2.0, "pan: the pan modulation EXTRA works without the pan EXTRA");
  Check(std::fabs(balance(0u, -64, true) - 1.0) < 0.02, "pan: with every EXTRA off a voice sits at centre");
}

int ActiveMask(const Engine& engine) {
  int mask = 0;
  for (int i = 0; i < 6; ++i) {
    if (engine.voice_level(i) > 0) mask |= 1 << i;
  }
  return mask;
}

void Play(Engine& engine, uint8_t note) {
  engine.NoteOn(0, note, 100);  // Everything on MIDI channel 1.
  Render(engine, 48000.0, 0.02);
}

void TestVoiceModes() {
  using ambika::plugin::VOICE_MODE_CYCLIC;
  using ambika::plugin::VOICE_MODE_POLY;
  const double rate = 48000.0;
  Engine engine;
  engine.Init(rate);

  // Cards split across parts, notes all on channel 1: cyclic still steps
  // through every card, each with its own part's patch.
  const uint8_t three_parts[6] = { 0, 0, 1, 1, 2, 2 };
  engine.SetVoiceAssignment(three_parts);
  for (uint8_t p = 0; p < 3; ++p) {
    engine.part(p).SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE, 1 + p);
  }
  engine.SetVoiceMode(VOICE_MODE_CYCLIC, 1);
  bool cycles = true;
  for (int n = 0; n < 6; ++n) {
    Play(engine, 60 + n);
    cycles = cycles && ActiveMask(engine) == (1 << (n + 1)) - 1;
  }
  Check(cycles, "cyclic: notes on one channel step through cards 1-6 across three parts");
  Play(engine, 72);  // Seventh note: back to card 1.
  Check(engine.voice_level(0) > 0, "cyclic: the seventh note wraps around to card 1");
  engine.NoteOff(0, 62);  // Third note: card 3 only.
  Render(engine, rate, 1.5);
  Check(ActiveMask(engine) == 0x3b, "cyclic: note-off releases the card that played the note");
  engine.AllSoundOff();
  Render(engine, rate, 0.05);

  // Each card uses its owner's settings: part 2 at half volume.
  auto settings = engine.part(1).settings();
  settings.volume = 60;
  engine.part(1).SetSettings(settings);
  engine.SetVoiceMode(VOICE_MODE_POLY, 1);
  engine.SetVoiceMode(VOICE_MODE_CYCLIC, 1);
  for (int n = 0; n < 4; ++n) Play(engine, 60 + n);
  Render(engine, rate, 0.2);
  Check(engine.voice_level(2) < engine.voice_level(0) * 0.7 && engine.voice_level(3) == engine.voice_level(2),
        "cyclic: each card sounds with its own part's settings");
  engine.AllSoundOff();
  Render(engine, rate, 0.05);

  // Unison across parts: 2 then 3 cards per note.
  engine.SetVoiceMode(VOICE_MODE_POLY, 1);
  engine.SetVoiceMode(VOICE_MODE_CYCLIC, 2);
  Play(engine, 60);
  const int first = ActiveMask(engine);
  Play(engine, 64);
  Check(first == 0x03 && ActiveMask(engine) == 0x0f, "cyclic unison 2: each note plays two cards (1+2, 3+4)");
  engine.AllSoundOff();
  Render(engine, rate, 0.05);
  engine.SetVoiceMode(VOICE_MODE_POLY, 1);
  engine.SetVoiceMode(VOICE_MODE_CYCLIC, 3);
  Play(engine, 60);
  const int stack = ActiveMask(engine);
  Play(engine, 67);
  Check(stack == 0x07 && ActiveMask(engine) == 0x3f, "cyclic unison 3: notes play cards 1-3, then 4-6");
  engine.NoteOff(0, 60);
  engine.NoteOff(0, 67);
  Render(engine, rate, 1.5);
  Check(ActiveMask(engine) == 0, "cyclic unison 3: note-offs release all six cards");

  // Poly: free cards first, the oldest note stolen when all are busy.
  engine.SetVoiceMode(VOICE_MODE_POLY, 1);
  for (int n = 0; n < 6; ++n) Play(engine, 48 + n);
  Check(ActiveMask(engine) == 0x3f, "poly: six notes use six cards");
  engine.NoteOff(0, 50);  // Card 3 becomes free.
  Render(engine, rate, 1.5);
  Play(engine, 70);
  Check(ActiveMask(engine) == 0x3f, "poly: a new note takes the free card");
  Play(engine, 71);  // All busy: steals the oldest (card 1, note 48).
  engine.NoteOff(0, 48);  // Its note-off must not release the stolen card.
  Render(engine, rate, 0.3);
  Check(engine.voice_level(0) > 0, "poly: stealing hands the card to the new note");
  engine.AllSoundOff();
  Render(engine, rate, 0.05);

  // Sustain pedal holds engine-allocated voices.
  engine.SetVoiceMode(VOICE_MODE_CYCLIC, 1);
  engine.ControlChange(0, 64, 127);
  Play(engine, 60);
  engine.NoteOff(0, 60);
  Render(engine, rate, 1.0);
  const bool held = engine.voice_level(0) > 0;
  engine.ControlChange(0, 64, 0);
  Render(engine, rate, 1.5);
  Check(held && ActiveMask(engine) == 0, "cyclic: sustain holds notes until the pedal is released");
}

// Review bug 2 and item 15: no stuck notes in cyclic / poly; sustain per
// part; transport stop releases everything; aftertouch not doubled.
void TestStuckNotes() {
  using namespace ambika::plugin;
  const double rate = 48000.0;
  const uint8_t two_parts[6] = { 0, 0, 0, 1, 1, 1 };
  auto two_channels = [&](Engine& engine, uint8_t mode) {
    engine.Init(rate);
    engine.SetVoiceAssignment(two_parts);
    PartMapping m;
    m.midi_channel = 1;
    engine.SetPartMapping(0, m);
    m.midi_channel = 2;
    engine.SetPartMapping(1, m);
    engine.SetVoiceMode(mode, 1);
  };

  for (uint8_t mode : { VOICE_MODE_CYCLIC, VOICE_MODE_POLY }) {
    const bool cyclic = mode == VOICE_MODE_CYCLIC;
    {
      // Sustain held, then All Notes Off: the pedal still holds the note
      // (firmware Part::AllNotesOff), and lifting it releases it.
      Engine engine;
      engine.Init(rate);
      engine.SetVoiceMode(mode, 1);
      engine.ControlChange(0, 64, 127);
      Play(engine, 60);
      engine.NoteOff(0, 60);
      engine.ControlChange(0, 123, 0);
      Render(engine, rate, 0.5);
      const bool held = AnyGateOpen(engine);
      engine.ControlChange(0, 64, 0);
      Render(engine, rate, 0.1);
      Check(held && !AnyGateOpen(engine),
            cyclic ? "cyclic: sustain + All Notes Off, pedal up releases the note"
                   : "poly: sustain + All Notes Off, pedal up releases the note");
    }
    {
      // Sustain held, then the voice mode changes: nothing keeps sounding.
      Engine engine;
      engine.Init(rate);
      engine.SetVoiceMode(mode, 1);
      engine.ControlChange(0, 64, 127);
      Play(engine, 60);
      engine.NoteOff(0, 60);
      engine.SetVoiceMode(VOICE_MODE_PER_PART, 1);
      Render(engine, rate, 0.1);
      const bool released = !AnyGateOpen(engine);
      // The part's pedal state was cleared too: a new note-off releases.
      Play(engine, 62);
      engine.NoteOff(0, 62);
      Render(engine, rate, 0.1);
      Check(released && !AnyGateOpen(engine),
            cyclic ? "cyclic: sustained note released when the voice mode changes"
                   : "poly: sustained note released when the voice mode changes");
    }
    {
      // All Notes Off on channel 2 leaves channel 1's note tracked.
      Engine engine;
      two_channels(engine, mode);
      Play(engine, 60);
      engine.ControlChange(1, 123, 0);
      engine.NoteOff(0, 60);
      Render(engine, rate, 0.1);
      Check(!AnyGateOpen(engine),
            cyclic ? "cyclic: CC123 on another channel does not orphan held notes"
                   : "poly: CC123 on another channel does not orphan held notes");
    }
    {
      // All Sound Off on channel 2 leaves channel 1's note alone.
      Engine engine;
      two_channels(engine, mode);
      Play(engine, 60);
      engine.NoteOn(1, 64, 100);
      Render(engine, rate, 0.02);
      engine.ControlChange(1, 120, 0);
      Render(engine, rate, 0.02);
      const bool kept = engine.voice(0).gate() && engine.voice_level(3) == 0;
      engine.NoteOff(0, 60);
      Render(engine, rate, 0.1);
      Check(kept && !engine.voice(0).gate(),
            cyclic ? "cyclic: CC120 is per channel"
                   : "poly: CC120 is per channel");
    }
    {
      // The pedal on channel 2 does not hold channel 1's notes.
      Engine engine;
      two_channels(engine, mode);
      engine.ControlChange(1, 64, 127);
      Play(engine, 60);
      engine.NoteOff(0, 60);
      Render(engine, rate, 0.1);
      const bool free1 = !engine.voice(0).gate();
      engine.NoteOn(1, 64, 100);
      Render(engine, rate, 0.02);
      engine.NoteOff(1, 64);
      Render(engine, rate, 0.1);
      const bool held2 = engine.voice(3).gate();
      engine.ControlChange(1, 64, 0);
      Render(engine, rate, 0.1);
      Check(free1 && held2 && !AnyGateOpen(engine),
            cyclic ? "cyclic: sustain belongs to the channel's part"
                   : "poly: sustain belongs to the channel's part");
    }
    {
      // Routing change for part 2 while part 1 holds a note: part 1's
      // note-off still reaches its card.
      Engine engine;
      two_channels(engine, mode);
      Play(engine, 60);
      const uint8_t moved[6] = { 0, 0, 0, 1, 1, kNoPart };
      engine.SetVoiceAssignment(moved);
      engine.NoteOff(0, 60);
      Render(engine, rate, 0.1);
      Check(!AnyGateOpen(engine),
            cyclic ? "cyclic: routing change of another part keeps held notes tracked"
                   : "poly: routing change of another part keeps held notes tracked");
    }
    {
      // Routing change for the part holding the note: it is released.
      Engine engine;
      two_channels(engine, mode);
      Play(engine, 60);
      const uint8_t moved[6] = { 0, 0, 1, 1, 1, 1 };
      engine.SetVoiceAssignment(moved);
      Render(engine, rate, 0.1);
      Check(ActiveMask(engine) == 0,
            cyclic ? "cyclic: routing change of the playing part releases its notes"
                   : "poly: routing change of the playing part releases its notes");
    }
  }

  // Transport stop is All Notes Off, as the firmware's Part::Stop.
  for (uint8_t mode : { VOICE_MODE_PER_PART, VOICE_MODE_POLY }) {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceMode(mode, 1);
    engine.SetTransport(true, 0.0);
    Render(engine, rate, 0.05);
    Play(engine, 60);
    engine.SetTransport(false, 0.1);
    Render(engine, rate, 0.1);
    Check(!AnyGateOpen(engine),
          mode == VOICE_MODE_POLY ? "poly: transport stop releases held keys (firmware Stop)"
                                  : "per part: transport stop releases held keys (firmware Stop)");
  }

  // Aftertouch reaches the voices as received (0..127), as the firmware.
  {
    Engine engine;
    engine.Init(rate);
    Play(engine, 60);
    engine.ChannelPressure(0, 100);
    Render(engine, rate, 0.01);
    const bool channel = engine.voice(0).modulation_source(ambika::MOD_SRC_AFTERTOUCH) == 100;
    engine.PolyPressure(0, 60, 90);
    Render(engine, rate, 0.01);
    const bool poly = engine.voice(0).modulation_source(ambika::MOD_SRC_AFTERTOUCH) == 90;
    engine.SetVoiceMode(VOICE_MODE_POLY, 1);
    Play(engine, 62);
    engine.PolyPressure(0, 62, 80);
    Render(engine, rate, 0.01);
    bool engine_poly = false;
    for (int v = 0; v < kNumVoices; ++v) {
      engine_poly = engine_poly || engine.voice(v).modulation_source(ambika::MOD_SRC_AFTERTOUCH) == 80;
    }
    Check(channel && poly && engine_poly, "aftertouch: not doubled (channel, poly, engine poly)");
  }
}

}  // namespace

// Notes started on the voicecards while rendering: a card counts as
// starting a note when its gate opens, or when it moves to a new pitch with
// its gate open. Rendered in 2 ms chunks.
struct NoteEvent {
  double time;
  int voice;
  int note;
};

std::vector<NoteEvent> RenderNotes(Engine& engine, double rate, double seconds,
                                   std::vector<float>* audio = nullptr) {
  std::vector<NoteEvent> events;
  int last_gate[ambika::plugin::kNumVoices] = { 0 };
  int last_pitch[ambika::plugin::kNumVoices] = { 0 };
  for (int v = 0; v < ambika::plugin::kNumVoices; ++v) {
    last_gate[v] = engine.voice(v).gate();
    last_pitch[v] = engine.voice(v).pitch_target();
  }
  const int chunk = static_cast<int>(rate * 0.002);
  std::vector<float> left(chunk), right(chunk);
  for (double t = 0.0; t < seconds; t += 0.002) {
    engine.Render(left.data(), right.data(), chunk);
    if (audio != nullptr) audio->insert(audio->end(), left.begin(), left.end());
    for (int v = 0; v < ambika::plugin::kNumVoices; ++v) {
      const int gate = engine.voice(v).gate();
      const int pitch = engine.voice(v).pitch_target();
      if (gate && (!last_gate[v] || pitch != last_pitch[v])) {
        events.push_back({ t, v, pitch / 128 });
      }
      last_gate[v] = gate;
      last_pitch[v] = pitch;
    }
  }
  return events;
}

bool AnyGateOpen(const Engine& engine) {
  for (int v = 0; v < ambika::plugin::kNumVoices; ++v) {
    if (engine.voice(v).gate()) return true;
  }
  return false;
}

void TestArpeggiatorAndSequencer() {
  using namespace ambika::plugin;
  const double rate = 48000.0;
  const uint8_t all_part_1[kNumVoices] = { 0, 0, 0, 0, 0, 0 };

  // The arpeggiator in both kinds of voice allocation: the part's own
  // (per part) and the engine's (poly, the plug-in default).
  for (int mode : { VOICE_MODE_PER_PART, VOICE_MODE_POLY }) {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(static_cast<uint8_t>(mode), 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
    settings.arp_direction = ARPEGGIO_DIRECTION_UP;
    settings.arp_octave = 2;
    settings.arp_pattern = 0;   // x.x. x.x. ...: every other step
    settings.arp_divider = 10;  // 1/16
    engine.part(0).SetSettings(settings);
    // Keys pressed in an order other than the arpeggio's.
    engine.NoteOn(0, 67, 100);
    engine.NoteOn(0, 60, 100);
    engine.NoteOn(0, 64, 100);
    const auto events = RenderNotes(engine, rate, 1.95);
    // As the hardware: the first step moves past the first note, so the
    // arpeggio begins on the second one (controller/part.cc ClockArpeggiator).
    const int expected[] = { 64, 67, 72, 76, 79, 60, 64, 67 };
    bool order = events.size() == 8;
    for (size_t i = 0; order && i < 8; ++i) order = events[i].note == expected[i];
    const char* name = mode == VOICE_MODE_POLY ? "poly" : "per part";
    std::printf("      arp (%s): %zu notes:", name, events.size());
    for (const auto& e : events) std::printf(" %d@%.3f", e.note, e.time);
    std::printf("\n");
    Check(order, mode == VOICE_MODE_POLY ? "arp (poly mode): up over 2 octaves from the second note, as the hardware"
                                         : "arp (per part): up over 2 octaves from the second note, as the hardware");
    // One note per eighth (1/16 steps, every other one) at 120 bpm.
    bool spacing = events.size() >= 2;
    for (size_t i = 1; spacing && i < events.size(); ++i) {
      spacing = std::fabs(events[i].time - events[i - 1].time - 0.25) < 0.004;
    }
    Check(spacing, "arp: one note every 1/8 at 120 bpm");

    // Releasing the keys stops it.
    for (int note : { 60, 64, 67 }) engine.NoteOff(0, note);
    const auto after = RenderNotes(engine, rate, 1.0);
    Check(after.empty() && !AnyGateOpen(engine), "arp: stops when the keys are released");
  }

  // Count-in: the host starts before the song (negative position). The
  // sequencers wait for bar 1 instead of running through the pre-roll.
  for (int mode : { VOICE_MODE_PER_PART, VOICE_MODE_POLY }) {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(static_cast<uint8_t>(mode), 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
    settings.arp_pattern = 0;
    settings.arp_divider = 10;
    engine.part(0).SetSettings(settings);
    engine.SetTransport(true, -1.0);  // one beat of count-in = 0.5 s
    engine.NoteOn(0, 60, 100);
    engine.NoteOn(0, 64, 100);
    const auto events = RenderNotes(engine, rate, 1.0);
    const double first = events.empty() ? -1.0 : events[0].time;
    std::printf("      count-in (%s): first note at %.3f s\n",
                mode == VOICE_MODE_POLY ? "poly" : "per part", first);
    Check(first > 0.45 && first < 0.55, mode == VOICE_MODE_POLY
              ? "count-in (poly): the arp starts at the song start, not during the pre-roll"
              : "count-in (per part): the arp starts at the song start, not during the pre-roll");
  }

  // Note pattern, transposed by the key (60 in the pattern = the key).
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(VOICE_MODE_POLY, 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_NOTE;
    settings.sequence_length[2] = 4;
    const uint8_t notes[4] = { 60, 67, 72, 48 };
    const uint8_t gates[4] = { 1, 1, 0, 1 };
    for (int i = 0; i < 4; ++i) {
      settings.pattern_note[i] = notes[i];
      settings.pattern_gate[i] = gates[i];
      settings.pattern_legato[i] = 0;
    }
    engine.part(0).SetSettings(settings);
    engine.NoteOn(0, 62, 100);  // D: the pattern plays a tone up.
    const auto events = RenderNotes(engine, rate, 0.99);
    // Steps every 1/16 (125 ms); step 3 has no gate. 8 steps = two loops.
    const int expected[] = { 62, 69, 50, 62, 69, 50 };
    bool ok = events.size() == 6;
    for (size_t i = 0; ok && i < 6; ++i) ok = events[i].note == expected[i];
    Check(ok, "pattern: steps transposed by the key, rests skipped, loops at its length");
    engine.NoteOff(0, 62);
    RenderNotes(engine, rate, 0.3);
    Check(!AnyGateOpen(engine), "pattern: stops with the key");
  }

  // Lengths up to 32 as the hardware: steps 17-32 of a sequence read the
  // next sequence's memory (Seq 1 -> Seq 2, Seq 2 -> Seq 1), and pattern
  // steps 17-32 read the modulation bytes as note / velocity pairs.
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(VOICE_MODE_POLY, 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_NOTE;
    settings.sequence_length[0] = 32;
    settings.sequence_length[2] = 17;
    for (int i = 0; i < 16; ++i) settings.pattern_gate[i] = 0;
    settings.step_value[0][0] = 0x80 | 64;  // Pattern step 17: gate, note 64.
    settings.step_value[0][1] = 100;        // Its velocity, no legato.
    settings.step_value[1][3] = 77;
    engine.part(0).SetSettings(settings);
    Check(engine.part(0).settings().sequence_length[0] == 32 &&
              engine.part(0).settings().sequence_length[2] == 17,
          "32 steps: lengths above 16 are kept");
    Check(engine.part(0).settings().sequence_value(0, 19) == 77 &&
              engine.part(0).settings().sequence_value(1, 19) == settings.step_value[0][3],
          "32 steps: Seq 1 steps 17-32 read Seq 2, Seq 2 steps 17-32 read Seq 1");
    engine.NoteOn(0, 60, 100);
    const auto events = RenderNotes(engine, rate, 2.1);
    Check(events.size() == 1 && events[0].note == 64 && events[0].time > 1.95,
          "32 steps: pattern step 17 plays the note stored in the Seq 1 bytes");
  }

  // Seq 1 / Seq 2 drive their modulation sources, and follow the host's
  // song position.
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    for (int i = 0; i < kNumSteps; ++i) settings.step_value[0][i] = static_cast<uint8_t>(i * 16);
    engine.part(0).SetSettings(settings);
    // Transport starts at beat 2: 24 ticks = 4 sixteenths in.
    engine.SetTransport(true, 1.0);
    std::vector<float> l(96), r(96);
    engine.Render(l.data(), r.data(), 96);
    Check(engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_1) == 4 * 16,
          "seq 1: starts at the step under the song position");
    // 1/16 (125 ms) later, the next step.
    for (int i = 0; i < 6240 / 96; ++i) engine.Render(l.data(), r.data(), 96);
    Check(engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_1) == 5 * 16,
          "seq 1: advances one step per 1/16");
    // A loop back to the start.
    engine.SetTransport(true, 0.0);
    engine.Render(l.data(), r.data(), 96);
    Check(engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_1) == 0,
          "seq 1: jumps with the song position (loop)");
  }

  // --- decide-engine: CC 121 (reset all controllers) -----------------------
  // Hardware (voicecard/voice.cc Voice::ResetAllControllers) resets only bend,
  // aftertouch, wheel, wheel 2 and expression. Seq 1, Seq 2 and Arp Step keep
  // their values, also in voices the part sets up again afterwards.
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    for (int i = 0; i < kNumSteps; ++i) {
      settings.step_value[0][i] = static_cast<uint8_t>(i * 16);
      settings.step_value[1][i] = static_cast<uint8_t>(255 - i * 16);
    }
    engine.part(0).SetSettings(settings);
    engine.SetTransport(true, 1.0);
    std::vector<float> l(96), r(96);
    engine.Render(l.data(), r.data(), 96);
    engine.SetTransport(false, 1.0);
    engine.Render(l.data(), r.data(), 96);
    const uint8_t seq1 = engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_1);
    const uint8_t seq2 = engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_2);
    const uint8_t arp = engine.voice(0).modulation_source(ambika::MOD_SRC_ARP_STEP);
    engine.ControlChange(0, 1, 100);  // Mod wheel.
    engine.Render(l.data(), r.data(), 96);
    Check(seq1 == 4 * 16 && seq2 == 255 - 4 * 16 &&
              engine.voice(0).modulation_source(ambika::MOD_SRC_WHEEL) != 0,
          "cc 121 setup: seq values and wheel are set");
    engine.ControlChange(0, 121, 0);
    engine.Render(l.data(), r.data(), 96);
    bool kept = true;
    for (int v = 0; v < kNumVoices; ++v) {
      kept &= engine.voice(v).modulation_source(ambika::MOD_SRC_SEQ_1) == seq1 &&
              engine.voice(v).modulation_source(ambika::MOD_SRC_SEQ_2) == seq2 &&
              engine.voice(v).modulation_source(ambika::MOD_SRC_ARP_STEP) == arp &&
              engine.voice(v).modulation_source(ambika::MOD_SRC_WHEEL) == 0 &&
              engine.voice(v).modulation_source(ambika::MOD_SRC_PITCH_BEND) == 128;
    }
    Check(kept, "cc 121: resets wheel and bend, keeps Seq 1, Seq 2 and Arp Step");
    // Move voice 6 away and back: part 1 sets up its voices again from its
    // cached controller values.
    uint8_t moved[kNumVoices] = { 0, 0, 0, 0, 0, 1 };
    engine.SetVoiceAssignment(moved);
    engine.SetVoiceAssignment(all_part_1);
    engine.Render(l.data(), r.data(), 96);
    Check(engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_1) == seq1 &&
              engine.voice(0).modulation_source(ambika::MOD_SRC_SEQ_2) == seq2 &&
              engine.voice(0).modulation_source(ambika::MOD_SRC_WHEEL) == 0,
          "cc 121: voices set up again afterwards keep the sequencer values");
  }
  // --- end decide-engine ----------------------------------------------------

  // A clock-synced LFO takes its place at the song position on a start or
  // jump (firmware Part::Start resets lfo_step_), whatever ran before.
  {
    auto lfo_after_jump = [&](double seconds_before) {
      Engine engine;
      engine.Init(rate);
      engine.SetVoiceAssignment(all_part_1);
      engine.SetTempo(120.0);
      ambika::Patch patch = engine.part(0).patch();
      patch.env_lfo[0].rate = 0;  // synced, 96 ticks per cycle
      engine.part(0).SetPatch(patch);
      engine.SetTransport(true, 0.0);
      RenderNotes(engine, rate, seconds_before);
      engine.SetTransport(true, 0.0);
      RenderNotes(engine, rate, 0.1);
      return engine.voice(0).modulation_source(ambika::MOD_SRC_LFO_1);
    };
    const int a = lfo_after_jump(0.3), b = lfo_after_jump(0.2);
    std::printf("  synced LFO after a jump: %d / %d\n", a, b);
    Check(a == b, "synced LFO: restarts with the song position");
  }

  // Switching the mode while keys are held leaves no stuck notes.
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(VOICE_MODE_POLY, 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
    settings.arp_direction = ARPEGGIO_DIRECTION_CHORD;
    engine.part(0).SetSettings(settings);
    engine.NoteOn(0, 60, 100);
    engine.NoteOn(0, 64, 100);
    RenderNotes(engine, rate, 0.3);
    settings.arp_mode = ARP_SEQUENCER_MODE_STEP;
    engine.part(0).SetSettings(settings);
    engine.NoteOff(0, 60);
    engine.NoteOff(0, 64);
    RenderNotes(engine, rate, 0.2);
    Check(!AnyGateOpen(engine), "arp: no stuck notes after switching it off with keys held");
  }

  // Free-running clock (host stopped), as the hardware's internal clock: the
  // first key after silence starts every part at step 1; a key while the
  // clock runs joins the running grid; the clock stops after more than 4
  // beats with no key held.
  {
    auto arp_engine = [&](Engine& engine) {
      engine.Init(rate);
      ambika::plugin::PartMapping mapping;
      mapping.midi_channel = 1;
      engine.SetPartMapping(0, mapping);
      mapping.midi_channel = 2;
      engine.SetPartMapping(1, mapping);
      const uint8_t split[kNumVoices] = { 0, 0, 0, 1, 1, 1 };
      engine.SetVoiceAssignment(split);
      engine.SetVoiceMode(VOICE_MODE_PER_PART, 1);
      engine.SetTempo(120.0);  // 1/16 = 0.125 s
      for (uint8_t p = 0; p < 2; ++p) {
        PartSettings settings = engine.part(p).settings();
        settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
        settings.arp_direction = ARPEGGIO_DIRECTION_UP;
        settings.arp_octave = 1;
        settings.arp_pattern = 0;
        settings.arp_divider = 10;
        engine.part(p).SetSettings(settings);
      }
    };
    auto first_time = [](const std::vector<NoteEvent>& events, int first_voice) {
      for (const auto& e : events) if (e.voice >= first_voice) return e.time;
      return -1.0;
    };
    {
      Engine engine;
      arp_engine(engine);
      engine.NoteOn(0, 60, 100);
      RenderNotes(engine, rate, 0.3);
      engine.NoteOn(1, 72, 100);  // part 2, 0.3 s into the running clock
      const auto ev = RenderNotes(engine, rate, 0.3);
      const double t = first_time(ev, 3);
      double t1 = -1.0;
      for (const auto& e : ev) if (e.voice < 3) { t1 = e.time; break; }
      std::printf("  free-running: second part's first note after %.3f s (part 1: %.3f s)\n", t, t1);
      // Pattern 0 skips some steps, so compare with part 1's next note
      // rather than the next 1/16 (a part with its own clock gave ~0.01 s).
      Check(t > 0.02 && t1 >= 0.0 && std::fabs(t - t1) < 0.002,
            "free-running: a part joining plays on the running grid");
    }
    {
      Engine engine;
      arp_engine(engine);
      engine.NoteOn(0, 60, 100);
      RenderNotes(engine, rate, 0.2);
      engine.NoteOff(0, 60);
      RenderNotes(engine, rate, 1.0);  // 2 beats idle: still running
      engine.NoteOn(0, 64, 100);
      const double t = first_time(RenderNotes(engine, rate, 0.3), 0);
      std::printf("  free-running: key after 2 idle beats plays after %.3f s\n", t);
      Check(t > 0.04 && t < 0.07, "free-running: a key after a short pause stays on the grid (1.25 s)");
    }
    {
      Engine engine;
      arp_engine(engine);
      engine.NoteOn(0, 60, 100);
      RenderNotes(engine, rate, 0.2);
      engine.NoteOff(0, 60);
      RenderNotes(engine, rate, 2.5);  // 5 beats idle: the clock has stopped
      engine.NoteOn(0, 64, 100);
      const double t = first_time(RenderNotes(engine, rate, 0.3), 0);
      std::printf("  free-running: key after 5 idle beats plays after %.3f s\n", t);
      Check(t >= 0.0 && t < 0.01, "free-running: a key after more than 4 idle beats restarts at once");
    }
    {
      // Clock latch (multi byte 27) at 1 beat: 2 idle beats stop the clock.
      Engine engine;
      arp_engine(engine);
      engine.SetClockGroove(0, 0, 1);
      engine.NoteOn(0, 60, 100);
      RenderNotes(engine, rate, 0.2);
      engine.NoteOff(0, 60);
      RenderNotes(engine, rate, 1.0);
      engine.NoteOn(0, 64, 100);
      const double t = first_time(RenderNotes(engine, rate, 0.3), 0);
      std::printf("  free-running, latch 1: key after 2 idle beats plays after %.3f s\n", t);
      Check(t >= 0.0 && t < 0.01, "clock latch 1: the clock stops after 1 idle beat");
    }
  }

  // Groove (multi bytes 25-26): the internal clock's step durations match the
  // firmware's Multi::ComputeInternalClockOverflowsTable.
  {
    uint16_t d[Engine::kNumStepsInGroovePattern];
    uint16_t base = 0;
    Engine::ComputeTickDurations(120, 0, 127, d, &base);  // swing, full
    std::printf("  groove swing 127 at 120 bpm: base %u, steps %u %u %u %u\n", base, d[0], d[1], d[2], d[3]);
    Check(base == 817 && d[0] == 1018 && d[1] == 1018 && d[2] == 615 && d[3] == 615,
          "groove: swing at 127 matches the firmware table");
    Engine::ComputeTickDurations(100, 2, 64, d, &base);  // push, half
    std::printf("  groove push 64 at 100 bpm: base %u, steps %u %u %u %u\n", base, d[0], d[1], d[2], d[3]);
    Check(base == 980 && d[0] == 919 && d[2] == 1101 && d[3] == 980,
          "groove: push at 64 matches the firmware table");
    Engine::ComputeTickDurations(120, 5, 0, d, &base);
    bool straight = true;
    for (uint16_t x : d) straight = straight && x == base;
    Check(straight, "groove: amount 0 plays straight");
  }

  // Host transport restart with keys held: as the hardware, the arpeggio
  // starts again on the second held note (Start() resets it, the first
  // step moves on before playing).
  {
    Engine engine;
    engine.Init(rate);
    engine.SetVoiceAssignment(all_part_1);
    engine.SetVoiceMode(VOICE_MODE_PER_PART, 1);
    engine.SetTempo(120.0);
    PartSettings settings = engine.part(0).settings();
    settings.arp_mode = ARP_SEQUENCER_MODE_ARPEGGIATOR;
    settings.arp_direction = ARPEGGIO_DIRECTION_UP;
    settings.arp_octave = 1;
    settings.arp_pattern = 0;
    settings.arp_divider = 10;
    engine.part(0).SetSettings(settings);
    engine.NoteOn(0, 60, 100);
    engine.NoteOn(0, 64, 100);
    engine.NoteOn(0, 67, 100);
    RenderNotes(engine, rate, 0.6);
    engine.SetTransport(true, 0.0);
    const auto events = RenderNotes(engine, rate, 0.3);
    Check(!events.empty() && events[0].note == 64,
          "arp: after a transport restart it starts on the second held note (hardware)");
  }
}

void TestYamOscillators() {
  using namespace ambika::plugin;
  // Names: after the stock list, in order, and the stock list unchanged.
  int shape_index = -1;
  for (int i = 0; i < NumParameters(); ++i) {
    if (std::string(GetParameter(i).id) == "osc1_shape") shape_index = i;
  }
  const auto& shape = GetParameter(shape_index);
  const char* expected[] = { "yam_square", "yam_saw", "yam_triangle", "yam_qpwm",
                             "yam_fmfb", "yam_csaw", "yam_vowel2" };
  bool names = shape.max_value == kNumWaveforms - 1 &&
               std::string(shape.choices[ambika::WAVEFORM_LAST - 1]) == "wavquence" &&
               std::string(shape.choices[ambika::WAVEFORM_SAW]) == "saw";
  for (int i = 0; i < YAM_LAST; ++i) {
    names = names && std::string(shape.choices[kFirstYamWaveform + i]) == expected[i];
  }
  Check(names, "yam: the seven YAM waveforms follow the stock list, in order");

  const double rate = 48000.0;
  bool all_sound = true;
  for (int yam = 0; yam < YAM_LAST; ++yam) {
    for (int parameter : { 0, 64, 127 }) {
      Engine engine;
      engine.Init(rate);
      engine.SetAdditions(ambika::plugin::kLegacyExtras);
      auto& part = engine.part(0);
      part.SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE, kFirstYamWaveform + yam);
      part.SetPatchValue(ambika::PRM_PATCH_OSC1_PWM, parameter);
      part.SetPatchValue(ambika::PRM_PATCH_MIX_BALANCE, 0);  // Osc 1 only.
      part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF, 127);
      engine.NoteOn(0, 57, 110);
      Stats stats = Measure(Render(engine, rate, 0.1));
      if (!(stats.finite && stats.rms > 0.01 && stats.peak < 1.5)) {
        std::printf("  %s, parameter %d: rms %.4f peak %.3f\n", expected[yam], parameter,
                    stats.rms, stats.peak);
        all_sound = false;
      }
    }
  }
  Check(all_sound, "yam: every YAM waveform sounds at parameter 0, 64 and 127");

  {
    // All seven fallbacks, each oscillator, multiple parameters, including
    // FM range and sub oscillator: compare the entire audio vector to stock.
    const uint8_t expectedStock[] = {ambika::WAVEFORM_SQUARE,ambika::WAVEFORM_SAW,
      ambika::WAVEFORM_TRIANGLE,ambika::WAVEFORM_SQUARE,ambika::WAVEFORM_FM,
      ambika::WAVEFORM_SAW,ambika::WAVEFORM_VOWEL};
    auto render_with = [&](uint8_t shape, int osc, int param, bool yamOn) {
      avrlib::Random::Seed(0x21);
      static Engine engine;
      engine.Init(rate);
      engine.SetAdditions(yamOn ? (1u << kExtraYam) : 0u);
      auto& part = engine.part(0);
      auto patch = part.patch();
      patch.osc[osc].shape = shape;
      patch.osc[osc].parameter = param;
      patch.osc[osc].range = 12;
      patch.mix_balance = osc == 0 ? 0 : 63;
      patch.mix_sub_osc = 16;
      patch.mix_noise = 0;
      patch.filter[0].cutoff = 127;
      part.SetPatch(patch);
      engine.NoteOn(0,57,110);
      auto out = Render(engine,rate,0.1);
      Check(part.patch().osc[osc].shape == shape,"yam: rendering preserves stored selection");
      return out;
    };
    bool identical = true, audible = true;
    for (int yam=0; yam<YAM_LAST; ++yam)
      for (int osc : {0,1})
        for (int param : {0,64,127}) {
          const auto off = render_with(kFirstYamWaveform+yam,osc,param,false);
          const auto stock = render_with(expectedStock[yam],osc,param,false);
          identical &= off == stock;
          audible &= Measure(off).finite && Measure(off).rms > 1e-3;
        }
    Check(identical && audible,"yam: all 42 bypass combinations exactly match audible stock references");
    Check(EffectiveOscillatorShape(255,false)==ambika::WAVEFORM_NONE,"yam: invalid shape remains silent");
    // A live toggle must retain the patch, and remain audible on a held note.
    Engine engine;
    engine.Init(rate);
    engine.SetAdditions(1u << kExtraYam);
    auto& part = engine.part(0);
    part.SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE,kFirstYamWaveform+YAM_SAW);
    part.SetPatchValue(ambika::PRM_PATCH_MIX_BALANCE,0);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,127);
    engine.NoteOn(0,57,110);
    auto on = Measure(Render(engine,rate,0.15));
    engine.SetAdditions(0u);
    auto off = Measure(Render(engine,rate,0.15));
    engine.SetAdditions(1u << kExtraYam);
    auto restored = Measure(Render(engine,rate,0.15));
    Check(on.rms>1e-3 && off.rms>1e-3 && restored.rms>1e-3 &&
          part.patch().osc[0].shape==kFirstYamWaveform+YAM_SAW,
          "yam: held note remains audible through disable and re-enable; choice retained");
  }

  // Pitch: yam_saw on A3 (220 Hz).
  {
    Engine engine;
    engine.Init(rate);
    engine.SetAdditions(ambika::plugin::kLegacyExtras);
    auto& part = engine.part(0);
    part.SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE, kFirstYamWaveform + YAM_SAW);
    part.SetPatchValue(ambika::PRM_PATCH_OSC1_PWM, 0);
    part.SetPatchValue(ambika::PRM_PATCH_MIX_BALANCE, 0);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF, 127);
    engine.NoteOn(0, 57, 110);
    std::vector<float> audio = Render(engine, rate, 0.3);
    std::vector<float> tail(audio.end() - 8192, audio.end());
    const double frequency = rate / EstimatePeriod(tail, 100, 500);
    char label[120];
    std::snprintf(label, sizeof(label), "yam: yam_saw plays in tune (%.1f Hz for A3)", frequency);
    Check(std::fabs(frequency - 220.0) < 6.0, label);
  }

  // yam_fmfb: feedback (parameter above 64) changes the sound.
  {
    double rms[2];
    for (int k = 0; k < 2; ++k) {
      Engine engine;
      engine.Init(rate);
      engine.SetAdditions(ambika::plugin::kLegacyExtras);
      auto& part = engine.part(0);
      part.SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE, kWaveformYamFmFb);
      part.SetPatchValue(ambika::PRM_PATCH_OSC1_PWM, k == 0 ? 60 : 127);
      part.SetPatchValue(ambika::PRM_PATCH_MIX_BALANCE, 0);
      engine.NoteOn(0, 57, 110);
      rms[k] = Measure(Render(engine, rate, 0.1)).rms;
    }
    Check(std::fabs(rms[0] - rms[1]) > 1e-4, "yam: yam_fmfb feedback changes the sound");
  }

  // Previews (the oscillator display) draw a waveform for every YAM shape.
  bool previews = true;
  for (int yam = 0; yam < YAM_LAST; ++yam) {
    uint8_t wave[160];
    RenderOscillatorPreview(kFirstYamWaveform + yam, 32, 0, wave, 160);
    const auto [lo, hi] = std::minmax_element(wave, wave + 160);
    previews = previews && (*hi - *lo) > 32;
  }
  Check(previews, "yam: the oscillator display draws every YAM waveform");

  // Bug 8: the fmfb preview with feedback must differ from a plain sine
  // (the oscillator used to double its member parameter on every call).
  {
    uint8_t fb[160], sine[160];
    RenderOscillatorPreview(kWaveformYamFmFb, 127, 0, fb, 160);
    RenderOscillatorPreview(ambika::WAVEFORM_SINE, 0, 0, sine, 160);
    int diff = 0;
    for (int i = 0; i < 160; ++i) diff = std::max(diff, std::abs(fb[i] - sine[i]));
    Check(diff > 32, "yam: the yam_fmfb preview shows feedback, not a sine");
  }
  // Bug 8, direct: rendering a block must not change the stored feedback
  // amount. Oscillator a renders two blocks; b gets the same parameter again
  // before its second block. Both second blocks must match.
  {
    YamOscillator a{}, b{};
    a.set_parameter(40);
    b.set_parameter(40);
    uint24_t increment;
    increment.integral = 0x0200;
    increment.fractional = 0;
    uint8_t sync_in[64] = { 0 }, sync_out[64], out_a[64], out_b[64];
    a.Render(kWaveformYamFmFb, 60, increment, sync_in, sync_out, out_a);
    b.Render(kWaveformYamFmFb, 60, increment, sync_in, sync_out, out_b);
    b.set_parameter(40);
    a.Render(kWaveformYamFmFb, 60, increment, sync_in, sync_out, out_a);
    b.Render(kWaveformYamFmFb, 60, increment, sync_in, sync_out, out_b);
    Check(std::equal(out_a, out_a + 40, out_b),
          "yam: yam_fmfb keeps its feedback amount from block to block");
  }

  // Bug 1: an increment whose integral part is 0 (very low note, range -36,
  // pitch bend down) must not hang the division loop.
  {
    bool finished = true;
    for (int yam : { YAM_SQUARE, YAM_SAW, YAM_CSAW }) {
      YamOscillator oscillator{};  // Before the fix this hangs (CTest timeout).
      oscillator.set_parameter(64);
      uint24_t increment;
      increment.integral = 0;
      increment.fractional = 3;
      uint8_t sync_in[64] = { 0 }, sync_out[64], out[64];
      oscillator.Render(kFirstYamWaveform + yam, 0, increment, sync_in, sync_out, out);
      finished = finished && sync_out[0] <= 1 && out[0] <= 255;
    }
    Check(finished, "yam: square/saw/csaw render with a zero integral increment (no hang)");
  }
}

void TestDefaultExtras() {
  Engine engine;
  engine.Init(48000.0);
  Check(engine.additions() == 0u, "extras: fresh engine has all extras off");
  engine.SetAdditions(ambika::plugin::kLegacyExtras);
  engine.Init(44100.0);
  Check(engine.additions() == ambika::plugin::kLegacyExtras,
        "extras: rate change preserves selected extras");
  engine.SetAdditions(0u);
  engine.Init(48000.0);
  Check(engine.additions() == 0u, "extras: rate change preserves hardware mode");
  const auto render = [](bool explicit_off, bool reinit) {
    avrlib::Random::Seed(0x21);
    Engine e;
    e.Init(48000.0);
    if (reinit) {
      e.SetAdditions(ambika::plugin::kLegacyExtras);
      e.SetAdditions(0u);
      e.Init(48000.0);
    }
    if (explicit_off) e.SetAdditions(0u);
    auto s = e.part(0).settings();
    ambika::plugin::SetPartField(&s, ambika::plugin::PART_PAN, -64);
    e.part(0).SetSettings(s);
    e.part(0).SetPatchValue(ambika::PRM_PATCH_OSC1_SHAPE, ambika::plugin::kFirstYamWaveform);
    e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_SOURCE, ambika::MOD_SRC_VELOCITY);
    e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_DESTINATION, ambika::plugin::kModDstPan);
    e.part(0).SetPatchValue(ambika::PRM_PATCH_MOD_AMOUNT, 63);
    e.NoteOn(0, 60, 100);
    return RenderStereo(e, 48000.0, 0.2);
  };
  const auto fresh = render(false, false);
  const auto off = render(true, false);
  const auto restarted = render(false, true);
  Check(fresh.left == off.left && fresh.right == off.right &&
        restarted.left == off.left && restarted.right == off.right,
        "extras: fresh and reinitialised audio matches explicit hardware mode");
}

int main() {
  TestDefaultExtras();
  TestArpeggiatorAndSequencer();
  {
    using namespace ambika::plugin;
    // controller/part.cc: 15 exact tick divisions; Multi::Clock only
    // advances parts on received pulses, irrespective of elapsed time.
    const int divisions[] = {96,72,64,48,36,32,24,16,12,8,6,4,3,2,1};
    int checked = 0;
    bool exact = true;
    for (double rate : {44100.,48000.,96000.}) {
      Engine e;
      for (int divider=0; divider<15; ++divider) {
        e.Init(rate);
        auto s = e.part(0).settings();
        s.arp_divider = divider;
        s.sequence_length[0] = 16;
        e.part(0).SetSettings(s);
        e.SetExternalClock(true);
        e.ExternalClockStart();
        exact &= e.part(0).current_step(0) == 0xff;
        for (int tick=0; tick<=divisions[divider]*3; ++tick) {
          e.ExternalClockTick();
          exact &= e.part(0).current_step(0) == tick/divisions[divider];
          ++checked;
        }
        float l[128], r[128];
        for(int j=0;j<100;++j) e.Render(l,r,128);
        exact &= e.part(0).current_step(0) == 3;
        e.ExternalClockStop();
        for(int j=0;j<100;++j)e.ExternalClockTick();
        exact &= e.part(0).current_step(0) == 3;
        e.ExternalClockStart();
        exact &= e.part(0).current_step(0) == 0xff;
        e.ExternalClockTick();
        exact &= e.part(0).current_step(0) == 0;
        e.NoteOn(0,60,100);
        e.ExternalClockStop();
        exact &= !AnyGateOpen(e);
        e.Init(rate);
        exact &= !e.external_clock() && !e.external_running();
      }
    }
    std::printf("External clock: %d pulse checks across 45 rate/division cases\n",checked);
    Check(exact,"external clock: all firmware dividers, pause, stop, restart and reset");
  }
  TestSilenceAndNote(44100.0);
  TestSilenceAndNote(48000.0);
  TestSilenceAndNote(96000.0);
  TestNoteBeforeFirstBlock();
  TestPolyphony();
  TestMonoAndUnison();
  TestRagas();
  TestRagaReleaseAfterChange();
  TestIndependentInstances();
  TestPatchEdits();
  TestMultiPart();
  TestRetiredFilterModels();
  TestMissionPoleMixResponses();
  TestFilterCards();
  TestVoiceCards();
  TestOversampling();
  TestPan();
  TestVoiceModes();
  TestStuckNotes();
  TestYamOscillators();
  {
    // Compare actual voice CV against YAM's integer arithmetic for a grid
    // of pitches, velocities and modulation amounts, and prove stock bypass.
    using namespace ambika;
    using namespace ambika::plugin;
    bool exact = true;
    int cases = 0;
    for (int note : { 24, 48, 64, 84, 108 })
      for (int velocity : { 1, 64, 127, 255 })
        for (int velo : { 0, 31, 63 })
          for (int key : { -63, -31, 0, 31, 63 }) {
            auto patch = DefaultPatch();
            patch.filter[0].cutoff = 64;
            patch.filter_env = 0;
            patch.filter_lfo = 0;
            for (auto& slot : patch.modulation) slot.amount = 0;
            auto* bytes = reinterpret_cast<uint8_t*>(&patch);
            bytes[kPatchYamVelocity] = velo;
            bytes[kPatchYamTracking] = static_cast<uint8_t>(key);
            VoiceCard voice;
            voice.Init();
            voice.set_patch(patch);
            voice.set_yam(false);
            voice.Trigger(note * 128, velocity, 0);
            voice.ProcessBlock();
            const int base = std::clamp(64 * 128 + note * 128 - 8192, 0, 16383);
            exact &= voice.cutoff() == base / 64;
            voice.set_yam(true);
            voice.ProcessBlock();
            const int afterVelo = std::clamp(base + velo * velocity, 0, 16383);
            const int expected = std::clamp(afterVelo + key * (note * 2 - 128), 0, 16383);
            exact &= voice.cutoff() == expected / 64;
            voice.set_yam(false);
            voice.ProcessBlock();
            exact &= voice.cutoff() == base / 64;
            ++cases;
          }
    std::printf("YAM cutoff arithmetic: %d vectors\n", cases);
    Check(exact, "YAM filter CV exactly matches firmware arithmetic and bypass restores stock");
  }
  std::printf("%s (%d failure%s)\n", g_failures ? "FAILED" : "OK",
              g_failures, g_failures == 1 ? "" : "s");
  return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
