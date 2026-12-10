// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Copyright 2011 Emilie Gillet (original controller firmware).
// Plug-in port of the voice-driving parts of controller/part.cc.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// In the firmware, the controller talks to the voicecards through
// voicecard_tx (SPI). Here the same calls go straight to VoiceCard objects.

#include "part.h"
#if defined(AMBIKA_HOST_TIMING_TRACE)
#include "host_timing_trace.h"
namespace htt = ambika::host_timing_trace;
#endif

#include <string.h>

#include "avrlib/op.h"
#include "avrlib/random.h"
#include "voicecard/resources.h"

#include "controller_tables.h"
#include "parameters.h"

using namespace avrlib;

namespace ambika {
namespace plugin {

namespace {

// MIDI controller numbers handled by Part::ControlChange (midi/midi.h).
const uint8_t kModulationWheelMsb = 0x01;
const uint8_t kBreathController = 0x02;
const uint8_t kFootPedalMsb = 0x04;
const uint8_t kHoldPedal = 0x40;

}  // namespace

void Part::Init(VoiceCard* voices, uint8_t index, uint16_t* controller_rng) {
  local_rng_ = 0x21;
  controller_rng_ = controller_rng ? controller_rng : &local_rng_;
  voices_ = voices;
  index_ = index;
  note_sink_ = nullptr;
  previous_generated_note_ = 0xff;
  num_allocated_voices_ = 0;
  memset(controller_values_, 0, sizeof(controller_values_));
  controller_values_[MOD_SRC_PITCH_BEND] = 128;
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    memset(static_cast<void*>(&lfo_[i]), 0, sizeof(Lfo));
    lfo_step_[i] = 0;
    host_lfo_[i].Reset();
    lfo_cycle_length_[i] = 1;
    lfo_previous_values_[i] = 0;
  }
  midi_clock_tick_duration_ = 0;
  ignore_note_off_messages_ = 0;
  pressed_keys_.Init();
  mono_allocator_.Init();
  settings_ = PartSettings();
  InitializeAllocators();
  SetPatch(DefaultPatch());
  WritePartDataToAllVoices();
  Start(0);
}

void Part::AssignVoices(uint8_t mask) {
  AllSoundOff();
  num_allocated_voices_ = 0;
  for (uint8_t i = 0; i < kNumVoices; ++i) {
    if (mask & (1 << i)) {
      allocated_voices_[num_allocated_voices_++] = i;
    }
  }
  InitializeAllocators();
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    SyncVoice(voice(i));
  }
}

// Brings a voice that just joined this part up to date: patch, part data,
// LFO values and the controllers (bend, wheel...) last received.
void Part::SyncVoice(VoiceCard& v) {
  v.Kill();
  v.set_patch(patch_);
  v.set_part_data(0, settings_.volume);
  v.set_part_data(kPartDataPan, settings_.pan);
  v.set_part_data(5, settings_.legato);
  v.set_part_data(6, settings_.portamento_time);
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    v.set_modulation_source(MOD_SRC_LFO_1 + i, lfo_previous_values_[i]);
  }
  static const uint8_t kControllers[] = {
    MOD_SRC_PITCH_BEND, MOD_SRC_AFTERTOUCH, MOD_SRC_WHEEL, MOD_SRC_WHEEL_2,
    MOD_SRC_EXPRESSION, MOD_SRC_SEQ_1, MOD_SRC_SEQ_2, MOD_SRC_ARP_STEP,
  };
  for (uint8_t source : kControllers) {
    v.set_modulation_source(source, controller_values_[source]);
  }
}

void Part::SetPatch(const Patch& patch) {
  patch_ = patch;
  uint8_t* bytes = reinterpret_cast<uint8_t*>(&patch_);
  for (uint8_t i = 0; i < sizeof(Patch); ++i) {
    bytes[i] = ClampPatchByte(i, bytes[i]);
  }
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).set_patch(patch_);
  }
  TouchLfos();
}

uint8_t Part::GetPatchValue(uint8_t address) const {
  if (address >= sizeof(Patch)) {
    return 0;
  }
  return reinterpret_cast<const uint8_t*>(&patch_)[address];
}

void Part::SetPatchValue(uint8_t address, uint8_t value) {
  if (address >= sizeof(Patch)) {
    return;
  }
  value = ClampPatchByte(address, value);
  uint8_t* bytes = reinterpret_cast<uint8_t*>(&patch_);
  if (bytes[address] == value) {
    return;
  }
  bytes[address] = value;
  WritePatchToAllVoices(address, value);
  if (address >= PRM_PATCH_ENV_ATTACK && address < PRM_PATCH_VOICE_LFO_SHAPE) {
    TouchLfos();
  }
}

