// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "engine.h"
#include "dsp_cpu.h"
#if defined(AMBIKA_HOST_TIMING_TRACE)
#include "host_timing_trace.h"
namespace htt = ambika::host_timing_trace;
#endif

#if defined(AMBIKA_EXPERIMENTAL_THREE_DIRECT_SRC)
#include <bit>
#endif
#include <cmath>
#include <cstring>

namespace ambika {
namespace plugin {

namespace {

// Per-voice level in the mix. Six voices at full level stay below 0 dBFS.
// The constant-power pan law gives 1/sqrt(2) per side at centre; the
// sqrt(2) makes a centred voice as loud as in the earlier mono builds.
const float kVoiceGain = 0.16f * 1.41421356f;
const float kHalfPi = 1.57079633f;

// MIDI channel mode messages.
const uint8_t kAllSoundOff = 120;
const uint8_t kResetAllControllers = 121;
const uint8_t kAllNotesOff = 123;

int OversamplingFactor(int requested) {
  return requested >= Engine::kMaxOversampling ? Engine::kMaxOversampling : Engine::kOversampling;
}

}  // namespace

void Engine::Init(double host_sample_rate) {
  host_sample_rate_ = host_sample_rate;
  controller_rng_ = 0x21;
  for (uint8_t i = 0; i < kNumVoices; ++i) {
    voices_[i].Init();
#if defined(AMBIKA_HOST_TIMING_TRACE)
    voices_[i].set_trace_voice_index(i);
#endif
    // Each voicecard's free-running voice LFO is out of phase with the
    // others on the hardware (separate clocks, booted apart); fixed, spread
    // start phases keep renders repeatable.
    static const uint16_t kVoiceLfoPhase[kNumVoices] = {
        0x0000, 0x5a3c, 0xb1e2, 0x2d87, 0x8f14, 0xe6a9 };
    voices_[i].set_voice_lfo_phase(kVoiceLfoPhase[i]);
    // VoiceCard::Init starts with its own defaults; reapply the engine mask
    // even when the host already agrees with additions_.
    voices_[i].set_pan(extra(kExtraPan));
    voices_[i].set_pan_mod(extra(kExtraPanMod));
    voices_[i].set_yam(extra(kExtraYam));
  }
  resamplers_->Init(oversampling_, host_sample_rate_);
  InitAnalogPath();
  for (uint8_t i = 0; i < kNumParts; ++i) {
    parts_[i].Init(voices_, i, &controller_rng_);
    mappings_[i] = PartMapping();
  }
  uint8_t all_to_part_1[kNumVoices];
  memset(all_to_part_1, 0, sizeof(all_to_part_1));
  memset(voice_parts_, kNoPart, sizeof(voice_parts_));
  voice_mode_ = VOICE_MODE_PER_PART;
  ResetAllocation();
  SetVoiceAssignment(all_to_part_1);

  direct_mask_ = 0;
  for (float& p : pan_) p = 0.5f;
  voice_mode_ = VOICE_MODE_PER_PART;
  unison_ = 1;
  age_counter_ = 0;
  ResetAllocation();
  lfo_refresh_cycle_ = 0;
  song_ticks_ = 0.0;
  host_lfo_ticks_ = 0.0;
  next_tick_ = 0;
#if defined(AMBIKA_HOST_TIMING_TRACE)
  render_control_block_count_ = 0;
#endif
  transport_playing_ = false;
  external_clock_ = false;
  external_running_ = false;
  free_running_ = false;
  idle_ticks_ = 0;
}

void Engine::OversamplingStreams::Init(int factor, double hostRate) {
  const double internalRate = kNativeSampleRate * factor;
  left.Init(internalRate, hostRate, kAudioBlockSize * factor);
  right.InitLike(left);
  for (auto& pair : voices)
    for (auto& channel : pair) channel.InitLike(left);
  hostRate_ = hostRate;
  factor_ = factor;
}

void Engine::InitAnalogPath() {
  const double internal_rate = kNativeSampleRate * oversampling_;
  for (uint8_t i = 0; i < kNumVoices; ++i) {
    analog_[i].Init(internal_rate, oversampling_);
    ApplyVoiceCard(i);
  }
  latency_samples_ = static_cast<int>(std::lround(
      resamplers_->left.latency_in_input_samples() * host_sample_rate_ / internal_rate));
  pan_coefficient_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * internal_rate)));
}

Engine::PreparedOversampling Engine::PrepareOversampling(int factor, double hostSampleRate) {
  if (!std::isfinite(hostSampleRate) || hostSampleRate <= 0.0) return {};
  auto prepared = std::make_unique<OversamplingStreams>();
  prepared->Init(OversamplingFactor(factor), hostSampleRate);
  return prepared;
}

bool Engine::InstallPreparedOversampling(int factor, PreparedOversampling& prepared) {
  factor = OversamplingFactor(factor);
  if (!prepared || prepared->factor_ != factor || prepared->hostRate_ != host_sample_rate_)
    return false;
  if (oversampling_ != factor) {
    resamplers_.swap(prepared);
    oversampling_ = factor;
    InitAnalogPath();
  }
  // A consumed token can only retire storage. Its ring buffers and shared
  // kernel survive until the control thread releases it outside the lock.
  prepared->factor_ = 0;
  return true;
}

