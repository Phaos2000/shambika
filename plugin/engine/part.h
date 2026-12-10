// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Copyright 2011 Emilie Gillet (original controller firmware).
// Plug-in port: the subset of controller/part.{h,cc} that drives the voices.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// What is here follows controller/part.cc: note handling, sustain pedal,
// voice allocation for MONO/POLY/UNISON_2X/CYCLIC, tuning, spread, the three
// part LFOs (free-running or clock-synced), and the arpeggiator and step
// sequencer (two modulation sequences and a note pattern). The hardware Part
// also handles MIDI forwarding and the CC/NRPN-to-parameter map; those are
// not part of this port. Ragas are (TuneNote, AcceptNote).

#ifndef AMBIKA_PLUGIN_PART_H_
#define AMBIKA_PLUGIN_PART_H_

#include "avrlib/base.h"

#include "common/lfo.h"
#include "host_lfo_phase.h"
#include "common/patch.h"
#include "controller/note_stack.h"
#include "controller/voice_allocator.h"

#include "voice_card.h"

namespace ambika {
namespace plugin {

static const uint8_t kNumVoices = 6;

// Same order as PolyphonyMode in controller/part.h. CHAIN (forwarding notes
// to a second Ambika over MIDI) has no meaning inside a plug-in.
enum PolyphonyMode {
  POLYPHONY_MONO,
  POLYPHONY_POLY,
  POLYPHONY_UNISON_2X,
  POLYPHONY_CYCLIC,
  POLYPHONY_MODE_LAST
};

// Same order as ArpSequencerMode in controller/part.h.
enum ArpSequencerMode {
  ARP_SEQUENCER_MODE_STEP,         // Keys play directly; Seq 1/2 modulate.
  ARP_SEQUENCER_MODE_ARPEGGIATOR,  // Held keys are arpeggiated.
  ARP_SEQUENCER_MODE_NOTE,         // The note pattern, transposed by the last key.
  ARP_SEQUENCER_MODE_LAST
};

// Same order as ArpeggiatorDirection in controller/part.h.
enum ArpeggiatorDirection {
  ARPEGGIO_DIRECTION_UP,
  ARPEGGIO_DIRECTION_DOWN,
  ARPEGGIO_DIRECTION_UP_DOWN,
  ARPEGGIO_DIRECTION_AS_PLAYED,
  ARPEGGIO_DIRECTION_RANDOM,
  ARPEGGIO_DIRECTION_CHORD,
  ARPEGGIO_DIRECTION_LAST
};

static const uint8_t kNumRagas = 32;  // equal + 31 scales, as PRM_PART_RAGA
static const uint8_t kNumSequences = 3;  // Seq 1, Seq 2, note pattern.
static const uint8_t kNumSteps = 16;           // Steps stored per sequence.
static const uint8_t kMaxSequenceLength = 32;  // As the hardware.

// One step of the note pattern.
struct PatternStep {
  uint8_t note;
  uint8_t velocity;
  bool gate;
  bool legato;
};

// The part settings used by this port (a subset of PartData). Defaults are
// the controller's init_part.
struct PartSettings {
  uint8_t volume = 120;
  int8_t octave = 0;
  int8_t tuning = 0;
  uint8_t spread = 0;
  uint8_t legato = 0;
  uint8_t portamento_time = 0;
  uint8_t polyphony_mode = POLYPHONY_POLY;
  uint8_t pan = 64;  // 0 = left, 64 = centre, 127 = right
  // Raga (PartData.raga): 0 = equal temperament, 1..31 = the hardware's
  // just, pythagorean, quarter-tone and raga scales (kNumRagas).
  uint8_t raga = 0;