void Part::SetSettings(const PartSettings& settings) {
  const bool mode_changed = settings.polyphony_mode != settings_.polyphony_mode;
  const bool sequencer_changed = settings.arp_mode != settings_.arp_mode;
  const bool direction_changed = settings.arp_direction != settings_.arp_direction;
  if (sequencer_changed) {
    // Keys held under the old mode were routed differently: stop everything
    // rather than leave notes without their note-off.
    const uint8_t ignore = ignore_note_off_messages_;
    ReleaseAll();
    ignore_note_off_messages_ = ignore;
  }
  settings_ = settings;
  if (settings_.polyphony_mode >= POLYPHONY_MODE_LAST) {
    settings_.polyphony_mode = POLYPHONY_POLY;
  }
  if (settings_.arp_mode >= ARP_SEQUENCER_MODE_LAST) settings_.arp_mode = ARP_SEQUENCER_MODE_STEP;
  if (settings_.arp_direction >= ARPEGGIO_DIRECTION_LAST) settings_.arp_direction = ARPEGGIO_DIRECTION_UP;
  settings_.arp_octave = Clip(settings_.arp_octave, 1, 4);
  if (settings_.arp_pattern >= kNumArpeggiatorPatterns) settings_.arp_pattern = 0;
  if (settings_.arp_divider > 14) settings_.arp_divider = 14;
  for (uint8_t i = 0; i < kNumSequences; ++i) {
    settings_.sequence_length[i] = Clip(settings_.sequence_length[i], 1, kMaxSequenceLength);
    if (sequencer_step_[i] >= settings_.sequence_length[i]) sequencer_step_[i] = 0;
  }
  WritePartDataToAllVoices();
  TouchClock();
  if (direction_changed) {
    arp_direction_ = settings_.arp_direction == ARPEGGIO_DIRECTION_DOWN ? -1 : 1;
    StartArpeggio();
  }
  if (mode_changed) {
    AllSoundOff();
    InitializeAllocators();
  }
}

void Part::InitializeAllocators() {
  if (settings_.polyphony_mode == POLYPHONY_MONO) {
    mono_allocator_.Init();
  } else {
    uint8_t size = num_allocated_voices_;
    if (settings_.polyphony_mode == POLYPHONY_UNISON_2X) {
      size = (num_allocated_voices_ + 1) >> 1;
    }
    poly_allocator_.Init(
        size,
        settings_.polyphony_mode == POLYPHONY_CYCLIC,
        poly_pool_,
        poly_lru_);
  }
  polyphony_mode_ = settings_.polyphony_mode;
}

void Part::TouchLfos() {
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    if (patch_.env_lfo[i].rate < kNumSyncedLfoRates) {
      lfo_cycle_length_[i] = ResourcesManager::Lookup<uint8_t, uint8_t>(
          midi_clock_tick_per_step, patch_.env_lfo[i].rate);
      // The synchronized paths supply phase explicitly. A rate change must
      // not leave the old free-running increment active before the first pulse.
      lfo_[i].set_phase_increment(0);
    } else {
      uint8_t rate = patch_.env_lfo[i].rate - kNumSyncedLfoRates;
      if (rate > 127) {
        rate = 127;
      }
      lfo_[i].set_phase_increment(ResourcesManager::Lookup<uint16_t, uint8_t>(
          lut_res_lfo_increments, rate));
    }
  }
}

void Part::NoteOn(uint8_t note, uint8_t velocity) {
  if (!AcceptNote(note)) {
    return;
  }
  if (velocity == 0) {
    NoteOff(note);
    return;
  }
  pressed_keys_.NoteOn(note, velocity);
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_key_on", {index_, note, velocity, pressed_keys_.size(), settings_.arp_mode, previous_generated_note_, midi_clock_counter_});
#endif
  if (!sequencing()) {
    // Sequencer and arpeggiator are off, we directly trigger the note.
    InternalNoteOn(note, velocity);
  }
}

void Part::NoteOff(uint8_t note) {
  // Raga admission applies to note-on, not release of previously accepted keys.
  if (ignore_note_off_messages_) {
    for (uint8_t i = 1; i <= pressed_keys_.max_size(); ++i) {
      // Flag the note so that it is removed once the sustain pedal is released.
      NoteEntry* e = pressed_keys_.mutable_note(i);
      if (e->note == note && e->velocity) {
        e->velocity |= 0x80;
      }
    }
    return;
  }
  pressed_keys_.NoteOff(note);
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_key_off", {index_, note, pressed_keys_.size(), settings_.arp_mode, previous_generated_note_, midi_clock_counter_});
#endif
  if (!sequencing()) {
    // Sequencer and arpeggiator are off, we directly kill the note.
    InternalNoteOff(note);
  } else if (settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR &&
             settings_.arp_direction == ARPEGGIO_DIRECTION_CHORD) {
    // Chord mode retriggers every held key: release this one now, to avoid
    // stuck notes (as the firmware does).
    GeneratedNoteOff(note);
    if (pressed_keys_.size() == 0) {
      previous_generated_note_ = 0xff;
    }
  } else if (pressed_keys_.size() == 0) {
    // The sequencer and arpeggiator might still have pending notes.
    AllNotesOff();
  }
}

void Part::ControlChange(uint8_t controller, uint8_t value) {
  switch (controller) {
    case kModulationWheelMsb:
      WriteModulationToAllVoices(MOD_SRC_WHEEL, value << 1);
      break;
    case kBreathController:
      WriteModulationToAllVoices(MOD_SRC_WHEEL_2, value << 1);
      break;
    case kFootPedalMsb:
      WriteModulationToAllVoices(MOD_SRC_EXPRESSION, value << 1);
      break;
    case kHoldPedal:
      if (value >= 64) {
        ignore_note_off_messages_ = 1;
      } else {
        // The pedal was released. Kill all the sustained notes.
        ignore_note_off_messages_ = 0;
        for (uint8_t i = 1; i <= pressed_keys_.max_size(); ++i) {
          NoteEntry* e = pressed_keys_.mutable_note(i);
          if (e->velocity & 0x80) {
            NoteOff(e->note);
          }
        }
      }
      break;
    default:
      break;
  }
}

