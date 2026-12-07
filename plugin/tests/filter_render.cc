// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

// Renders one note through a chosen filter card to raw mono float32, for
// comparing the card models with recordings. Not a test.
//
//   ambika_filter_render <out.f32> [key=value ...]
//
//   card=0|1|2      SVF, 4P, SMR4 (default 0)
//   4pm=0|1         enable the distinct Shruthi 4PM circuit (default 0)
//   twopole=0|1     the SMR4's 2-pole jumper
//   mode=0..3       filter mode: low-pass, band-pass, high-pass, notch
//   polemix=0..14 flavour=0..3   4P additions (Shruthi 4-Pole Mission)
//   note=36 velocity=100 seconds=4 hold=<seconds the key is held>
//   cutoff=0..127   patch cutoff at the start
//   cutoff_to=...   patch cutoff at the end (straight sweep over the hold)
//   resonance=0..63
//   resonance_to=... patch resonance at the end (straight sweep over the hold)
//   sweep_start=<seconds> the cutoff/resonance sweeps start here (default 0)
//   shape=1 shape2=0 balance=0   oscillator waveforms and mix (1 = sawtooth)
//   sub=0 noise=0   sub oscillator and noise level
//   env=0..63     envelope 2 to cutoff; decay=0..127 sustain=0..127 set envelope 2
//   seq=<steps>     instead of one note, a fixed polyphonic line of that many
//                   steps (D1 to D4 in G), step=<seconds per step>
//   rate=48000
//
// LFO and matrix modulation of the filter are switched off, and the
// envelope too unless env is given, so the cutoff is what the arguments say.
// The firmware's key tracking stays: the cutoff follows the note one to one
// around note 64, so cutoff=100 on note 43 plays as cutoff 79.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "avrlib/random.h"
#include "engine.h"

using ambika::plugin::Engine;

