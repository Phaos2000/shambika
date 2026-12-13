// Differential offline host fixture. Write raw floats plus observable engine state.
#include "engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

using ambika::plugin::Engine;
int main(int argc, char** argv) {
  if (argc != 2) return 1;
  auto* file = std::fopen(argv[1], "wb");
  if (!file) return 2;
  constexpr int sizes[] = {1, 31, 7, 2, 64, 3, 8, 47, 65, 16, 127, 128, 192, 256, 32, 63, 5};
  constexpr int masks[] = {0, 63, 21, 3, 32, 0, 63, 42};
  for (int rate : {44100, 48000, 96000, 192000}) for (int factor : {2,4}) {
    auto engine = std::make_unique<Engine>();
    auto& e = *engine;
    e.Init(rate);
    e.SetOversampling(factor);
    int frames = 0;
    unsigned active = 0, signals = 0;
    for (int b = 0; b < 2200; ++b) {
      if (b == 1601) e.Init(rate);
      if (b == 0 || b == 1601 || b == 1533) {
        for (int i = 0; i < 6; ++i) {
          e.SetVoiceCard(i, 2, false);
          e.NoteOn(0, 48 + 3*i, 107);
        }
      }
      if (b == 309 || b == 904) e.SetOversampling(b == 309 ? 6-factor : factor);
      e.SetTempo(b < 430 ? 133 : 97);
      e.SetTransport(b % 203 < 196, std::fmod(frames * 1.75 / rate, 3.0), b % 203 == 0);
      if (b == 890) e.AllSoundOff();
      if (b < 890 || b > 1601) {
        if (b % 29 == 8) e.SetDirectOutputs(masks[(b / 29) % 8]);
        if (b % 79 == 3) e.SetVoiceCard((b / 79) % 6, (b / 53) % 3, b & 1);
        if (b % 67 == 19) e.SetAdditions((b & 1) ? ~0u : 0u);
        if (b % 31 == 7) e.SetTunedWhistle(b & 1);
        if (b % 43 == 1) e.ControlChange(0, 64, (b & 1) ? 127 : 0);
        if (b % 13 == 0) e.PitchBend(0, (b * 213) & 16383);
        if (b % 17 == 2) e.NoteOff(0, 48 + (b / 17) % 15);
        if (b % 17 == 5) e.NoteOn(0, 48 + (b / 17) % 15, 94);
      }
      float audio[14][256] = {};
      float* buses[12];
      for (int i = 0; i < 12; ++i) buses[i] = b % 23 == i ? nullptr : audio[i+2];
      const int n = sizes[(b*7) % 17];
      e.Render(audio[0], audio[1], n, b % 53 == 2 ? nullptr : buses);
      frames += n;
      for (int ch = 0; ch < 14; ++ch) {
        for (int i = 0; i < n; ++i) {
          if (!std::isfinite(audio[ch][i])) return 3;
          if (audio[ch][i] != 0) signals |= 1u << ch;
        }
        if (std::fwrite(audio[ch], sizeof(float), n, file) != size_t(n)) return 4;
      }
      int meta[14] = {e.latency_samples(), e.oversampling()};
      for (int i = 0; i < 6; ++i) {
        meta[2+i] = e.voice_triggers(i);
        meta[8+i] = e.voice_level(i);
        if (meta[8+i]) active |= 1u << i;
      }
      if (std::fwrite(meta, sizeof(meta), 1, file) != 1) return 5;
    }
    std::printf("%d,%d,%d,%u,%u\n", rate, factor, frames, active, signals);
    if (signals != 16383 || active != 63) return 6;
  }
  return std::fclose(file) == 0 ? 0 : 7;
}