void Part::PitchBend(uint16_t pitch_bend) {
  WriteModulationToAllVoices(MOD_SRC_PITCH_BEND, U14ShiftRight6(pitch_bend));
}

uint8_t Part::GetNextVoice(uint8_t index) const {
  if (index + 1 < num_allocated_voices_) {
    return index + 1;
  } else {
    return 0;
  }
}

void Part::Aftertouch(uint8_t note, uint8_t velocity) {
  if (settings_.polyphony_mode == POLYPHONY_POLY ||
      settings_.polyphony_mode == POLYPHONY_CYCLIC) {
    // Send the aftertouch change to the voicecard playing the affected note.
    uint8_t voice_index = poly_allocator_.Find(note);
    uint8_t size = poly_allocator_.size();
    if (settings_.polyphony_mode == POLYPHONY_CYCLIC) {
      size >>= 1;
    }
    if (voice_index < size) {
      voice(voice_index).set_modulation_source(MOD_SRC_AFTERTOUCH, velocity);
    }
  } else if (settings_.polyphony_mode == POLYPHONY_UNISON_2X) {
    uint8_t voice_index = poly_allocator_.Find(note);
    if (voice_index < poly_allocator_.size()) {
      voice_index <<= 1;
      voice(voice_index).set_modulation_source(MOD_SRC_AFTERTOUCH, velocity);
      voice(GetNextVoice(voice_index)).set_modulation_source(
          MOD_SRC_AFTERTOUCH, velocity);
    }
  } else {
    // Process the message as if it were a global aftertouch message.
    Aftertouch(velocity);
  }
}

void Part::Aftertouch(uint8_t velocity) {
  WriteModulationToAllVoices(MOD_SRC_AFTERTOUCH, velocity);
}

void Part::AllSoundOff() {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_all_sound_off", {index_, settings_.arp_mode, pressed_keys_.size(), previous_generated_note_, midi_clock_counter_});
#endif
  if (polyphony_mode_ == POLYPHONY_MONO) {
    mono_allocator_.Clear();
  } else {
    poly_allocator_.Clear();
  }
  pressed_keys_.Clear();
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).Kill();
  }
  previous_generated_note_ = 0xff;
}

void Part::AllNotesOff() {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_all_notes_off", {index_, settings_.arp_mode, pressed_keys_.size(), previous_generated_note_, midi_clock_counter_, ignore_note_off_messages_});
#endif
  if (ignore_note_off_messages_) {
    return;
  }
  if (polyphony_mode_ == POLYPHONY_MONO) {
    mono_allocator_.Clear();
  } else {
    poly_allocator_.ClearNotes();
  }
  pressed_keys_.Clear();
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).Release();
  }
  if (note_sink_ != nullptr) {
    note_sink_->PartAllNotesOff(index_);
  }
  previous_generated_note_ = 0xff;
}

void Part::PlayVoice(uint8_t voice, uint8_t note, uint8_t velocity, uint8_t unison_index) {
  const uint16_t tuned_note = TuneNote(note) + unison_index * settings_.spread;
  voices_[voice].Trigger(tuned_note, velocity << 1, 0);
  RetriggerLfos();
}

void Part::ReleaseVoice(uint8_t voice) {
  voices_[voice].Release();
}

void Part::VoiceAftertouch(uint8_t voice, uint8_t value) {
  voices_[voice].set_modulation_source(MOD_SRC_AFTERTOUCH, value);
}

void Part::ResetAllControllers() {
  ignore_note_off_messages_ = 0;
  // CC 121 on the hardware (controller/part.cc, voicecard/voice.cc
  // Voice::ResetAllControllers) resets only bend, aftertouch, wheel, wheel 2
  // and expression in each voice. The sequencer and arpeggiator step sources
  // keep their values, so the cache that seeds newly allocated voices keeps
  // them too.
  controller_values_[MOD_SRC_PITCH_BEND] = 128;
  controller_values_[MOD_SRC_AFTERTOUCH] = 0;
  controller_values_[MOD_SRC_WHEEL] = 0;
  controller_values_[MOD_SRC_WHEEL_2] = 0;
  controller_values_[MOD_SRC_EXPRESSION] = 0;
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).ResetAllControllers();
  }
}

void Part::TouchClock() {
  midi_clock_prescaler_ = ResourcesManager::Lookup<uint8_t, uint8_t>(
      midi_clock_tick_per_step, settings_.arp_divider);
}

