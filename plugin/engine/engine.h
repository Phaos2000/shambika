// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// The complete synth: a multi of six parts sharing six voicecards, each
// voicecard followed by an analog stage, mixed and resampled to the host rate.
//
// Timing follows the hardware: the voicecards run at 20 MHz / 510
// (~39.2 kHz) and compute one 40-sample block per control period (~1 ms),
// which is also when the controller refreshes the part LFOs.
//
// MIDI routing and voice assignment follow controller/multi.{h,cc}: each part
// listens on one MIDI channel (or all) within a key range, and owns a set of
// voices. A voice belongs to at most one part.
//
// Engine has no JUCE dependency so it can be tested on its own.

#ifndef AMBIKA_PLUGIN_ENGINE_H_
#define AMBIKA_PLUGIN_ENGINE_H_

#include <stdint.h>
#include <memory>

#include "analog.h"
#include "part.h"
#include "resampler.h"
#include "voice_card.h"

namespace ambika {
namespace plugin {

static const uint8_t kNumParts = 6;
static const uint8_t kNoPart = 0xff;

// How notes are given to the six voicecards (plug-in extension).
enum VoiceMode {
  // As on the hardware: every part plays every note on its own voices, with
  // its own Voicing (poly, mono, 2x unison, cyclic). Parts layer.
  VOICE_MODE_PER_PART,
  // Notes step through voicecards 1..6 in order, whatever part each belongs
  // to; each card sounds its own part's patch.
  VOICE_MODE_CYCLIC,
  // Each note takes the free card that has been idle longest, stealing the
  // oldest note when all are busy.
  VOICE_MODE_POLY,
  VOICE_MODE_LAST
};

// The plug-in additions (the EXTRAS page), one bit each in the mask given
// to Engine::SetAdditions. The plug-in's AdditionId uses the same order.
enum ExtraBit : uint8_t {
  kExtraPan,             // part pan setting
  kExtraPanMod,          // pan as a modulation destination
  kExtraVoiceModes,      // cross-card voice modes (caller)
  kExtraUnison,          // cross-card unison (caller)
  kExtraYam,             // YAM oscillator shapes
  kExtraVoiceRouting,    // voice layout switch (caller)
  kExtraOwnOutputs,      // per-voice outputs (caller)
  kExtraOutputGain,      // output gain knob (caller)
  kExtraFourPoleModes,   // Reserved legacy bit; no longer supported
  kExtraTunedWhistle,    // 4P / SMR4 self-oscillation in tune with the cutoff
  kExtraLevelMatch,      // self-oscillation at one level on every card
  kExtraSmoothSyncLfos,  // every clock-synced LFO sweeps (hardware: 2nd+ step per tick)
  kNumExtras
};
static constexpr uint32_t kAllExtras = ((1u << kNumExtras) - 1) & ~(1u << kExtraFourPoleModes);
// New engines start with the hardware features only.
static constexpr uint32_t kDefaultExtras = 0u;
// Historical behaviour, not the default for new instances. Kept for old
// projects and tests explicitly exercising the original enabled extras.
static constexpr uint32_t kLegacyExtras = kAllExtras & ~(1u << kExtraTunedWhistle);

// PartMapping in controller/multi.h (voice allocation is kept separately).
struct PartMapping {
  uint8_t midi_channel = 0;  // 0 = all channels, 1..16
  uint8_t keyrange_low = 0;
  uint8_t keyrange_high = 127;

  bool receive_channel(uint8_t channel) const {  // channel: 0..15
    return !midi_channel || channel + 1 == midi_channel;
  }
  bool accept_note(uint8_t note) const {
    if (keyrange_low <= keyrange_high) {
      return note >= keyrange_low && note <= keyrange_high;
    }
    return note <= keyrange_high || note >= keyrange_low;
  }
};

class Engine : private PartNoteSink {
 public:
  static constexpr double kNativeSampleRate = 20000000.0 / 510.0;
  // Internal rate as a multiple of the native rate: the default, and the
  // highest SetOversampling() accepts.
  static constexpr int kOversampling = 2;
  static constexpr int kMaxOversampling = 4;

  Engine() { }