void Engine::SetOversampling(int factor) {
  if (OversamplingFactor(factor) == oversampling_) return;
  auto prepared = PrepareOversampling(factor, host_sample_rate_);
  InstallPreparedOversampling(factor, prepared);
}

namespace {
// Firmware resources.cc lut_res_groove_* (stored unsigned, read as int16).
const int16_t kGrooveTables[Engine::kNumGrooveTemplates][Engine::kNumStepsInGroovePattern] = {
  { 127, 127, -127, -127, 127, 127, -127, -127, 127, 127, -127, -127, 127, 127, -127, -127 },
  { 127, -127, 127, -127, 127, -127, 127, -127, 127, -127, 127, -127, 127, -127, 127, -127 },
  { -63, -63, 127, 0, -127, 0, 0, 88, 0, 0, 88, -50, -88, 0, 88, 0 },
  { 19, 44, 93, -4, 32, -53, -90, -127, 117, 32, -102, -53, 105, -53, 93, -53 },
  { 88, -101, 107, -95, 88, -88, 50, -38, 65, -88, 101, -95, 101, -127, 63, -31 },
  { 70, -84, 84, -112, 84, -98, 112, -98, 54, -70, 127, -84, 127, -112, 84, -84 },
};
// Firmware kTempoFactor: 4 * sample rate * 60 / 24 in timer overflows.
const int32_t kTempoFactor = 392156L;
const uint8_t kNumTicksPerStep = 6;
}  // namespace

void Engine::ComputeTickDurations(int bpm, uint8_t groove_template, uint8_t amount,
                                  uint16_t* durations, uint16_t* base) {
  if (bpm < 1) bpm = 1;
  if (groove_template >= kNumGrooveTemplates) groove_template = kNumGrooveTemplates - 1;
  const int32_t rounding = 2 * bpm;
  const int32_t denominator = 4 * bpm;
  const int16_t base_tick_duration = static_cast<int16_t>((kTempoFactor + rounding) / denominator);
  for (uint8_t i = 0; i < kNumStepsInGroovePattern; ++i) {
    int32_t swing_direction = kGrooveTables[groove_template][i];
    swing_direction *= base_tick_duration;
    swing_direction *= amount;
    const int16_t swing = static_cast<int16_t>(swing_direction >> 16);
    durations[i] = static_cast<uint16_t>(base_tick_duration + swing);
  }
  if (base) *base = static_cast<uint16_t>(base_tick_duration);
}

void Engine::SetClockGroove(uint8_t groove_template, uint8_t amount, uint8_t release) {
  groove_template_ = groove_template < kNumGrooveTemplates ? groove_template : kNumGrooveTemplates - 1;
  groove_amount_ = amount > 127 ? 127 : amount;
  clock_release_ = release > 8 ? 8 : release;
}

double Engine::GrooveRate(int64_t tick) const {
  // Firmware Multi::Clock: after tick t the next tick waits the duration of
  // step (t / 6) mod 16.
  uint16_t durations[kNumStepsInGroovePattern];
  uint16_t base = 0;
  ComputeTickDurations(static_cast<int>(std::lround(tempo_bpm_)), groove_template_, groove_amount_,
                       durations, &base);
  const int64_t t = tick < 0 ? 0 : tick;
  const uint16_t duration = durations[(t / kNumTicksPerStep) % kNumStepsInGroovePattern];
  return duration ? static_cast<double>(base) / duration : 1.0;
}

void Engine::SetTransport(bool playing, double ppq_position, bool discontinuity,
                           bool loop_wrap, bool preserve_arpeggiator) {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("transport",
      {playing, transport_playing_, discontinuity, loop_wrap, preserve_arpeggiator,
       static_cast<int64_t>(next_tick_), external_clock_, external_running_},
      {ppq_position, tempo_bpm_, song_ticks_,
       resamplers_->left.input_frames_ahead_of_host(),
       host_sample_rate_, kNativeSampleRate * oversampling_});
#endif
  const bool preserve_arp = loop_wrap || preserve_arpeggiator;
  const double ticks = ppq_position * 24.0;
  if (playing) {
    // Re-anchor at every host callback, not just at transport jumps.
    // Account for native blocks already produced for the SRC, but do not
    // change its latency, buffer contents, or the sequencer clock.
    const double native_offset = resamplers_->left.input_frames_ahead_of_host();
    host_lfo_ticks_ = ticks + native_offset * (tempo_bpm_ * 24.0 / 60.0)
        / (kNativeSampleRate * oversampling_);
  }
  if (playing && !transport_playing_) {
    // Start: the sequencers take their place at the song position.
    free_running_ = false;
    song_ticks_ = ticks;
    next_tick_ = static_cast<int64_t>(std::ceil(ticks - 1e-9));
    for (uint8_t i = 0; i < kNumParts; ++i) {
      parts_[i].Start(static_cast<uint32_t>(next_tick_ < 0 ? 0 : next_tick_),
                      preserve_arp);
    }
  } else if (playing) {
    // A seek restarts all sequencers. A confirmed loop wrap repositions the
    // rhythm grid but preserves any active arpeggio note and melodic phase.
    if (loop_wrap || discontinuity || std::fabs(ticks - song_ticks_) > 1.0) {
      song_ticks_ = ticks;
      next_tick_ = static_cast<int64_t>(std::ceil(ticks - 1e-9));
      for (uint8_t i = 0; i < kNumParts; ++i) {
        parts_[i].Start(static_cast<uint32_t>(next_tick_ < 0 ? 0 : next_tick_),
                        preserve_arp);
      }
    }
  } else if (transport_playing_) {
    // Stop is All Notes Off with the pedal lifted (firmware Multi::Stop).
    ReleaseAllocatedVoices((1 << kNumVoices) - 1);
    for (uint8_t i = 0; i < kNumParts; ++i) {
      parts_[i].Stop();
    }
    ResetAllocation();
    // The free-running clock waits for the next key.
    free_running_ = false;
  }
  transport_playing_ = playing;
}