void Part::Start(uint32_t next_tick, bool preserve_arpeggiator) {
  // A host loop or one-callback transport restart repositions the sequencer
  // grid, but a held ARP or note-pattern note must not be killed and restarted.
  const bool has_held_generated_note = preserve_arpeggiator
      && pressed_keys_.size() != 0 && previous_generated_note_ != 0xff;
  const bool keep_arpeggio = has_held_generated_note
      && settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR;
  const bool keep_pattern_note = has_held_generated_note
      && settings_.arp_mode == ARP_SEQUENCER_MODE_NOTE;
  const bool keep_generated_note = keep_arpeggio || keep_pattern_note;
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_start", {index_, next_tick, preserve_arpeggiator, keep_arpeggio, keep_pattern_note, previous_generated_note_, pressed_keys_.size(), settings_.arp_mode, midi_clock_counter_, midi_clock_prescaler_, arp_step_, arp_octave_});
#endif
  if (!keep_generated_note && previous_generated_note_ != 0xff) {
    if (settings_.arp_direction == ARPEGGIO_DIRECTION_CHORD &&
        settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR) {
      for (uint8_t i = 0; i < pressed_keys_.size(); ++i) {
        GeneratedNoteOff(pressed_keys_.sorted_note(i).note);
      }
    } else {
      GeneratedNoteOff(previous_generated_note_);
    }
  }
  if (!keep_generated_note) previous_generated_note_ = 0xff;
  TouchClock();
  // The next pulse represents next_tick itself, not next_tick + 1.
  // Clear the previous interval on Start/Continue/SPP/host discontinuity.
  TouchLfos();
  midi_clock_tick_duration_ = 0;
  pulse_period_ = 0;
  pulse_seen_ = false;
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    const uint8_t length = lfo_cycle_length_[i] ? lfo_cycle_length_[i] : 1;
    const uint8_t next = static_cast<uint8_t>(next_tick % length);
    lfo_step_[i] = static_cast<uint8_t>((next + length - 1) % length);
    pulse_cycle_[i] = false;
    pulse_offset_[i] = 0;
    host_lfo_[i].Reset();
    if (patch_.env_lfo[i].rate < kNumSyncedLfoRates) {
      lfo_[i].set_phase(static_cast<uint16_t>((uint32_t(next) << 16) / length));
    }
  }
  // Steps already played before next_tick, and where the next one falls.
  const uint32_t prescaler = midi_clock_prescaler_;
  uint32_t step = next_tick / prescaler;
  const uint32_t phase = next_tick % prescaler;
  if (phase) {
    ++step;
  }
  midi_clock_counter_ = static_cast<uint8_t>(phase ? phase - 1 : prescaler - 1);
  for (uint8_t i = 0; i < kNumSequences; ++i) {
    const uint8_t length = settings_.sequence_length[i] ? settings_.sequence_length[i] : 1;
    sequencer_step_[i] = static_cast<uint8_t>(step % length);
    current_step_[i] = 0xff;
  }
  arp_pattern_mask_ = static_cast<uint16_t>(1 << (step % 16));
  current_rhythm_step_ = 0xff;
  if (!keep_arpeggio) {
    arp_direction_ = settings_.arp_direction == ARPEGGIO_DIRECTION_DOWN ? -1 : 1;
    StartArpeggio();
  }
}

void Part::Stop() {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("part_stop", {index_, settings_.arp_mode, pressed_keys_.size(), previous_generated_note_, midi_clock_counter_});
#endif
  // As the firmware: lifts the pedal and releases everything, held keys too.
  ReleaseAll();
  pulse_seen_ = false;
  pulse_period_ = 0;
  midi_clock_tick_duration_ = 0;
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    pulse_cycle_[i] = false;
    pulse_offset_[i] = 0;
    if (patch_.env_lfo[i].rate < kNumSyncedLfoRates)
      lfo_[i].set_phase_increment(0);
  }
}

void Part::GeneratedNoteOn(uint8_t note, uint8_t velocity) {
  if (!AcceptNote(note)) {
    return;  // As InternalNoteOn on the hardware, also when shared voices play it.
  }
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("generated_on",
      {index_, note, velocity, settings_.arp_mode, sequencer_step_[2],
       current_rhythm_step_, previous_generated_note_, pressed_keys_.size()},
      {});
#endif
  if (note_sink_ != nullptr) {
    note_sink_->PartNoteOn(index_, note, velocity);
  } else {
    InternalNoteOn(note, velocity);
  }
}

void Part::GeneratedNoteOff(uint8_t note) {
  if (note == 0xff) {
    return;
  }
#if defined(AMBIKA_HOST_TIMING_TRACE)
  htt::push("generated_off",
      {index_, note, settings_.arp_mode, sequencer_step_[2],
       current_rhythm_step_, previous_generated_note_, pressed_keys_.size()},
      {});
#endif
  if (note_sink_ != nullptr) {
    note_sink_->PartNoteOff(index_, note);
  } else {
    InternalNoteOff(note);
  }
}

