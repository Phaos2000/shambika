// Modified 2026 by Phaos: new file, part of Shambika.

#pragma once

// The messages Shambika exchanges with a real Ambika (controller firmware 1.0,
// controller/midi_dispatcher.h, controller/part.cc and controller/storage.cc):
//
// - NRPN per part, on the part's MIDI channel: CC99 = address bit 7, CC98 =
//   address bits 0-6, CC6 = value bit 7, CC38 = value bits 0-6. Addresses:
//   0..103 patch bytes, 112..127 part bytes 0..15, 128..191 sequence data.
//   The firmware sends the same on each front-panel edit when its MIDI OUT
//   mode is "ctrl", and never echoes NRPN it receives.
// - SysEx F0 00 21 02 00 04, command, argument, data as high/low nibbles,
//   checksum (sum of the data bytes) as two nibbles, F7. Commands 01..05 write
//   a patch, sequence, program, multi or part; 11..15 ask the Ambika to send
//   one. Argument = part 1..6 (0 = the part shown on the Ambika).
//
// Nothing here touches a MIDI port; HardwareLink does.

#include <array>
#include <cstdint>
#include <vector>

namespace ambika_plugin::hwlink
{
    constexpr int kParts = 6;
    constexpr int kPatchBytes = 112;
    constexpr int kPartBytes = 84;
    constexpr int kMultiBytes = 56;

    enum Object : uint8_t
    {
        kObjPatch = 0,
        kObjSequence = 1,
        kObjProgram = 2,
        kObjMulti = 3,
        kObjPart = 4,
    };

    using Bytes = std::vector<uint8_t>;
    using PatchBytes = std::array<uint8_t, kPatchBytes>;
    using PartBytes = std::array<uint8_t, kPartBytes>;
    using MultiBytes = std::array<uint8_t, kMultiBytes>;

    // A complete SysEx message writing an object (alias: part 1..6, 0 = the
    // part shown on the Ambika; the multi uses 0).
    Bytes encodeObject (Object type, uint8_t alias, const uint8_t* data, int size);
    // A request: the Ambika answers with the object (a multi request returns
    // the multi, then the patch and part of all six parts).
    Bytes encodeRequest (Object type, uint8_t alias);

    // The NRPN address of an engine parameter (engine table index), or -1 for
    // the plug-in's own parameters (pan, YAM extension bytes...). Sequencer
    // pattern steps share one address for a value and its flag bit: see
    // nrpnValue().
    int nrpnAddress (int parameterIndex);
    // The 8-bit value sent at an address, from the engine values of a part
    // (engine table order). -1 if the address is not one of ours.
    int nrpnValue (int address, const int* values, bool yam);
    // The four CCs of one edit (status bytes included, 12 bytes). With
    // sameAddress, only the two data CCs (6 bytes), as the firmware does.
    // An edit the Ambika sent: the engine parameter(s) at an address and
    // their engine values (as the plug-in's own NRPN input reads them, with
    // YAM shape numbers translated). flagParam = -1 unless the address holds
    // a sequencer pattern byte. False if the address is not one of ours.
    bool decodeEdit (int address, int data, bool yam, int& param, int& value, int& flagParam, int& flagValue);
    // The plug-in shape for an Ambika shape byte (AmbikaImport's mapping).
    int pluginShape (uint8_t hardware, bool yam);

    void encodeNrpn (uint8_t channel, int address, int value, bool sameAddress, Bytes& out);

    // The Ambika's patch and part bytes for a part's engine values. base
    // supplies the bytes the plug-in has no parameter for (padding, or the
    // last bytes read from the Ambika). yam: the Ambika runs YAM firmware.
    void patchBytes (const int* values, bool yam, const PatchBytes& base, PatchBytes& out);
    void partBytes (const int* values, const PartBytes& base, PartBytes& out);

    // The Ambika's firmware INIT multi (controller/multi.cc), the base when
    // nothing was read from the Ambika yet.
    MultiBytes initMulti();

    // The hardware value range of an oscillator shape: YAM-only shapes become
    // their nearest stock shape on stock firmware, and stock/YAM numbering is
    // translated (AmbikaImport does the reverse).
    uint8_t hardwareShape (int pluginShape, bool yam);

    // Splits a byte stream into complete SysEx messages (F0..F7).
    struct SysExSplitter
    {
        // Calls back with each complete message.
        template <typename Fn>
        void feed (const uint8_t* data, int size, Fn&& onMessage)
        {
            for (int i = 0; i < size; ++i)
            {
                const uint8_t b = data[i];
                if (b == 0xf0) { buffer.clear(); inside = true; }
                if (! inside) continue;
                if (b >= 0x80 && b != 0xf0 && b != 0xf7 && b < 0xf8) { inside = false; buffer.clear(); continue; }
                if (b >= 0xf8) continue;  // real-time bytes may interleave
                buffer.push_back (b);
                if (buffer.size() > 512) { inside = false; buffer.clear(); continue; }
                if (b == 0xf7) { inside = false; onMessage (buffer); buffer.clear(); }
            }
        }
        Bytes buffer;
        bool inside = false;
    };

    // A message's command, argument and decoded data. False if it is not an
    // Ambika object dump or its checksum or size is wrong.
    struct Decoded
    {
        uint8_t command = 0, argument = 0;
        Bytes data;
    };
    bool decode (const Bytes& message, Decoded& out);
    int objectSize (Object type);

    // Assembles the NRPN CCs coming from the Ambika into edits, per channel.
    struct NrpnParser
    {
        // Returns true and sets address/value when a CC completes an edit.
        bool feed (uint8_t channel, uint8_t controller, uint8_t value, int& address, int& data)
        {
            auto& s = state[channel & 15];
            switch (controller)
            {
                case 99: s.addressMsb = value ? 128 : 0; return false;
                case 98: s.address = value | s.addressMsb; s.addressMsb = 0; s.dataMsb = 0; return false;
                case 6: s.dataMsb = value ? 128 : 0; return false;
                case 38:
                    if (s.address < 0) return false;
                    address = s.address;
                    data = value | s.dataMsb;
                    return true;
                default: return false;
            }
        }
        struct State { int address = -1; int addressMsb = 0; int dataMsb = 0; };
        std::array<State, 16> state {};
    };
}