void Engine::SetExternalClock(bool enabled) {
  if (external_clock_ == enabled) return;
  external_clock_ = enabled;
  external_running_ = false;
  if (enabled && free_running_) {
    // Auto-detection after a key: take over at the first real pulse.
    ExternalClockStart();
  }
  free_running_ = false;
}

void Engine::ExternalClockStart(uint32_t next_tick) {
  if (!external_clock_) return;
  free_running_ = false;
  external_running_ = true;
  idle_ticks_ = 0;
  for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].Start(next_tick);
}

void Engine::ExternalClockStop() {
  if (!external_clock_) return;
  external_running_ = false;
  ReleaseAllocatedVoices((1 << kNumVoices) - 1);
  for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].Stop();
  ResetAllocation();
}

void Engine::ExternalClockTick() {
  if (!external_clock_ || !external_running_) return;
  for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].Clock();
}

void Engine::SetPartMapping(uint8_t part, const PartMapping& mapping) {
  if (part >= kNumParts) {
    return;
  }
  PartMapping clamped = mapping;
  if (clamped.midi_channel > 16) clamped.midi_channel = 16;
  if (clamped.keyrange_low > 127) clamped.keyrange_low = 127;
  if (clamped.keyrange_high > 127) clamped.keyrange_high = 127;
  if (clamped.midi_channel != mappings_[part].midi_channel ||
      clamped.keyrange_low != mappings_[part].keyrange_low ||
      clamped.keyrange_high != mappings_[part].keyrange_high) {
    // Notes held under the old mapping would never get their note-off.
    parts_[part].ReleaseAll();
    if (voice_mode_ != VOICE_MODE_PER_PART) {
      ReleaseAllocatedVoices(PartCards(part));
    }
  }
  mappings_[part] = clamped;
}

void Engine::SetVoiceAssignment(const uint8_t* voice_parts) {
  uint8_t old_masks[kNumParts] = { 0 };
  uint8_t new_masks[kNumParts] = { 0 };
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_parts_[v] < kNumParts) old_masks[voice_parts_[v]] |= 1 << v;
    voice_parts_[v] = voice_parts[v] < kNumParts ? voice_parts[v] : kNoPart;
    if (voice_parts_[v] < kNumParts) new_masks[voice_parts_[v]] |= 1 << v;
  }
  // Parts that lose voices first, so a voice moving between parts is
  // released by its old part before the new part sets it up.
  for (uint8_t p = 0; p < kNumParts; ++p) {
    if (new_masks[p] != old_masks[p] && (old_masks[p] & ~new_masks[p])) {
      parts_[p].AssignVoices(new_masks[p]);
    }
  }
  for (uint8_t p = 0; p < kNumParts; ++p) {
    if (new_masks[p] != old_masks[p] && !(old_masks[p] & ~new_masks[p])) {
      parts_[p].AssignVoices(new_masks[p]);
    }
  }
  // Engine-allocated notes on cards that changed owner are dropped (the
  // parts above silenced them); the other parts keep their notes tracked.
  uint8_t changed = 0;
  for (uint8_t p = 0; p < kNumParts; ++p) {
    if (new_masks[p] != old_masks[p]) changed |= old_masks[p] | new_masks[p];
  }
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_parts_[v] == kNoPart) changed |= 1 << v;
  }
  DropAllocation(changed);
  // Voices nobody owns must not keep sounding.
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_parts_[v] == kNoPart) {
      voices_[v].Kill();
    }
  }
}

void Engine::SetAdditions(uint32_t mask) {
  additions_ = mask & kAllExtras;
  for (auto& voice : voices_) {
    voice.set_pan(extra(kExtraPan));
    voice.set_pan_mod(extra(kExtraPanMod));
    voice.set_yam(extra(kExtraYam));
  }
  for (uint8_t v = 0; v < kNumVoices; ++v) ApplyVoiceCard(v);
}

void Engine::SetTunedWhistle(bool on) {
  const uint32_t bit = 1u << kExtraTunedWhistle;
  SetAdditions(on ? additions_ | bit : additions_ & ~bit);
}