void Part::ClockSequencer() {
  // Update the value of the sequencer in the modulation matrix.
  for (uint8_t i = 0; i < 2; ++i) {
    WriteModulationToAllVoices(MOD_SRC_SEQ_1 + i,
                               settings_.sequence_value(i, sequencer_step_[i]));
  }

  // Trigger notes if there's a note sequence, and if a key is pressed on the
  // keyboard.
  if (settings_.arp_mode == ARP_SEQUENCER_MODE_NOTE && pressed_keys_.size()) {
    const PatternStep step = settings_.pattern_step(sequencer_step_[2]);
    const uint8_t note = static_cast<uint8_t>(Clip(
        static_cast<int16_t>(step.note) +
        pressed_keys_.most_recent_note().note - 60, 0, 127));
    const uint8_t velocity = step.velocity;
#if defined(AMBIKA_HOST_TIMING_TRACE)
    htt::push("pattern_step",
        {index_, sequencer_step_[2], note, velocity, step.gate, step.legato,
         previous_generated_note_, pressed_keys_.size()},
        {});
#endif
    if (!step.gate) {
      // Just kill the previous note.
      GeneratedNoteOff(previous_generated_note_);
      previous_generated_note_ = 0xff;
    } else {
      if (!step.legato) {
        // Kill the previous note and move to the new note.
        GeneratedNoteOff(previous_generated_note_);
        GeneratedNoteOn(note, velocity);
      } else {
        // Kill the previous note, but only after having started playing the
        // new one.
        if (previous_generated_note_ != note) {
          GeneratedNoteOn(note, velocity);
          GeneratedNoteOff(previous_generated_note_);
        }
        // Else: this is just a note being held.
      }
      previous_generated_note_ = note;
    }
  }

  // Jump to the next step in the sequencer.
  for (uint8_t i = 0; i < kNumSequences; ++i) {
    current_step_[i] = sequencer_step_[i];
    ++sequencer_step_[i];
    if (sequencer_step_[i] >= settings_.sequence_length[i]) {
      sequencer_step_[i] = 0;
    }
  }
}

void Part::ClockArpeggiator() {
  const uint16_t pattern = ResourcesManager::Lookup<uint16_t, uint8_t>(
      arpeggiator_patterns, settings_.arp_pattern);
  const uint8_t has_arpeggiator_note = (arp_pattern_mask_ & pattern) ? 255 : 0;
  current_rhythm_step_ = 0;
  while (current_rhythm_step_ < 15 && !(arp_pattern_mask_ & (1 << current_rhythm_step_))) {
    ++current_rhythm_step_;
  }
  // Update the gate value in the modulation matrix.
  WriteModulationToAllVoices(MOD_SRC_ARP_STEP, has_arpeggiator_note);
#if defined(AMBIKA_HOST_TIMING_TRACE)
  if (settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR)
    htt::push("arp_step", {index_, current_rhythm_step_, has_arpeggiator_note, pressed_keys_.size(), previous_generated_note_, arp_step_, arp_octave_, arp_pattern_mask_, pattern, settings_.arp_divider, midi_clock_prescaler_, num_allocated_voices_});
#endif

  // Trigger notes only if the arp is on, and if keys are pressed.
  if (settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR) {
    if (pressed_keys_.size() && has_arpeggiator_note) {
      if (settings_.arp_direction != ARPEGGIO_DIRECTION_CHORD) {
        GeneratedNoteOff(previous_generated_note_);
        // As the firmware: step first, so after a (re)start the arpeggio
        // begins on its second note.
        StepArpeggio();
        const NoteEntry* arpeggio_note = &pressed_keys_.sorted_note(arp_step_);
        if (settings_.arp_direction == ARPEGGIO_DIRECTION_AS_PLAYED) {
          arpeggio_note = &pressed_keys_.played_note(arp_step_);
        }
        uint8_t note = arpeggio_note->note;
        const uint8_t velocity = arpeggio_note->velocity & 0x7f;
        int16_t transposed = note + 12 * arp_octave_;
        while (transposed > 127) {
          transposed -= 12;
        }
        note = static_cast<uint8_t>(transposed);
        GeneratedNoteOn(note, velocity);
        previous_generated_note_ = note;
      } else {
        for (uint8_t i = 0; i < pressed_keys_.size(); ++i) {
          const NoteEntry* retriggered_note = &pressed_keys_.sorted_note(i);
          GeneratedNoteOn(retriggered_note->note, retriggered_note->velocity & 0x7f);
        }
        // This is arbitrary, and used only to know at the next blank step in
        // the sequence that we have to send a note off event.
        previous_generated_note_ = 60;
      }
    } else {
      if (settings_.arp_direction != ARPEGGIO_DIRECTION_CHORD) {
        GeneratedNoteOff(previous_generated_note_);
      } else if (previous_generated_note_ != 0xff) {
        for (uint8_t i = 0; i < pressed_keys_.size(); ++i) {
          GeneratedNoteOff(pressed_keys_.sorted_note(i).note);
        }
      }
      previous_generated_note_ = 0xff;
    }
  }

  arp_pattern_mask_ <<= 1;
  if (!arp_pattern_mask_) {
    arp_pattern_mask_ = 1;
  }
}

void Part::StartArpeggio() {
  if (arp_direction_ == 1) {
    arp_octave_ = 0;
    arp_step_ = 0;
  } else {
    arp_step_ = static_cast<int8_t>(pressed_keys_.size() - 1);
    arp_octave_ = static_cast<int8_t>(settings_.arp_octave - 1);
  }
}