  // Resets everything: part 1 owns all six voices on all MIDI channels.
  void Init(double host_sample_rate);

  // MIDI input. channel is 0..15.
  void NoteOn(uint8_t channel, uint8_t note, uint8_t velocity);
  void NoteOff(uint8_t channel, uint8_t note);
  void ControlChange(uint8_t channel, uint8_t controller, uint8_t value);
  void PitchBend(uint8_t channel, uint16_t value);
  void ChannelPressure(uint8_t channel, uint8_t value);
  void PolyPressure(uint8_t channel, uint8_t note, uint8_t value);
  void AllNotesOff();
  void AllSoundOff();

  // Multi configuration.
  void SetPartMapping(uint8_t part, const PartMapping& mapping);
  const PartMapping& part_mapping(uint8_t part) const { return mappings_[part]; }
  // voice_parts[v] = part owning voice v, or kNoPart.
  void SetVoiceAssignment(const uint8_t* voice_parts);
  uint8_t voice_part(uint8_t voice) const { return voice_parts_[voice]; }

  // Editing a part.
  Part& part(uint8_t index) { return parts_[index]; }
  const Part& part(uint8_t index) const { return parts_[index]; }

  // Voice allocation; unison (1..6) = voicecards per note in cyclic/poly.
  void SetVoiceMode(uint8_t mode, uint8_t unison);
  uint8_t voice_mode() const { return voice_mode_; }

  // Tempo for clock-synced LFO rates, the arpeggiator and the sequencers
  // (24 clock ticks per quarter note).
  void SetTempo(double bpm) { tempo_bpm_ = bpm > 1.0 ? bpm : 1.0; }

  // Multi bytes 25-27 (firmware MultiData): the internal clock's groove
  // template (0 swing .. 5 monkey), its amount (0..127) and the clock release
  // (0..8 beats without a key before the internal clock stops). The groove
  // bends only the internal clock, as on the hardware.
  static const uint8_t kNumGrooveTemplates = 6;
  static const uint8_t kNumStepsInGroovePattern = 16;
  void SetClockGroove(uint8_t groove_template, uint8_t amount, uint8_t release);
  // Firmware Multi::ComputeInternalClockOverflowsTable: the duration of each
  // of the 16 steps in timer overflows for a whole BPM.
  static void ComputeTickDurations(int bpm, uint8_t groove_template, uint8_t amount,
                                   uint16_t* durations, uint16_t* base);

  // Host transport, once per audio block: whether it plays, and the song
  // position in quarter notes at the start of the block. While it plays the
  // sequencers follow the song position. A genuine seek restarts them; a
  // confirmed loop wrap or a Note On in the preceding callback re-anchors
  // their grid but preserves an already-held ARP note and melodic phase.
  // While stopped the clock runs free at the tempo.
  void SetTransport(bool playing, double ppq_position, bool discontinuity = false,
                    bool loop_wrap = false, bool preserve_arpeggiator = false);
  // External MIDI clock is event-driven: never interpolate missing pulses.
  void SetExternalClock(bool enabled);
  void ExternalClockStart(uint32_t next_tick = 0);
  void ExternalClockStop();
  void ExternalClockTick();
  bool external_clock() const { return external_clock_; }
  bool external_running() const { return external_running_; }

  // Voices whose bit is set (bit 0 = voice 1) leave the main mix and go to
  // their own stereo output instead (plug-in extension).
  void SetDirectOutputs(uint8_t mask);
  // Plug-in additions, one ExtraBit each; all clear = hardware behaviour.
  // The engine reads the pan, pan modulation, YAM, tuned whistle, level match
  // and LFO smoothing bits; voice modes, unison, routing, outputs and gain are
  // the caller's to force.
  void SetAdditions(uint32_t mask);
  void SetAdditions(bool) = delete;  // a mask, not a switch
  uint32_t additions() const { return additions_; }
  bool extra(ExtraBit bit) const { return (additions_ >> bit) & 1u; }