void Engine::SetVoiceCard(uint8_t voice, uint8_t card, bool two_pole) {
  if (voice >= kNumVoices) return;
  voice_card_[voice] = card < ambika_filters::CARD_COUNT ? card : 0;
  voice_two_pole_[voice] = two_pole;
  ApplyVoiceCard(voice);
}

void Engine::ApplyVoiceCard(uint8_t voice) {
  AnalogVoice& analog = analog_[voice];
  analog.SetCard(voice_card_[voice]);
  analog.SetTwoPole(voice_two_pole_[voice]);
  // Only Ambika circuits are supported by the engine. Retired legacy mode
  // and flavour fields must never change the LP4 topology.
  analog.SetTunedWhistle(extra(kExtraTunedWhistle));
  analog.SetLevelMatch(extra(kExtraLevelMatch));
}

void Engine::SetDirectOutputs(uint8_t mask) {
  mask &= (1 << kNumVoices) - 1;
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if ((mask & (1 << v)) && !(direct_mask_ & (1 << v))) {
      // Joins from silence, aligned with the main output.
      resamplers_->voices[v][0].SyncTo(resamplers_->left);
      resamplers_->voices[v][1].SyncTo(resamplers_->left);
    }
  }
  direct_mask_ = mask;
}

void Engine::SetVoiceMode(uint8_t mode, uint8_t unison) {
  if (mode >= VOICE_MODE_LAST) mode = VOICE_MODE_PER_PART;
  if (unison < 1) unison = 1;
  if (unison > kNumVoices) unison = kNumVoices;
  if (mode != voice_mode_) {
    // Notes held under the old scheme would not get their note-off; the
    // pedal is lifted so that sustained ones stop too.
    ReleaseAllocatedVoices((1 << kNumVoices) - 1);
    for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].ReleaseAll();
    ResetAllocation();
  }
  voice_mode_ = mode;
  unison_ = unison;
  for (uint8_t i = 0; i < kNumParts; ++i) {
    parts_[i].set_note_sink(mode == VOICE_MODE_PER_PART ? nullptr : this);
  }
}

void Engine::ResetAllocation() {
  memset(voice_note_, 0xff, sizeof(voice_note_));
  memset(voice_channel_, 0, sizeof(voice_channel_));
  memset(voice_age_, 0, sizeof(voice_age_));
  memset(note_voices_, 0, sizeof(note_voices_));
  sustained_ = 0;
  cyclic_next_ = 0;
}

void Engine::DropAllocation(uint8_t mask) {
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (!(mask & (1 << v))) continue;
    if (voice_note_[v] != 0xff) {
      note_voices_[voice_channel_[v]][voice_note_[v]] &= ~(1 << v);
    }
    voice_note_[v] = 0xff;
    sustained_ &= ~(1 << v);
  }
}

uint8_t Engine::PartCards(uint8_t part) const {
  uint8_t mask = 0;
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_parts_[v] == part) mask |= 1 << v;
  }
  return mask;
}

void Engine::ReleaseAllocatedVoices(uint8_t mask) {
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if ((mask & (1 << v)) && (voice_note_[v] != 0xff || (sustained_ & (1 << v)))) {
      ReleaseAllocatedVoice(v);
    }
  }
}

void Engine::ReleaseAllocatedVoice(uint8_t v) {
  const uint8_t owner = voice_parts_[v];
  if (voice_note_[v] != 0xff) {
    note_voices_[voice_channel_[v]][voice_note_[v]] &= ~(1 << v);
  }
  if (owner < kNumParts) {
    parts_[owner].ReleaseVoice(v);
  }
  voice_note_[v] = 0xff;
  sustained_ &= ~(1 << v);
  voice_age_[v] = ++age_counter_;
}

uint8_t Engine::DirectCards(uint8_t channel, uint8_t note) const {
  uint8_t mask = 0;
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    const uint8_t owner = voice_parts_[v];
    if (owner < kNumParts && mappings_[owner].receive_channel(channel) &&
        mappings_[owner].accept_note(note) && !parts_[owner].sequencing()) {
      mask |= 1 << v;
    }
  }
  return mask;
}

void Engine::ReleaseSlotNote(uint8_t slot, uint8_t note) {
  const uint8_t mask = note_voices_[slot][note];
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (mask & (1 << v)) ReleaseAllocatedVoice(v);
  }
}

bool Engine::KeysHeld() const {
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (parts_[i].num_pressed_keys()) return true;
  }
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_note_[v] != 0xff && voice_channel_[v] < kPartSlot) return true;
  }
  return false;
}

void Engine::PartNoteOn(uint8_t part, uint8_t note, uint8_t velocity) {
  uint8_t allowed = 0;
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_parts_[v] == part) allowed |= 1 << v;
  }
  AllocatedNoteOn(kPartSlot + part, note & 0x7f, velocity, allowed);
}

void Engine::PartNoteOff(uint8_t part, uint8_t note) {
  ReleaseSlotNote(kPartSlot + part, note & 0x7f);
}

void Engine::PartAllNotesOff(uint8_t part) {
  for (uint8_t v = 0; v < kNumVoices; ++v) {
    if (voice_note_[v] != 0xff && voice_channel_[v] == kPartSlot + part) {
      ReleaseAllocatedVoice(v);
    }
  }
}

