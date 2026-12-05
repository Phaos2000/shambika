// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Editable parameters of the synth, with the ranges and value names of the
// Ambika controller UI (controller/parameter.cc and controller/resources.cc).
//
// This table is the single source of truth: the engine clamps incoming patch
// bytes with it, and the plug-in builds its host parameters from it.

#ifndef AMBIKA_PLUGIN_PARAMETERS_H_
#define AMBIKA_PLUGIN_PARAMETERS_H_

#include <stdint.h>

#include "common/patch.h"
#include "part.h"

namespace ambika {
namespace plugin {

// Patch padding bytes 104 and 105 (the voicecard ignores them) held the
// filter model and its variant in earlier versions: 1..8 the Surge XT
// filters, 9 Ripples in Milkman's fork. Only the Ambika SVF remains, so both
// bytes are cleared whenever a patch is loaded or edited: such presets play
// with the SVF and keep their filter mode, cutoff and resonance. The numbers
// stay reserved and are never reused.
static const uint8_t kPatchRetiredFilterModel = 104;
static const uint8_t kPatchRetiredFilterVariant = 105;
// Internal extension bytes; hardware YAM bytes 104/105 are translated explicitly.
static const uint8_t kPatchYamVelocity = 106;
static const uint8_t kPatchYamTracking = 107;

enum ParameterTarget {
  TARGET_PATCH,  // address = byte offset into struct Patch
  TARGET_PART,   // address = PartField
};

enum PartField {
  PART_VOLUME,
  PART_OCTAVE,
  PART_TUNING,
  PART_SPREAD,
  PART_LEGATO,
  PART_PORTAMENTO,
  PART_POLYPHONY_MODE,
  PART_PAN,
  // Arpeggiator and sequencer.
  PART_ARP_MODE,
  PART_ARP_DIRECTION,
  PART_ARP_OCTAVE,
  PART_ARP_PATTERN,
  PART_ARP_DIVIDER,
  PART_SEQUENCE_LENGTH,               // + sequence (0..2)
  PART_SEQ1_STEP = 16,                // + step (0..15)
  PART_SEQ2_STEP = PART_SEQ1_STEP + kNumSteps,
  PART_PATTERN_NOTE = PART_SEQ2_STEP + kNumSteps,
  PART_PATTERN_VELOCITY = PART_PATTERN_NOTE + kNumSteps,
  PART_PATTERN_GATE = PART_PATTERN_VELOCITY + kNumSteps,
  PART_PATTERN_LEGATO = PART_PATTERN_GATE + kNumSteps,
  PART_FIELD_LAST = PART_PATTERN_LEGATO + kNumSteps,
  // After the sequence fields: not in the hardware's sequence object.
  PART_RAGA = PART_FIELD_LAST,
};

// Value names of the arpeggiator rhythms: "x" where a step plays, e.g.
// "x.x. xxx. x.x. x.xx".
const char* ArpeggiatorPatternName(int pattern);

struct ParameterInfo {
  const char* id;     // Stable identifier, used in saved host state.
  const char* name;   // Display name.
  const char* group;  // Section of the UI.
  ParameterTarget target;
  uint8_t address;
  int16_t min_value;  // Signed parameters store two's complement bytes.
  int16_t max_value;
  int16_t default_value;
  // Value names for enumerated parameters (max - min + 1 entries), or null.
  const char* const* choices;
};

int NumParameters();
const ParameterInfo& GetParameter(int index);

// Clamps a patch byte to the range of the parameter stored at that address.
// Bytes that no parameter uses (padding, the unused filter 2) are passed
// through unchanged; the voicecard never reads them.
uint8_t ClampPatchByte(uint8_t address, uint8_t value);

// The controller's default patch (init_patch in controller/part.cc).
const Patch& DefaultPatch();

// Reads/writes a part setting by field.
int GetPartField(const PartSettings& settings, uint8_t field);
void SetPartField(PartSettings* settings, uint8_t field, int value);

}  // namespace plugin
}  // namespace ambika

#endif  // AMBIKA_PLUGIN_PARAMETERS_H_