  uint8_t arp_mode = ARP_SEQUENCER_MODE_STEP;
  uint8_t arp_direction = ARPEGGIO_DIRECTION_UP;
  uint8_t arp_octave = 1;    // 1..4
  uint8_t arp_pattern = 0;   // 0..kNumArpeggiatorPatterns-1
  uint8_t arp_divider = 10;  // Index into midi_clock_tick_per_step (1/16)
  // 1..32 steps each, as the hardware. Each sequence stores 16 steps; as in
  // the firmware's PartData.sequence_data, steps 17-32 read the memory that
  // follows: Seq 1 reads Seq 2, Seq 2 reads Seq 1, and the note pattern
  // reads the two modulation sequences as (note | gate) (velocity | tie)
  // byte pairs. See sequence_value() and pattern_step().
  uint8_t sequence_length[kNumSequences] = { 16, 16, 16 };
  // Modulation sequences, 0..255 per step.
  uint8_t step_value[2][kNumSteps] = {
    { 0xff, 0xff, 0x80, 0x80, 0xcc, 0xcc, 0x20, 0x20,
      0x00, 0x20, 0x40, 0x60, 0x80, 0xa0, 0xc0, 0xff },
    { 0x00, 0x10, 0x20, 0x40, 0x80, 0xff, 0x80, 0x40,
      0x20, 0x20, 0x20, 0x20, 0x00, 0x00, 0x80, 0x40 },
  };
  // Note pattern: note (60 = the key played), velocity, gate, legato (tie
  // into the next note).
  uint8_t pattern_note[kNumSteps] = {
    60, 60, 48, 48, 60, 60, 48, 48, 60, 60, 48, 48, 60, 60, 48, 48 };
  uint8_t pattern_velocity[kNumSteps] = {
    100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100 };
  uint8_t pattern_gate[kNumSteps] = {
    1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0 };
  uint8_t pattern_legato[kNumSteps] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };

  // Byte 0..31 of the firmware's sequence_data: the two modulation sequences.
  uint8_t modulation_byte(uint8_t byte) const {
    return step_value[(byte >> 4) & 1][byte & 0x0f];
  }
  // PartData::step_value: step 0..31 of modulation sequence 0..1.
  uint8_t sequence_value(uint8_t sequence, uint8_t step) const {
    return modulation_byte((step + (sequence << 4)) & 0x1f);
  }
  // PartData::note_step: step 0..31 of the note pattern.
  PatternStep pattern_step(uint8_t step) const {
    step &= 0x1f;
    PatternStep s;
    if (step < kNumSteps) {
      s.note = pattern_note[step] & 0x7f;
      s.velocity = pattern_velocity[step] & 0x7f;
      s.gate = pattern_gate[step] != 0;
      s.legato = pattern_legato[step] != 0;
    } else {
      // Offset (32 + 2 * step) & 0x3f wraps into the modulation sequences.
      const uint8_t offset = static_cast<uint8_t>(2 * (step - kNumSteps));
      const uint8_t note = modulation_byte(offset);
      const uint8_t velocity = modulation_byte(offset + 1);
      s.note = note & 0x7f;
      s.velocity = velocity & 0x7f;
      s.gate = (note & 0x80) != 0;
      s.legato = (velocity & 0x80) != 0;
    }
    return s;
  }
};

// Receives the notes the arpeggiator and note pattern generate when the
// engine, not the part, chooses the voicecards (cyclic / poly voice modes).
class PartNoteSink {
 public:
  virtual ~PartNoteSink() { }
  virtual void PartNoteOn(uint8_t part, uint8_t note, uint8_t velocity) = 0;
  virtual void PartNoteOff(uint8_t part, uint8_t note) = 0;
  virtual void PartAllNotesOff(uint8_t part) = 0;
};

class Part {
 public:
  Part() { }

  // Starts with no voices; call AssignVoices() to give the part some.
  // index is the part's number (0..5), passed back to the note sink.
  void Init(VoiceCard* voices, uint8_t index = 0, uint16_t* controller_rng = nullptr);