void Engine::AllocatedNoteOn(uint8_t slot, uint8_t note, uint8_t velocity, uint8_t allowed) {
  // A key pressed again while still sounding: release it first.
  ReleaseSlotNote(slot, note);

  // The allowed voicecards, in cyclic order if needed.
  uint8_t candidates[kNumVoices];
  uint8_t num_candidates = 0;
  for (uint8_t n = 0; n < kNumVoices; ++n) {
    const uint8_t v = voice_mode_ == VOICE_MODE_CYCLIC ? (cyclic_next_ + n) % kNumVoices : n;
    if ((allowed & (1 << v)) && voice_parts_[v] < kNumParts) {
      candidates[num_candidates++] = v;
    }
  }
  if (!num_candidates) {
    return;
  }
  const uint8_t count = unison_ < num_candidates ? unison_ : num_candidates;

  uint8_t chosen[kNumVoices];
  if (voice_mode_ == VOICE_MODE_CYCLIC) {
    // Next cards in order, busy or not (like the hardware's cyclic mode).
    for (uint8_t k = 0; k < count; ++k) chosen[k] = candidates[k];
    cyclic_next_ = (chosen[count - 1] + 1) % kNumVoices;
  } else {
    // Poly: free cards idle longest first, then the oldest busy ones.
    for (uint8_t k = 0; k < count; ++k) {
      int best = -1;
      for (uint8_t c = 0; c < num_candidates; ++c) {
        const uint8_t v = candidates[c];
        bool taken = false;
        for (uint8_t j = 0; j < k; ++j) taken = taken || chosen[j] == v;
        if (taken) continue;
        if (best < 0) { best = v; continue; }
        const bool v_free = voice_note_[v] == 0xff, best_free = voice_note_[best] == 0xff;
        if ((v_free && !best_free) ||
            (v_free == best_free && voice_age_[v] < voice_age_[best])) {
          best = v;
        }
      }
      chosen[k] = static_cast<uint8_t>(best);
    }
  }

  uint8_t mask = 0;
  for (uint8_t k = 0; k < count; ++k) {
    const uint8_t v = chosen[k];
    if (voice_note_[v] != 0xff) {
      // Stolen from another held note.
      note_voices_[voice_channel_[v]][voice_note_[v]] &= ~(1 << v);
    }
    sustained_ &= ~(1 << v);
    parts_[voice_parts_[v]].PlayVoice(v, note, velocity, k);
    voice_note_[v] = note;
    voice_channel_[v] = slot;
    voice_age_[v] = ++age_counter_;
    mask |= 1 << v;
  }
  note_voices_[slot][note] = mask;
}

void Engine::NoteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
  channel &= 0x0f;
  note &= 0x7f;
  if (velocity == 0) {
    NoteOff(channel, note);
    return;
  }
  if (external_clock_ && !external_running_) ExternalClockStart();
  if (!external_clock_ && !transport_playing_ && !free_running_) {
    // Host stopped and the free-running clock idle: as the hardware's
    // internal clock (Multi::NoteOn), the first key starts every part at
    // step 1.
    free_running_ = true;
    idle_ticks_ = 0;
    song_ticks_ = 0.0;
    next_tick_ = 0;
    for (uint8_t i = 0; i < kNumParts; ++i) {
      parts_[i].Start(0);
    }
  }
  if (voice_mode_ != VOICE_MODE_PER_PART) {
    // Arpeggiating parts take the key; the others play it on their cards.
    for (uint8_t i = 0; i < kNumParts; ++i) {
      if (parts_[i].sequencing() && parts_[i].num_voices() &&
          mappings_[i].receive_channel(channel) && mappings_[i].accept_note(note)) {
        parts_[i].NoteOn(note, velocity);
      }
    }
    const uint8_t direct = DirectCards(channel, note);
    if (direct) {
      AllocatedNoteOn(channel, note, velocity, direct);
    }
    return;
  }
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (mappings_[i].receive_channel(channel) && mappings_[i].accept_note(note)) {
      parts_[i].NoteOn(note, velocity);
    }
  }
}

void Engine::NoteOff(uint8_t channel, uint8_t note) {
  channel &= 0x0f;
  note &= 0x7f;
  if (voice_mode_ != VOICE_MODE_PER_PART) {
    const uint8_t mask = note_voices_[channel][note];
    for (uint8_t v = 0; v < kNumVoices; ++v) {
      if (!(mask & (1 << v))) continue;
      const uint8_t owner = voice_parts_[v];
      if (owner < kNumParts && parts_[owner].sustaining()) {
        sustained_ |= 1 << v;  // Released when its part's pedal comes up.
      } else {
        ReleaseAllocatedVoice(v);
      }
    }
    // Every part that may hold the key (its mode may have changed since).
    for (uint8_t i = 0; i < kNumParts; ++i) {
      if (parts_[i].sequencing() && mappings_[i].receive_channel(channel) &&
          mappings_[i].accept_note(note)) {
        parts_[i].NoteOff(note);
      }
    }
    return;
  }
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (mappings_[i].receive_channel(channel) && mappings_[i].accept_note(note)) {
      parts_[i].NoteOff(note);
    }
  }
}