int main(int argc, char** argv) {
  if (argc < 2) {
    std::printf("usage: ambika_filter_render <out.f32> [key=value ...]\n");
    return 1;
  }
  std::map<std::string, double> arg = {
    { "card", 0 }, { "twopole", 0 }, { "mode", 0 }, { "polemix", 0 }, { "flavour", 0 }, { "4pm", 0 },
    { "note", 36 }, { "velocity", 100 }, { "seconds", 4 }, { "hold", -1 },
    { "cutoff", 60 }, { "cutoff_to", -1 }, { "resonance", 0 }, { "resonance_to", -1 },
    { "sweep_start", 0 },
    { "shape", 1 }, { "shape2", 0 }, { "balance", 0 }, { "sub", 0 }, { "noise", 0 },
    { "env", 0 }, { "decay", 40 }, { "sustain", 0 }, { "seq", 0 }, { "step", 0.153 },
    { "rate", 48000 },
  };
  for (int i = 2; i < argc; ++i) {
    const char* equals = std::strchr(argv[i], '=');
    const std::string key = equals ? std::string(static_cast<const char*>(argv[i]), equals) : std::string(argv[i]);
    if (!equals || !arg.count(key)) {
      std::printf("unknown argument: %s\n", argv[i]);
      return 1;
    }
    arg[key] = std::atof(equals + 1);
  }
  const auto byte = [&arg](const char* key) { return static_cast<uint8_t>(arg[key]); };
  const double rate = arg["rate"], seconds = arg["seconds"];
  const double hold = arg["hold"] < 0.0 ? seconds : arg["hold"];
  const double cutoff_from = arg["cutoff"];
  const double cutoff_to = arg["cutoff_to"] < 0.0 ? cutoff_from : arg["cutoff_to"];
  const double resonance_from = arg["resonance"];
  const double resonance_to = arg["resonance_to"] < 0.0 ? resonance_from : arg["resonance_to"];
  const size_t sweep_start = static_cast<size_t>(rate * arg["sweep_start"]);

  avrlib::Random::Seed(0x21);
  Engine engine;
  engine.Init(rate);
  for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) {
    engine.SetVoiceCard(v, byte("card"), arg["twopole"] != 0.0);
    engine.SetVoiceFourPoleExtras(v, byte("polemix"), byte("flavour"));
  }
  if (arg["4pm"] != 0.0 || arg["polemix"] != 0.0 || arg["flavour"] != 0.0) {
    std::fprintf(stderr, "Shruthi 4PM is no longer supported by this renderer.\n");
    return 2;
  }
  ambika::Patch patch = engine.part(0).patch();
  patch.osc[0].shape = byte("shape");
  patch.osc[1].shape = byte("shape2");
  patch.mix_balance = byte("balance");
  patch.mix_sub_osc = byte("sub");
  patch.mix_noise = byte("noise");
  patch.filter[0].cutoff = static_cast<uint8_t>(cutoff_from);
  patch.filter[0].resonance = byte("resonance");
  patch.filter[0].mode = byte("mode");
  patch.filter_env = static_cast<int8_t>(arg["env"]);
  if (arg["env"] != 0.0) {
    patch.env_lfo[1].attack = 0;
    patch.env_lfo[1].decay = byte("decay");
    patch.env_lfo[1].sustain = byte("sustain");
  }
  patch.filter_lfo = 0;
  for (auto& modulation : patch.modulation) {
    if (modulation.destination == ambika::MOD_DST_FILTER_CUTOFF ||
        modulation.destination == ambika::MOD_DST_FILTER_RESONANCE) {
      modulation.amount = 0;
    }
  }
  engine.part(0).SetPatch(patch);
  const uint8_t cutoff_address =
      static_cast<uint8_t>(reinterpret_cast<const uint8_t*>(&patch.filter[0].cutoff) -
                           reinterpret_cast<const uint8_t*>(&patch));
  const uint8_t resonance_address =
      static_cast<uint8_t>(reinterpret_cast<const uint8_t*>(&patch.filter[0].resonance) -
                           reinterpret_cast<const uint8_t*>(&patch));

  const size_t total = static_cast<size_t>(rate * seconds);
  const size_t held = static_cast<size_t>(rate * hold);
  std::vector<float> out(total), left(256), right(256);
  // The line: a new note every step, each held one to three steps.
  static const uint8_t kLine[] = { 26, 31, 38, 43, 50, 55, 59, 60, 62 };
  const int steps = static_cast<int>(arg["seq"]);
  const size_t step_samples = static_cast<size_t>(rate * arg["step"]);
  struct Held { uint8_t note; int until; };
  std::vector<Held> sounding;
  uint32_t lcg = 12345;
  int next_step = 0;
  if (steps == 0) engine.NoteOn(0, byte("note"), byte("velocity"));
  int last_cutoff = static_cast<int>(cutoff_from);
  int last_resonance = static_cast<int>(resonance_from);
  bool released = false;
  for (size_t i = 0; i < total; i += 256) {
    const size_t n = total - i < 256 ? total - i : 256;
    while (steps > 0 && next_step <= steps && i >= static_cast<size_t>(next_step) * step_samples) {
      for (size_t h = 0; h < sounding.size();) {
        if (sounding[h].until <= next_step) {
          engine.NoteOff(0, sounding[h].note);
          sounding.erase(sounding.begin() + static_cast<std::ptrdiff_t>(h));
        } else {
          ++h;
        }
      }
      if (next_step < steps) {
        lcg = lcg * 1664525u + 1013904223u;
        const uint8_t note = kLine[(lcg >> 16) % sizeof(kLine)];
        lcg = lcg * 1664525u + 1013904223u;
        const int length = 1 + static_cast<int>((lcg >> 16) % 3);
        bool already = false;
        for (const Held& h : sounding) already = already || h.note == note;
        if (!already) {
          engine.NoteOn(0, note, byte("velocity"));
          sounding.push_back({ note, next_step + length });
        }
      }
      ++next_step;
    }
    if (steps == 0 && !released && i >= held) {
      engine.NoteOff(0, byte("note"));
      released = true;
    }
    const size_t span = held > sweep_start ? held - sweep_start : 0;
    const double position = i < sweep_start ? 0.0
        : (span > 0 && i < held ? static_cast<double>(i - sweep_start) / static_cast<double>(span) : 1.0);
    const int cutoff = static_cast<int>(cutoff_from + (cutoff_to - cutoff_from) * position + 0.5);
    if (cutoff != last_cutoff) {
      engine.part(0).SetPatchValue(cutoff_address, static_cast<uint8_t>(cutoff));
      last_cutoff = cutoff;
    }
    const int resonance = static_cast<int>(resonance_from + (resonance_to - resonance_from) * position + 0.5);
    if (resonance != last_resonance) {
      engine.part(0).SetPatchValue(resonance_address, static_cast<uint8_t>(resonance));
      last_resonance = resonance;
    }
    engine.Render(left.data(), right.data(), static_cast<int>(n));
    for (size_t k = 0; k < n; ++k) out[i + k] = 0.5f * (left[k] + right[k]);
  }
  FILE* file = std::fopen(argv[1], "wb");
  if (!file || std::fwrite(out.data(), sizeof(float), out.size(), file) != out.size()) {
    std::printf("cannot write %s\n", argv[1]);
    return 1;
  }
  std::fclose(file);
  std::printf("%zu samples at %g Hz\n", out.size(), rate);
  return 0;
}