void Part::StepArpeggio() {
  const uint8_t num_notes = pressed_keys_.size();
  if (settings_.arp_direction == ARPEGGIO_DIRECTION_RANDOM) {
    const uint8_t random_byte = Random::GetByte();
    arp_octave_ = random_byte & 0xf;
    arp_step_ = (random_byte & 0xf0) >> 4;
    while (arp_octave_ >= settings_.arp_octave) {
      arp_octave_ -= settings_.arp_octave;
    }
    while (arp_step_ >= num_notes) {
      arp_step_ -= num_notes;
    }
  } else {
    arp_step_ += arp_direction_;
    uint8_t change_octave = 0;
    if (arp_step_ >= num_notes) {
      arp_step_ = 0;
      change_octave = 1;
    } else if (arp_step_ < 0) {
      arp_step_ = static_cast<int8_t>(num_notes - 1);
      change_octave = 1;
    }
    if (change_octave) {
      arp_octave_ += arp_direction_;
      if (arp_octave_ >= settings_.arp_octave || arp_octave_ < 0) {
        if (settings_.arp_direction == ARPEGGIO_DIRECTION_UP_DOWN) {
          arp_direction_ = -arp_direction_;
          StartArpeggio();
          if (num_notes > 1 || settings_.arp_octave > 1) {
            StepArpeggio();
          }
        } else {
          StartArpeggio();
        }
      }
    }
  }
}

void Part::Clock(bool host_clock) {
#if defined(AMBIKA_HOST_TIMING_TRACE)
  if (settings_.arp_mode == ARP_SEQUENCER_MODE_ARPEGGIATOR || settings_.arp_mode == ARP_SEQUENCER_MODE_NOTE)
    htt::push("part_clock", {index_, midi_clock_counter_, midi_clock_prescaler_, settings_.arp_mode, pressed_keys_.size(), previous_generated_note_, arp_pattern_mask_, host_clock});
#endif
  Random::ScopedState random(*controller_rng_);
  ++midi_clock_counter_;
  if (midi_clock_counter_ >= midi_clock_prescaler_) {
    midi_clock_counter_ = 0;
    ClockSequencer();
    ClockArpeggiator();
  }

  // DAW-driven LFOs take phase directly from the musical timeline.
  if (host_clock) {
    midi_clock_tick_duration_ = 0;
    return;
  }

  // Only a real clock tick advances the pulse grid. Estimate its interval
  // from the preceding two pulses; never guess the duration of the first.
  pulse_period_ = pulse_seen_ ? midi_clock_tick_duration_ : 0;
  pulse_seen_ = true;
  midi_clock_tick_duration_ = 0;
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    if (patch_.env_lfo[i].rate < kNumSyncedLfoRates) {
      const uint8_t length = lfo_cycle_length_[i];
      lfo_step_[i] = static_cast<uint8_t>((lfo_step_[i] + 1) % length);
      pulse_offset_[i] = 0;
      // Consume once at the next native control, not on every refresh of
      // step zero. Multiple pulses in one control period coalesce.
      pulse_cycle_[i] |= lfo_step_[i] == 0;
    }
  }
}

namespace {

// The firmware's raga tables (controller/resources.cc lut_res_scale_*, in
// lookup_table_table order): the shift of each pitch class in 1/128
// semitone; X (32767) = the note is not in the scale and is ignored.
const int16_t X = 32767;
const int16_t kRagaShifts[kNumRagas - 1][12] = {
  { 0, 15, 5, 20, -17, -2, -12, 2, 17, -20, -5, -15 },  // 1 just
  { 0, 15, 5, -7, 10, -2, -12, 2, 17, -20, -5, 12 },  // 2 pythagorean
  { 0, 0, 0, 0, -64, 0, 0, 0, 0, 0, 0, -64 },  // 3 1_4_eb
  { 0, 0, 0, 0, -64, 0, 0, 0, 0, 0, 0, 0 },  // 4 1_4_e
  { 0, 0, 0, 0, -64, 0, 0, 0, 0, -64, 0, 0 },  // 5 1_4_ea
  { 0, -12, X, X, -17, -2, X, 2, -10, X, X, -15 },  // 6 bhairav
  { 0, 15, X, X, X, -2, X, 2, 17, X, X, X },  // 7 gunakri
  { 0, 15, X, X, -17, X, -12, X, X, -20, X, -15 },  // 8 marwa
  { 0, -12, X, X, -17, X, -12, 2, -10, X, X, -15 },  // 9 shree
  { 0, 15, X, X, -17, X, -12, 2, 17, X, X, -15 },  // 10 purvi
  { 0, X, 5, X, -17, -2, X, 2, X, 7, X, -15 },  // 11 bilawal
  { 0, X, 5, X, 10, X, 15, 2, X, 7, X, 12 },  // 12 yaman
  { 0, X, -22, -7, X, -2, X, 2, X, -20, -5, X },  // 13 kafi
  { 0, X, 5, 20, X, -2, X, 2, X, 7, 22, X },  // 14 bhimpalasree
  { 0, X, 5, -7, X, -2, X, 2, -10, X, -5, X },  // 15 darbari
  { 0, X, -22, -7, X, -2, X, 2, X, -20, -5, X },  // 16 kafi (as the firmware: bageshree plays kafi)
  { 0, X, 5, X, -17, -2, X, 2, X, -20, -5, X },  // 17 rageshree
  { 0, X, 5, X, -17, -2, X, 2, X, 7, -5, 12 },  // 18 khamaj
  { 0, X, 5, -7, X, -2, X, 2, X, -20, -5, -15 },  // 19 mimal
  { 0, -12, X, -7, X, -2, X, X, X, -20, -5, X },  // 20 parameshwari
  { 0, X, 5, -7, X, -2, X, 2, X, X, X, -15 },  // 21 rangeshwari
  { 0, X, X, X, -17, -2, X, 2, -10, X, -5, X },  // 22 gangeshwari
  { 0, X, 5, X, X, X, -12, 2, X, -20, -5, X },  // 23 kameshwari
  { 0, X, 5, -7, X, -2, X, 2, X, 7, -5, X },  // 24 pa_kafi
  { 0, X, 5, X, -17, -2, X, 2, -10, X, X, -15 },  // 25 natbhairav
  { 0, X, 5, X, 10, -2, X, X, -10, X, -5, X },  // 26 m_kauns
  { 0, -12, X, X, X, -2, X, 2, X, X, -5, X },  // 27 bairagi
  { 0, -12, X, -7, X, X, X, 2, X, X, -5, X },  // 28 b_todi
  { 0, X, X, -7, X, -2, X, 2, X, X, -5, X },  // 29 chandradeep
  { 0, X, X, -7, X, -2, -12, X, -10, X, X, X },  // 30 kaushik_todi
  { 0, X, X, -7, -17, -2, X, X, X, -20, -5, X },  // 31 jogeshwari
};

}  // namespace

