// Full-band accuracy study: runs one Ambika filter card (the production
// VoiceFilter class) on a held 39.2 kHz DAC signal at any internal rate.
// The production setting is os=2 (78.4 kHz, core 313.6 kHz, decimator);
// a large os (e.g. 64, 2.5 MHz, one solver step, no decimator) is the
// fine-step reference of the same circuit equations.
//
// usage: ambika_full_band_render <in.f32|-> <out.f32> card mode twopole
//        cutoff resonance os steps seconds [tuned]
// in.f32: float32 volts at 39.2 kHz ("-" = silence with a start kick).
// out.f32: float32 volts at 39.2 kHz * os.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "ambika_filters.h"
#include "engine.h"

namespace af = ambika_filters;

int main(int argc, char** argv) {
  if (argc < 11) {
    std::fprintf(stderr, "usage: ambika_full_band_render in out card mode twopole cutoff reso os steps seconds [tuned]\n");
    return 1;
  }
  const double native = ambika::plugin::Engine::kNativeSampleRate;
  const int card = std::atoi(argv[3]);
  const int mode = std::atoi(argv[4]);
  const bool two_pole = std::atoi(argv[5]) != 0;
  const int cutoff = std::atoi(argv[6]);
  const int reso = std::atoi(argv[7]);
  const int os = std::atoi(argv[8]);
  const int steps = std::atoi(argv[9]);
  const double seconds = std::atof(argv[10]);
  const bool tuned = argc > 11 && std::atoi(argv[11]) != 0;

  std::vector<float> input;
  const size_t n_native = static_cast<size_t>(native * seconds);
  if (argv[1][0] == '-' && argv[1][1] == 0) {
    input.assign(n_native, 0.0f);
    for (size_t i = 0; i < 8 && i < n_native; ++i) input[i] = 0.25f;
  } else {
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    input.resize(n_native);
    const size_t got = std::fread(input.data(), sizeof(float), n_native, f);
    std::fclose(f);
    input.resize(got);
  }

  af::VoiceFilter filter;
  filter.Init(native * os, native, steps);
  filter.SetCard(static_cast<af::Card>(card));
  filter.SetTwoPole(two_pole);
  filter.SetTunedWhistle(tuned);
  filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(reso),
                     static_cast<uint8_t>(mode), 1.0f);
  std::vector<float> out;
  out.reserve(input.size() * os);
  // Let the VCA RC open before the signal starts.
  for (int i = 0; i < 39200; ++i) {
    filter.Tick();
    for (int j = 0; j < os; ++j) filter.Process(0.0f);
  }
  for (size_t i = 0; i < input.size(); ++i) {
    filter.Tick();
    for (int j = 0; j < os; ++j) out.push_back(filter.Process(input[i]));
  }
  FILE* f = std::fopen(argv[2], "wb");
  if (!f) { std::fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
  std::fwrite(out.data(), sizeof(float), out.size(), f);
  std::fclose(f);
  return 0;
}