  // The voicecard each voice is built with: 0 = SVF, 1 = 4P, 2 = SMR4, and
  // for the SMR4 its 2-pole jumper. A property of the voice, as on the
  // hardware, not of the patch. Changing the card clears that filter.
  void SetVoiceCard(uint8_t voice, uint8_t card, bool two_pole);
  uint8_t voice_card(uint8_t voice) const {
    return voice < kNumVoices ? voice_card_[voice] : 0;
  }
  bool voice_two_pole(uint8_t voice) const {
    return voice < kNumVoices && voice_two_pole_[voice];
  }
  // Self-oscillation of the 4P and SMR4 cards in tune with the cutoff (off
  // by default: the circuits whistle sharp or flat of it). A plug-in
  // addition: the kExtraTunedWhistle bit of the additions mask. Survives Init().
  void SetTunedWhistle(bool on);
  bool tuned_whistle() const { return extra(kExtraTunedWhistle); }
  // Internal rate of the analog stages as a multiple of the native 39.2 kHz:
  // 2 (default) or 4 (quality). Changing it re-tunes the analog stages and
  // the rate converters and clears their state; notes, patches, cards and
  // the multi stay. Survives Init(). It allocates: never call it while
  // Render() may run.
  void SetOversampling(int factor);
  int oversampling() const { return oversampling_; }

  struct OversamplingState {
    double hostSampleRate;
    int factor;
  };
  // Read under the same lock that serializes Init, Render and live installation.
  OversamplingState oversampling_state() const noexcept { return {host_sample_rate_, oversampling_}; }

  class OversamplingStreams {
   public:
    OversamplingStreams() = default;
    OversamplingStreams(const OversamplingStreams&) = delete;
    OversamplingStreams& operator=(const OversamplingStreams&) = delete;
   private:
    friend class Engine;
    void Init(int factor, double hostRate);
    double hostRate_ = 0.0;
    int factor_ = 0;
    Resampler left, right;
    Resampler voices[kNumVoices][2];
  };
  using PreparedOversampling = std::unique_ptr<OversamplingStreams>;
  // Build fresh converters without touching the running engine. Installation
  // requires the render lock and leaves retired buffers in the caller's token.
  // A successful call consumes the token. A mismatch leaves it available.
  static PreparedOversampling PrepareOversampling(int factor, double hostSampleRate);
  bool InstallPreparedOversampling(int factor, PreparedOversampling& prepared);
  uint8_t direct_outputs() const { return direct_mask_; }

  // Renders stereo output at the host rate. voice_outputs, if not null,
  // holds 2 * kNumVoices channel pointers (voice 1 left, voice 1 right,
  // voice 2 left...); a direct-output voice is written to its pair if that
  // pair is non-null. Pairs of voices in the main mix are not touched.
  void Render(float* left, float* right, int num_samples,
              float* const* voice_outputs = nullptr);

  int latency_samples() const { return latency_samples_; }
#if defined(AMBIKA_HOST_TIMING_TRACE)
  double input_frames_ahead_of_host() const { return resamplers_->left.input_frames_ahead_of_host(); }
  uint64_t render_control_block_count() const { return render_control_block_count_; }
#endif

  // Activity of each voice for the UI: the VCA CV of the last block (0..255).
  uint8_t voice_level(int voice) const { return voices_[voice].vca(); }
  uint8_t voice_triggers(int voice) const { return voices_[voice].trigger_count(); }
  const VoiceCard& voice(int index) const { return voices_[index]; }

 private:
  bool RenderDenseDirect(float* left,float* right,int n,float* const* voice_outputs);
  bool RenderThreeDirect(float* left, float* right, int num_samples, float* const* voice_outputs);
  void RenderControlBlock();

  // Engine-level allocation (cyclic / poly). slot is the MIDI channel
  // (0..15) for keys, or kPartSlot + part for notes a part's arpeggiator or
  // note pattern generates; allowed = the voicecards that may play it.
  static const uint8_t kPartSlot = 16;
  void AllocatedNoteOn(uint8_t slot, uint8_t note, uint8_t velocity, uint8_t allowed);
  void ReleaseSlotNote(uint8_t slot, uint8_t note);
  // Cards that play keys directly for a MIDI note (their part accepts it and
  // is not arpeggiating).
  uint8_t DirectCards(uint8_t channel, uint8_t note) const;