uint16_t Part::TuneNote(uint8_t midi_note) const {
  int16_t n = Clip(
      static_cast<int16_t>(midi_note) + S8U8Mul(settings_.octave, 12), 0, 127);
  int16_t note = U8U8Mul(n, 128);
  // Apply microtuning.
  if (settings_.raga && settings_.raga < kNumRagas) {
    note += kRagaShifts[settings_.raga - 1][midi_note % 12];
  }
  // Apply part tuning.
  note += settings_.tuning;
  return note;
}

uint8_t Part::AcceptNote(uint8_t midi_note) const {
  if (settings_.raga && settings_.raga < kNumRagas) {
    return kRagaShifts[settings_.raga - 1][midi_note % 12] != X;
  }
  return 1;
}

void Part::InternalNoteOn(uint8_t note, uint8_t velocity) {
  if (!AcceptNote(note)) {
    return;
  }
  // The voicecard protocol sends velocity << 1 (voicecard_tx.cc).
  const uint8_t voice_velocity = velocity << 1;
  uint8_t retrigger_lfos = 0;
  if (settings_.polyphony_mode == POLYPHONY_MONO) {
    mono_allocator_.NoteOn(note, velocity);
    uint16_t tuned_note = TuneNote(note);
    uint8_t legato = mono_allocator_.size() > 1;
    uint8_t pitch_drift = 0;
    for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
      voice(i).Trigger(tuned_note + pitch_drift, voice_velocity, legato);
      pitch_drift += settings_.spread;
    }
    retrigger_lfos = !legato || !settings_.legato;
  } else {
    // Prevent the same note to be allocated twice on two different voices.
    uint8_t voice_index = poly_allocator_.FindActive(note);
    if (voice_index == 0xff) {
      voice_index = poly_allocator_.NoteOn(note);
    }
    if (settings_.polyphony_mode == POLYPHONY_UNISON_2X) {
      if (voice_index < poly_allocator_.size()) {
        voice_index <<= 1;
        uint16_t tuned_note = TuneNote(note);
        voice(voice_index).Trigger(tuned_note, voice_velocity, 0);
        voice(GetNextVoice(voice_index)).Trigger(
            tuned_note + settings_.spread, voice_velocity, 0);
        retrigger_lfos = 1;
      }
    } else {
      if (voice_index < poly_allocator_.size()) {
        uint16_t tuned_note = TuneNote(note);
        voice(voice_index).Trigger(
            tuned_note + voice_index * settings_.spread, voice_velocity, 0);
        retrigger_lfos = 1;
      }
    }
  }

  // A note was played, we can retrigger the LFOs which are synced to the
  // envelopes.
  if (retrigger_lfos) {
    RetriggerLfos();
  }
}

void Part::InternalNoteOff(uint8_t note) {
  if (note == 0xff) {
    return;
  }
  uint8_t retrigger_lfos = 0;
  if (settings_.polyphony_mode == POLYPHONY_MONO) {
    uint8_t top_note = mono_allocator_.most_recent_note().note;
    mono_allocator_.NoteOff(note);
    if (mono_allocator_.size() == 0) {
      // No key is pressed, we trigger the release segment.
      for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
        voice(i).Release();
      }
    } else {
      // We have released the most recent pressed key, but some other keys
      // are still pressed. Retrigger the most recent of them.
      if (top_note == note) {
        uint16_t tuned_note = TuneNote(mono_allocator_.most_recent_note().note);
        uint8_t velocity = mono_allocator_.most_recent_note().velocity & 0x7f;
        uint8_t pitch_drift = 0;
        for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
          voice(i).Trigger(tuned_note + pitch_drift, velocity << 1, 1);
          pitch_drift += settings_.spread;
        }
        retrigger_lfos = !settings_.legato;
      }
    }
  } else {
    uint8_t voice_index = poly_allocator_.NoteOff(note);
    if (settings_.polyphony_mode == POLYPHONY_UNISON_2X) {
      if (voice_index < poly_allocator_.size()) {
        voice_index <<= 1;
        voice(voice_index).Release();
        voice(GetNextVoice(voice_index)).Release();
      }
    } else {
      if (voice_index < poly_allocator_.size()) {
        voice(voice_index).Release();
      }
    }
  }
  if (retrigger_lfos) {
    RetriggerLfos();
  }
}