void Engine::ControlChange(uint8_t channel, uint8_t controller, uint8_t value) {
  if (controller == 64 && voice_mode_ != VOICE_MODE_PER_PART) {
    // Sustain pedal, per part as on the hardware: the receiving parts take
    // it (arpeggiating parts hold their keys themselves), then the
    // engine-allocated cards of parts no longer sustaining are released.
    for (uint8_t i = 0; i < kNumParts; ++i) {
      if (mappings_[i].receive_channel(channel)) parts_[i].ControlChange(controller, value);
    }
    for (uint8_t v = 0; v < kNumVoices; ++v) {
      const uint8_t owner = voice_parts_[v];
      if ((sustained_ & (1 << v)) && (owner >= kNumParts || !parts_[owner].sustaining())) {
        ReleaseAllocatedVoice(v);
      }
    }
    return;
  }
  const bool allocated = voice_mode_ != VOICE_MODE_PER_PART;
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (!mappings_[i].receive_channel(channel)) {
      continue;
    }
    switch (controller) {
      case kAllSoundOff:
        parts_[i].AllSoundOff();
        if (allocated) DropAllocation(PartCards(i));
        break;
      case kResetAllControllers:
        parts_[i].ResetAllControllers();
        break;
      case kAllNotesOff:
        // Ignored while the part's pedal is down (firmware Part::AllNotesOff):
        // its cards stay tracked so that lifting the pedal releases them.
        if (allocated && !parts_[i].sustaining()) ReleaseAllocatedVoices(PartCards(i));
        parts_[i].AllNotesOff();
        break;
      default:
        parts_[i].ControlChange(controller, value);
        break;
    }
  }
}

void Engine::PitchBend(uint8_t channel, uint16_t value) {
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (mappings_[i].receive_channel(channel)) parts_[i].PitchBend(value);
  }
}

void Engine::ChannelPressure(uint8_t channel, uint8_t value) {
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (mappings_[i].receive_channel(channel)) parts_[i].Aftertouch(value);
  }
}

void Engine::PolyPressure(uint8_t channel, uint8_t note, uint8_t value) {
  if (voice_mode_ != VOICE_MODE_PER_PART) {
    const uint8_t mask = note_voices_[channel & 0x0f][note & 0x7f];
    for (uint8_t v = 0; v < kNumVoices; ++v) {
      if ((mask & (1 << v)) && voice_parts_[v] < kNumParts) {
        parts_[voice_parts_[v]].VoiceAftertouch(v, value);
      }
    }
    return;
  }
  for (uint8_t i = 0; i < kNumParts; ++i) {
    if (mappings_[i].receive_channel(channel) && mappings_[i].accept_note(note)) {
      parts_[i].Aftertouch(note, value);
    }
  }
}

void Engine::AllNotesOff() {
  ReleaseAllocatedVoices((1 << kNumVoices) - 1);
  for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].ReleaseAll();
  ResetAllocation();
}

void Engine::AllSoundOff() {
  for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].AllSoundOff();
  ResetAllocation();
}