  // With a sink, notes generated by the arpeggiator / note pattern go to the
  // sink instead of the part's own voice allocation.
  void set_note_sink(PartNoteSink* sink) { note_sink_ = sink; }
  // True if keys are fed to the arpeggiator or note pattern rather than
  // played directly.
  bool sequencing() const { return settings_.arp_mode != ARP_SEQUENCER_MODE_STEP; }

  // Gives this part the voices whose bit is set in mask (bit 0 = voice 1),
  // like Part::AssignVoices on the controller. Sounding notes are stopped.
  void AssignVoices(uint8_t mask);
  uint8_t num_voices() const { return num_allocated_voices_; }

  // MIDI input.
  void NoteOn(uint8_t note, uint8_t velocity);
  void NoteOff(uint8_t note);
  void ControlChange(uint8_t controller, uint8_t value);
  void PitchBend(uint16_t pitch_bend);
  void Aftertouch(uint8_t note, uint8_t velocity);
  void Aftertouch(uint8_t velocity);
  void AllSoundOff();
  void AllNotesOff();
  // All Notes Off that also lifts the sustain pedal (firmware Part::Stop).
  void ReleaseAll() {
    ignore_note_off_messages_ = 0;
    AllNotesOff();
  }
  // True while the sustain pedal holds note-offs.
  bool sustaining() const { return ignore_note_off_messages_ != 0; }

  // Engine-level voice allocation (cyclic / poly across parts): the engine
  // picks the voicecard (global index 0..5, owned by this part) and the part
  // plays it with its patch, tuning and spread. unison_index offsets the
  // pitch by unison_index * spread, as the hardware's unison does.
  void PlayVoice(uint8_t voice, uint8_t note, uint8_t velocity, uint8_t unison_index);
  void ReleaseVoice(uint8_t voice);
  void VoiceAftertouch(uint8_t voice, uint8_t value);
  void ResetAllControllers();

  // Editing. Patch addresses are byte offsets into struct Patch.
  void SetPatchValue(uint8_t address, uint8_t value);
  uint8_t GetPatchValue(uint8_t address) const;
  void SetPatch(const Patch& patch);
  const Patch& patch() const { return patch_; }

  void SetSettings(const PartSettings& settings);
  const PartSettings& settings() const { return settings_; }

  // Called once per control period (kControlRate samples at the native rate).
  // refresh_cycle alternates 0/1 so that LFO 2 and 3 update at half rate.
  void UpdateLfos(uint8_t refresh_cycle, bool host_clock = false,
                  double host_ticks = 0.0) {
    UpdateLfos(refresh_cycle, host_clock, host_ticks, host_ticks);
  }
  void UpdateLfos(uint8_t refresh_cycle, bool host_clock,
                  double project_ticks, double continuous_ticks);

  // Called on every MIDI clock tick (24 per quarter note).
  void Clock(bool host_clock = false);
  void ClockHost(uint64_t tick);  // A host-grid event, not an inferred pulse count.
  void ReanchorHostLfos(uint32_t next_tick);
  void set_smooth_sync_lfos(bool on) { smooth_sync_lfos_ = on; }
  bool smooth_sync_lfos() const { return smooth_sync_lfos_; }

  // Transport. Start() puts the sequencers where they would be at a given
  // clock tick (24 per quarter note from the song start), so that the next
  // Clock() is that tick. A confirmed host loop wrap may preserve ARP phase
  // while re-anchoring the rhythm mask. Stop() lifts the sustain pedal and
  // releases every note, held keys too (firmware Part::Stop).
  // While the host transport is stopped the engine runs the clock free, as
  // the hardware's internal clock (see Engine::NoteOn).
  void Start(uint32_t next_tick, bool preserve_arpeggiator = false);
  void Stop();
  // Keys held (sustained ones too).
  uint8_t num_pressed_keys() const { return pressed_keys_.size(); }

