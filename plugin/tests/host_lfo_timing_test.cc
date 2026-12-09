// GPL-3.0-or-later. Portable engine, actual voice modulation timing.
#include "engine.h"
#include "host_lfo_timing_cases.h"
#include <memory>

int main() {
  using namespace ambika;
  using namespace ambika::plugin;
  auto engine = std::make_unique<Engine>();
  auto configure = [&](double rate,int mask,const lfo_qa::Divisions& divs,bool smooth) {
    engine->Init(rate);
    Patch patch = engine->part(0).patch();
    for (int i=0;i<3;++i) {
      patch.env_lfo[i].rate = (mask & (1<<i)) ? divs[i] : kNumSyncedLfoRates+24;
      patch.env_lfo[i].shape = LFO_WAVEFORM_RAMP;
      patch.env_lfo[i].retrigger_mode = LFO_SYNC_MODE_FREE;
    }
    engine->part(0).SetPatch(patch);
    engine->part(0).set_smooth_sync_lfos(smooth);
  };
  auto render = [&](double bpm,double ppq,int64_t,bool jump,int n,bool playing) {
    engine->SetTempo(bpm);
    engine->SetTransport(playing,ppq,jump);
    float l[256],r[256];
    engine->Render(l,r,n);
    lfo_qa::Values v{};
    for (int i=0;i<3;++i) v[i]=engine->voice(0).modulation_source(MOD_SRC_LFO_1+i);
    return v;
  };
  return lfo_qa::Run("engine",configure,render) ? 1 : 0;
}