void Part::UpdateLfos(uint8_t refresh_cycle, bool host_clock, double host_ticks) {
  Random::ScopedState random(*controller_rng_);
  const uint16_t elapsed = midi_clock_tick_duration_;
  if (midi_clock_tick_duration_ != UINT16_MAX) ++midi_clock_tick_duration_;
  if (num_allocated_voices_ == 0) {
    for (uint8_t i = 0; i < kNumLfos; ++i) pulse_cycle_[i] = false;
    return;
  }
  bool first_synced = true;
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    uint8_t shape = patch_.env_lfo[i].shape;
    if (shape >= LFO_WAVEFORM_LAST) {
      shape = LFO_WAVEFORM_TRIANGLE;
    }
    const bool synced = patch_.env_lfo[i].rate < kNumSyncedLfoRates;
    const bool host_synced = host_clock && synced;
    uint8_t new_lfo_value;
    bool cycle_started = false;
    if (host_synced) {
      const uint8_t length = lfo_cycle_length_[i];
      // A one-tick cycle must sweep even in hardware-step mode: holding
      // its single phase would turn the 1/96 division into a DC value.
      const bool sweep = first_synced || smooth_sync_lfos_ || length == 1;
      const auto phase = host_lfo_[i].Evaluate(host_ticks, length, sweep);
      first_synced = false;
      cycle_started = phase.cycle_started;
      new_lfo_value = lfo_[i].RenderAtPhase(shape, phase.phase, phase.refresh_sample);
    } else if (synced && pulse_seen_) {
      const uint8_t length = lfo_cycle_length_[i];
      const bool sweep = first_synced || smooth_sync_lfos_ || length == 1;
      first_synced = false;
      const uint32_t since = elapsed >= pulse_offset_[i] ? elapsed - pulse_offset_[i] : 0;
      // Q16 fraction of one real pulse interval. Clamp below the next
      // boundary during dropout; 65536 is a 32-bit quantity, not a uint16.
      uint32_t fraction = 0;
      if (sweep && pulse_period_)
        fraction = since >= pulse_period_ ? 65535u : (since << 16) / pulse_period_;
      const uint32_t step = lfo_step_[i] % length;
      const uint16_t phase = static_cast<uint16_t>(((step << 16) + fraction) / length);
      cycle_started = pulse_cycle_[i];
      new_lfo_value = lfo_[i].RenderAtPhase(shape, phase, cycle_started);
    } else {
      if (host_clock) host_lfo_[i].Reset();
      new_lfo_value = lfo_[i].Render(shape);
    }
    pulse_cycle_[i] = false;
    // In order to avoid flooding the voicecard with too many LFO messages,
    // LFO2 and LFO3 are refreshed at half the control rate. This makes LFO1
    // better for pseudo-audio rate modulation!
    if ((i == 0) || refresh_cycle) {
      if (new_lfo_value != lfo_previous_values_[i]) {
        for (uint8_t j = 0; j < num_allocated_voices_; ++j) {
          voice(j).set_modulation_source(MOD_SRC_LFO_1 + i, new_lfo_value);
        }
      }
      lfo_previous_values_[i] = new_lfo_value;
    }
    if (patch_.env_lfo[i].retrigger_mode == LFO_SYNC_MODE_MASTER) {
      // One attack per real synchronized cycle crossing; free LFOs
      // retain their original native oscillator wrap detection.
      const bool lfo_looped = synced ? cycle_started : lfo_[i].looped();
      if (lfo_looped) {
        for (uint8_t j = 0; j < num_allocated_voices_; ++j) {
          voice(j).TriggerEnvelope(i, ATTACK);
        }
      }
    }
  }
}

void Part::RetriggerLfos() {
  for (uint8_t i = 0; i < kNumLfos; ++i) {
    if (patch_.env_lfo[i].retrigger_mode == LFO_SYNC_MODE_SLAVE) {
      lfo_[i].set_phase(0);
      lfo_step_[i] = 0;
      if (patch_.env_lfo[i].rate < kNumSyncedLfoRates) {
        if (!pulse_seen_) lfo_step_[i] = lfo_cycle_length_[i] - 1;
        pulse_offset_[i] = midi_clock_tick_duration_;
        pulse_cycle_[i] = false;
      }
      host_lfo_[i].Retrigger();
    }
  }
}

void Part::WritePatchToAllVoices(uint8_t address, uint8_t value) {
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).set_patch_data(address, value);
  }
}

void Part::WritePartDataToAllVoices() {
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    VoiceCard& v = voice(i);
    v.set_part_data(0, settings_.volume);
    v.set_part_data(kPartDataPan, settings_.pan);
    v.set_part_data(5, settings_.legato);
    v.set_part_data(6, settings_.portamento_time);
  }
}

void Part::WriteModulationToAllVoices(uint8_t source, uint8_t value) {
  controller_values_[source] = value;
  for (uint8_t i = 0; i < num_allocated_voices_; ++i) {
    voice(i).set_modulation_source(source, value);
  }
}

}  // namespace plugin
}  // namespace ambika