void Engine::RenderControlBlock() {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  const uint64_t traceBlock = render_control_block_count_++;
  const double aheadBefore = resamplers_->left.input_frames_ahead_of_host();
  htt::current.native = static_cast<int64_t>(traceBlock);
#endif
  // Controller side: MIDI clock ticks for synced LFOs, then the part LFOs.
  const double control_rate = kNativeSampleRate / kAudioBlockSize;
  // Ticks due by the start of this block, then advance the clock.
  // With the host stopped the clock runs only while free-running
  // (firmware Multi::Clock with running_ set).
  const bool clocked = !external_clock_ && (transport_playing_ || free_running_);
#if defined(AMBIKA_HOST_TIMING_TRACE)
  const bool traceTickDue = clocked && static_cast<double>(next_tick_) <= song_ticks_;
#endif
  while (clocked && static_cast<double>(next_tick_) <= song_ticks_) {
    // Ticks before the song start (a count-in) do not clock the parts:
    // Start() set them up for tick 0.
#if defined(AMBIKA_HOST_TIMING_TRACE)
    htt::push("musical_tick",
        {static_cast<int64_t>(next_tick_), transport_playing_, free_running_, external_clock_},
        {song_ticks_, tempo_bpm_, aheadBefore});
#endif
    const bool in_song = next_tick_ >= 0;
    ++next_tick_;
    if (!in_song) {
      continue;
    }
    for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].Clock(transport_playing_);
    if (free_running_) {
      // No key held anywhere for more than 4 beats (the hardware's default
      // clock release): the clock stops and the next key restarts it.
      if (KeysHeld()) {
        idle_ticks_ = 0;
      } else if (++idle_ticks_ > static_cast<uint16_t>(clock_release_) * 24) {
        for (uint8_t i = 0; i < kNumParts; ++i) parts_[i].Stop();
        free_running_ = false;
        break;
      }
    }
  }
  double advance = tempo_bpm_ * 24.0 / 60.0 / control_rate;
  if (external_clock_) {
    // External pulses alone advance the sequencers and synced LFO phase.
  } else if (free_running_ && groove_amount_ != 0) {
    // The internal clock swings: each tick lasts as long as its groove step
    // (firmware tick_duration_table_), crossing tick boundaries exactly.
    while (advance > 0.0) {
      const double t = std::floor(song_ticks_);
      const double rate = GrooveRate(static_cast<int64_t>(t));
      const double to_next = (t + 1.0 - song_ticks_) / rate;
      if (advance >= to_next) {
        song_ticks_ = t + 1.0;
        advance -= to_next;
      } else {
        song_ticks_ += advance * rate;
        advance = 0.0;
      }
    }
  } else {
    song_ticks_ += advance;
  }
  ++lfo_refresh_cycle_;
  for (uint8_t i = 0; i < kNumParts; ++i) {
    parts_[i].UpdateLfos(lfo_refresh_cycle_ & 1, transport_playing_, host_lfo_ticks_);
  }
  if (transport_playing_)
    host_lfo_ticks_ += tempo_bpm_ * 24.0 / 60.0 / control_rate;

  // Voicecards, each panned into the stereo mix.
  const int n = kAudioBlockSize * oversampling_;
  memset(block_left_, 0, sizeof(block_left_));
  memset(block_right_, 0, sizeof(block_right_));
  // Generate digital cards in the original order, then batch independent
  // analog paths. Mix/resample in the original order as before.
  AnalogVoice::Block analog_blocks[kNumVoices];
  bool sounding[kNumVoices];
  memset(voice_block_, 0, sizeof(voice_block_));
  for (uint8_t i = 0; i < kNumVoices; ++i) {
    VoiceCard& voice = voices_[i];
    voice.ProcessBlock();
    analog_blocks[i] = {voice.output(), voice.cutoff(), voice.resonance(),
                        voice.filter_mode(), voice.vca(), voice.crush(), voice_block_[i]};
  }
  AnalogVoice::ProcessBatch(analog_, analog_blocks, kNumVoices, kAudioBlockSize, sounding);
  for (uint8_t i = 0; i < kNumVoices; ++i) {
    VoiceCard& voice = voices_[i];
    const bool direct = direct_mask_ & (1 << i);
    float* mix_left = block_left_;
    float* mix_right = block_right_;
    if (direct) {
      mix_left = voice_left_[i];
      mix_right = voice_right_[i];
      memset(mix_left, 0, sizeof(voice_left_[i]));
      memset(mix_right, 0, sizeof(voice_right_[i]));
    }

    // Constant-power pan, smoothed (the pan CV updates once per block).
    // 128 is exactly centre; 0 and 255 are hard left and right. With both
    // pan EXTRAS off the voice card holds it at 128: the hardware's centre.
    const uint8_t pan_cv = voice.pan();
    const float target = pan_cv >= 255 ? 1.0f : static_cast<float>(pan_cv) / 256.0f;
    float pan = pan_[i];
    if (pan == target) {
      // All original per-eight-sample RC updates would add exactly zero.
      // Evaluate the unchanged pan law once, not for every group.
      if (sounding[i]) {
        const float gain_left = std::cos(pan * kHalfPi) * kVoiceGain;
        const float gain_right = std::sin(pan * kHalfPi) * kVoiceGain;
        for (int k = 0; k < n; ++k) {
          mix_left[k] += voice_block_[i][k] * gain_left;
          mix_right[k] += voice_block_[i][k] * gain_right;
        }
      }
    } else {
      for (int s = 0; s < n; s += 8) {
        pan += (pan_coefficient_ * 8.0f) * (target - pan);
        if (pan < 0.0f) pan = 0.0f;
        if (pan > 1.0f) pan = 1.0f;
        // A silent voice adds nothing; only its pan smoothing moves on.
        if (!sounding[i]) continue;
        const float gain_left = std::cos(pan * kHalfPi) * kVoiceGain;
        const float gain_right = std::sin(pan * kHalfPi) * kVoiceGain;
        for (int k = s; k < s + 8 && k < n; ++k) {
          mix_left[k] += voice_block_[i][k] * gain_left;
          mix_right[k] += voice_block_[i][k] * gain_right;
        }
      }
    }
    pan_[i] = pan;
    if (direct) {
      resamplers_->voices[i][0].PushStereo(resamplers_->voices[i][1], mix_left, mix_right, n);
    }
  }
  resamplers_->left.PushStereo(resamplers_->right, block_left_, block_right_, n);
#if defined(AMBIKA_HOST_TIMING_TRACE)
  if (traceTickDue) htt::push("control",
      {static_cast<int64_t>(traceBlock), static_cast<int64_t>(next_tick_),
       transport_playing_, free_running_, external_clock_, oversampling_,
       latency_samples_, direct_mask_},
      {aheadBefore, resamplers_->left.input_frames_ahead_of_host(),
       song_ticks_, tempo_bpm_, host_sample_rate_, kNativeSampleRate,
       kNativeSampleRate / kAudioBlockSize,
       1000.0 * kAudioBlockSize / kNativeSampleRate});