  // PartNoteSink: notes generated by the parts in cyclic / poly mode.
  void PartNoteOn(uint8_t part, uint8_t note, uint8_t velocity) override;
  void PartNoteOff(uint8_t part, uint8_t note) override;
  void PartAllNotesOff(uint8_t part) override;
  void ReleaseAllocatedVoice(uint8_t voice);
  void ResetAllocation();
  // Forgets the engine-allocated notes of the cards in mask (no release).
  void DropAllocation(uint8_t mask);
  // Cards owned by part, as a mask.
  uint8_t PartCards(uint8_t part) const;
  // Releases the engine-allocated notes of the cards in mask.
  void ReleaseAllocatedVoices(uint8_t mask);
  // True while any key is held (or sustained), on a part or on a card the
  // engine allocated.
  bool KeysHeld() const;

  VoiceCard voices_[kNumVoices];
  AnalogVoice analog_[kNumVoices];
  uint16_t controller_rng_ = 0x21;  // Shared by the six controller parts only.
  Part parts_[kNumParts];
  PartMapping mappings_[kNumParts];
  uint8_t voice_parts_[kNumVoices];
  // Keep each set of stereo peers at fixed addresses throughout its lifetime.
  PreparedOversampling resamplers_ = std::make_unique<OversamplingStreams>();
  float voice_left_[kNumVoices][kAudioBlockSize * kMaxOversampling];
  float voice_right_[kNumVoices][kAudioBlockSize * kMaxOversampling];
  uint8_t direct_mask_ = 0;

  float voice_block_[kNumVoices][kAudioBlockSize * kMaxOversampling];
  float block_left_[kAudioBlockSize * kMaxOversampling];
  float block_right_[kAudioBlockSize * kMaxOversampling];
  float pan_[kNumVoices];  // Smoothed pan per voice, 0..1.
  float pan_coefficient_ = 0.0f;
  uint32_t additions_ = kDefaultExtras;
  int oversampling_ = kOversampling;
  double host_sample_rate_ = 48000.0;
  // Reset the analog stages, using the installed converters for latency.
  void InitAnalogPath();
  // Filter card per voice, kept here so it survives Init().
  uint8_t voice_card_[kNumVoices] = {};
  bool voice_two_pole_[kNumVoices] = {};
  void ApplyVoiceCard(uint8_t voice);

  uint8_t voice_mode_ = VOICE_MODE_PER_PART;
  uint8_t unison_ = 1;
  uint8_t cyclic_next_ = 0;           // Voicecard to try first.
  uint8_t voice_note_[kNumVoices];    // Note held by each card, 0xff = free.
  uint8_t voice_channel_[kNumVoices];
  uint32_t voice_age_[kNumVoices];    // When each card was last (re)assigned.
  uint32_t age_counter_ = 0;
  uint8_t sustained_ = 0;             // Cards whose note-off waits for the pedal.
  uint8_t note_voices_[16 + kNumParts][128];  // Cards each held note plays, by slot.
  uint8_t lfo_refresh_cycle_ = 0;
  double tempo_bpm_ = 120.0;
  double song_ticks_ = 0.0;   // Clock position in ticks (24 per quarter note).
  double host_lfo_ticks_ = 0.0;  // Next native input block on the DAW grid.
  int64_t next_tick_ = 0;     // Next tick to send to the parts.
  bool transport_playing_ = false;
  bool external_clock_ = false;
  bool external_running_ = false;
  // Host stopped: the clock runs from the first key until no key has been
  // held for more than clock_release_ beats (firmware clock_release, 4 by default).
  uint8_t clock_release_ = 4;
  uint8_t groove_template_ = 0;
  uint8_t groove_amount_ = 0;
  // How fast the clock runs during the interval after tick t, relative to the
  // tempo: base / duration of that tick's groove step.
  double GrooveRate(int64_t tick) const;
  bool free_running_ = false;
  uint16_t idle_ticks_ = 0;
  int latency_samples_ = 0;
#if defined(AMBIKA_HOST_TIMING_TRACE)
  uint64_t render_control_block_count_ = 0;
#endif

  DISALLOW_COPY_AND_ASSIGN(Engine);
};

}  // namespace plugin
}  // namespace ambika

#endif  // AMBIKA_PLUGIN_ENGINE_H_