  // The step each sequence played last (for the editor), 0xff before the
  // first.
  uint8_t current_step(uint8_t sequence) const { return current_step_[sequence]; }
  // The arpeggiator rhythm step (0..15) evaluated last, 0xff before the first.
  uint8_t current_rhythm_step() const { return current_rhythm_step_; }

 private:
  void TouchLfos();
  void RetriggerLfos();
  void InitializeAllocators();
  uint16_t TuneNote(uint8_t midi_note) const;
  // As the firmware: a raga can leave out notes, which are then ignored.
  uint8_t AcceptNote(uint8_t midi_note) const;
  void InternalNoteOn(uint8_t note, uint8_t velocity);
  void InternalNoteOff(uint8_t note);
  uint8_t GetNextVoice(uint8_t voice_index) const;
  void WritePatchToAllVoices(uint8_t address, uint8_t value);
  void WritePartDataToAllVoices();
  void WriteModulationToAllVoices(uint8_t source, uint8_t value);
  void SyncVoice(VoiceCard& voice);
  void TouchClock();
  void ClockSequencer();
  void ClockArpeggiator();
  void StartArpeggio();
  void StepArpeggio();
  void GeneratedNoteOn(uint8_t note, uint8_t velocity);
  void GeneratedNoteOff(uint8_t note);

  VoiceCard& voice(uint8_t i) { return voices_[allocated_voices_[i]]; }

  uint16_t local_rng_ = 0x21;
  uint16_t* controller_rng_ = &local_rng_;
  VoiceCard* voices_ = nullptr;
  Patch patch_;
  PartSettings settings_;

  uint8_t allocated_voices_[kNumVoices];
  uint8_t num_allocated_voices_ = 0;

  NoteStack<12> pressed_keys_;
  NoteStack<7> mono_allocator_;
  VoiceAllocator poly_allocator_;
  uint8_t poly_pool_[kNumVoices * 2];
  uint8_t poly_lru_[kNumVoices * 2];
  uint8_t polyphony_mode_ = POLYPHONY_POLY;
  uint8_t ignore_note_off_messages_ = 0;

  Lfo lfo_[kNumLfos];
  HostLfoPhase host_lfo_[kNumLfos];
  uint8_t lfo_step_[kNumLfos];
  bool pulse_cycle_[kNumLfos] = {};
  bool host_cycle_started_[kNumLfos] = {}; // consumed host grid events only
  uint16_t pulse_offset_[kNumLfos] = {};
  uint8_t lfo_cycle_length_[kNumLfos];
  uint8_t lfo_previous_values_[kNumLfos];
  // Last controller values, so voices joining the part can be brought up to date.
  uint8_t controller_values_[kNumModulationSources];
  // Elapsed and last observed pulse interval, in native control periods.
  // A pulse can interpolate within its own step, never into the next one.
  uint16_t midi_clock_tick_duration_ = 0;
  uint16_t pulse_period_ = 0;
  bool pulse_seen_ = false;
  // Plug-in addition (kExtraSmoothSyncLfos): every clock-synced LFO sweeps.
  // Off, as in the firmware, the 2nd and later synced LFOs step once per tick.
  // Survives Init().
  bool smooth_sync_lfos_ = false;

  // Arpeggiator and sequencer state (controller/part.h).
  uint8_t index_ = 0;
  PartNoteSink* note_sink_ = nullptr;
  uint8_t midi_clock_counter_ = 0;
  uint8_t midi_clock_prescaler_ = 6;
  uint8_t sequencer_step_[kNumSequences];
  uint8_t current_step_[kNumSequences];
  uint16_t arp_pattern_mask_ = 1;
  uint8_t previous_generated_note_ = 0xff;
  int8_t arp_step_ = 0;
  int8_t arp_octave_ = 0;
  int8_t arp_direction_ = 1;
  uint8_t current_rhythm_step_ = 0xff;

  DISALLOW_COPY_AND_ASSIGN(Part);
};

}  // namespace plugin
}  // namespace ambika

#endif  // AMBIKA_PLUGIN_PART_H_