#endif
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
bool Engine::RenderDenseDirect(float* left,float* right,int n,float* const* voice_outputs) {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  const int64_t traceHostStart = htt::current.segment;
#endif
  for(int v=0;v<kNumVoices;++v)
    if(!voice_level(v)||!voice_outputs[2*v]||!voice_outputs[2*v+1]) return false;
  Resampler* ls[kNumVoices+1]={&resamplers_->left},*rs[kNumVoices+1]={&resamplers_->right};
  float* outs[kNumVoices+1]={left},*rights[kNumVoices+1]={right};
  for(int v=0;v<kNumVoices;++v){
    ls[v+1]=&resamplers_->voices[v][0]; rs[v+1]=&resamplers_->voices[v][1];
    outs[v+1]=voice_outputs[2*v]; rights[v+1]=voice_outputs[2*v+1];
  }
  for(int i=0;i<n;++i){
#if defined(AMBIKA_HOST_TIMING_TRACE)
    htt::current.segment = traceHostStart + i;
#endif
    while(!resamplers_->left.CanPop()) RenderControlBlock();
    Resampler::PopStereoGroup(ls,rs,outs,rights,kNumVoices+1,i);
  }
  return true;
}

#if defined(AMBIKA_EXPERIMENTAL_THREE_DIRECT_SRC)
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
bool Engine::RenderThreeDirect(float* left, float* right, int num_samples,
                               float* const* voice_outputs) {
  constexpr int kPairs = 4;
  Resampler* left_resamplers[kPairs] = {&resamplers_->left};
  Resampler* right_resamplers[kPairs] = {&resamplers_->right};
  float* left_outputs[kPairs] = {left};
  float* right_outputs[kPairs] = {right};
  int pair = 1;
  for (int voice = 0; voice < kNumVoices; ++voice) {
    if (!(direct_mask_ & (1u << voice))) continue;
    float* voice_left = voice_outputs[2 * voice];
    float* voice_right = voice_outputs[2 * voice + 1];
    if (!voice_left || !voice_right) return false;
    left_resamplers[pair] = &resamplers_->voices[voice][0];
    right_resamplers[pair] = &resamplers_->voices[voice][1];
    left_outputs[pair] = voice_left;
    right_outputs[pair] = voice_right;
    ++pair;
  }

  // Include silent routes so every routed stream advances with the main mix.
#if defined(AMBIKA_HOST_TIMING_TRACE)
  const int64_t traceHostStart = htt::current.segment;
#endif
  for (int frame = 0; frame < num_samples; ++frame) {
#if defined(AMBIKA_HOST_TIMING_TRACE)
    htt::current.segment = traceHostStart + frame;
#endif
    while (!resamplers_->left.CanPop()) RenderControlBlock();
    Resampler::PopStereoGroup(left_resamplers, right_resamplers, left_outputs,
                              right_outputs, kPairs, frame);
  }
  return true;
}
#endif

void Engine::Render(float* left, float* right, int num_samples,
                    float* const* voice_outputs) {
#if defined(AMBIKA_SRC_TEST_HOOK)
  const bool densePermitted=DspDenseDirectTestEnabled();
#else
  constexpr bool densePermitted=true;
#endif
  if (densePermitted && direct_mask_ == ((1u << kNumVoices) - 1u) && voice_outputs &&
      RenderDenseDirect(left,right,num_samples,voice_outputs)) return;
#if defined(AMBIKA_EXPERIMENTAL_THREE_DIRECT_SRC)
  if (densePermitted && voice_outputs &&
      std::popcount(static_cast<unsigned>(direct_mask_)) == 3 && DspAvx2Enabled() &&
      RenderThreeDirect(left, right, num_samples, voice_outputs)) return;
#endif
#if defined(AMBIKA_HOST_TIMING_TRACE)
  const int64_t traceHostStart = htt::current.segment;
#endif
  for (int i = 0; i < num_samples; ++i) {
#if defined(AMBIKA_HOST_TIMING_TRACE)
    htt::current.segment = traceHostStart + i;
#endif
    while (!resamplers_->left.CanPop()) {
      RenderControlBlock();
    }
    if (!direct_mask_) {
      // Main mix only: pop the outputs already available together. Control
      // blocks still run exactly when the next output needs one.
      i += resamplers_->left.PopStereoRun(resamplers_->right, &left[i], &right[i], num_samples - i) - 1;
      continue;
    }
    resamplers_->left.PopStereo(resamplers_->right, &left[i], &right[i]);
    for (uint8_t v = 0; v < kNumVoices; ++v) {
      if (!(direct_mask_ & (1 << v))) continue;
      // Popped even without a destination, to stay in step with the mix.
      if (voice_outputs && voice_outputs[2 * v] && voice_outputs[2 * v + 1]) {
        resamplers_->voices[v][0].PopStereo(resamplers_->voices[v][1],
            &voice_outputs[2 * v][i], &voice_outputs[2 * v + 1][i]);
      } else {
        resamplers_->voices[v][0].DiscardStereo(resamplers_->voices[v][1]);
      }
    }
  }
}

}  // namespace plugin
}  // namespace ambika
