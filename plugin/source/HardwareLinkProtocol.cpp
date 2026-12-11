// Modified 2026 by Phaos: new file, part of Shambika.

#include "HardwareLinkProtocol.h"

#include "parameters.h"
#include "yam_oscillator.h"

#include <algorithm>

namespace ambika_plugin::hwlink
{
    using namespace ambika::plugin;

    namespace
    {
        constexpr uint8_t kHeader[] = { 0xf0, 0x00, 0x21, 0x02, 0x00, 0x04 };

        // The part bytes 0..15 in NRPN order 112..127 (controller/part.h PartData).
        constexpr int kPartByteFields[16] = { PART_VOLUME, PART_OCTAVE, PART_TUNING, PART_SPREAD,
                                              PART_RAGA, PART_LEGATO, PART_PORTAMENTO, PART_ARP_MODE,
                                              PART_ARP_DIRECTION, PART_ARP_OCTAVE, PART_ARP_PATTERN,
                                              PART_ARP_DIVIDER, PART_SEQUENCE_LENGTH,
                                              PART_SEQUENCE_LENGTH + 1, PART_SEQUENCE_LENGTH + 2,
                                              PART_POLYPHONY_MODE };

        struct Tables
        {
            std::vector<int> addressOf;          // parameter index -> NRPN address, -1 none, -2 dump only
            std::array<int, 256> value {};       // address -> parameter index (-1)
            std::array<int, 256> flag {};        // address -> flag parameter index (-1)
            std::array<int, 128> patchParam {};  // patch byte -> parameter index (-1)
            std::array<int, kPartBytes> partParam {};
            std::array<int, kPartBytes> partFlag {};

            Tables()
            {
                value.fill (-1); flag.fill (-1); patchParam.fill (-1); partParam.fill (-1); partFlag.fill (-1);
                const int n = NumParameters();
                addressOf.assign ((size_t) n, -1);
                const auto find = [n] (ParameterTarget target, int address)
                {
                    for (int i = 0; i < n; ++i)
                        if (GetParameter (i).target == target && GetParameter (i).address == address)
                            return i;
                    return -1;
                };
                for (int a = 0; a < 104; ++a)
                    if (const int i = find (TARGET_PATCH, a); i >= 0)
                    {
                        patchParam[(size_t) a] = i;
                        if (a == 30 || a == 38 || a == 46)
                            addressOf[(size_t) i] = -2;  // the firmware ignores these NRPNs
                        else
                        {
                            addressOf[(size_t) i] = a;
                            value[(size_t) a] = i;
                        }
                    }
                for (int b = 0; b < 16; ++b)
                    if (const int i = find (TARGET_PART, kPartByteFields[b]); i >= 0)
                    {
                        addressOf[(size_t) i] = 112 + b;
                        value[(size_t) (112 + b)] = i;
                        partParam[(size_t) b] = i;
                    }
                for (int s = 0; s < 2 * kNumSteps; ++s)
                    if (const int i = find (TARGET_PART, PART_SEQ1_STEP + s); i >= 0)
                    {
                        addressOf[(size_t) i] = 128 + s;
                        value[(size_t) (128 + s)] = i;
                        partParam[(size_t) (16 + s)] = i;
                    }
                // YAM velocity/tracking (patch bytes 104/105 on YAM firmware):
                // no NRPN reaches them, so they go with a patch dump.
                for (const int a : { (int) kPatchYamVelocity, (int) kPatchYamTracking })
                    if (const int i = find (TARGET_PATCH, a); i >= 0)
                        addressOf[(size_t) i] = -2;
                for (int s = 0; s < kNumSteps; ++s)
                {
                    const int note = find (TARGET_PART, PART_PATTERN_NOTE + s);
                    const int gate = find (TARGET_PART, PART_PATTERN_GATE + s);
                    const int velocity = find (TARGET_PART, PART_PATTERN_VELOCITY + s);
                    const int legato = find (TARGET_PART, PART_PATTERN_LEGATO + s);
                    const int a = 160 + 2 * s;
                    for (const auto& [param, address, isFlag] : { std::tuple { note, a, false }, { gate, a, true },
                                                                  { velocity, a + 1, false }, { legato, a + 1, true } })
                    {
                        if (param < 0) continue;
                        addressOf[(size_t) param] = address;
                        (isFlag ? flag : value)[(size_t) address] = param;
                        (isFlag ? partFlag : partParam)[(size_t) (address - 160 + 48)] = param;
                    }
                }
            }
        };

        const Tables& tables()
        {
            static const Tables t;
            return t;
        }

        void pushNibbles (Bytes& out, uint8_t byte)
        {
            out.push_back ((uint8_t) (byte >> 4));
            out.push_back ((uint8_t) (byte & 0x0f));
        }

        uint8_t toByte (int value) { return (uint8_t) (int8_t) std::clamp (value, -128, 255); }

        // The engine value a hardware byte reads as (AmbikaImport's clamping).
        int readByte (int param, uint8_t byte, bool shape, bool yam)
        {
            const auto& info = GetParameter (param);
            int v = shape ? pluginShape (byte, yam) : info.min_value < 0 ? (int) (int8_t) byte : (int) byte;
            if (info.target == TARGET_PART && info.address == PART_POLYPHONY_MODE && v > 3)
                v = 1;
            return std::clamp<int> (v, info.min_value, info.max_value);
        }
    }

    int objectSize (Object type)
    {
        switch (type)
        {
            case kObjPatch: return kPatchBytes;
            case kObjSequence: return 72;
            case kObjPart: return kPartBytes;
            case kObjMulti: return kMultiBytes;
            default: return 0;  // a program is sent as patch + part
        }
    }

    Bytes encodeObject (Object type, uint8_t alias, const uint8_t* data, int size)
    {
        Bytes out (std::begin (kHeader), std::end (kHeader));
        out.push_back ((uint8_t) (type + 1));
        out.push_back (alias);
        uint8_t checksum = 0;
        for (int i = 0; i < size; ++i)
        {
            checksum = (uint8_t) (checksum + data[i]);
            pushNibbles (out, data[i]);
        }
        pushNibbles (out, checksum);
        out.push_back (0xf7);
        return out;
    }

    Bytes encodeRequest (Object type, uint8_t alias)
    {
        Bytes out (std::begin (kHeader), std::end (kHeader));
        out.push_back ((uint8_t) (0x11 + type));
        out.push_back (alias);
        // No data: the firmware still expects the checksum byte pair (0).
        pushNibbles (out, 0);
        out.push_back (0xf7);
        return out;
    }

    bool decode (const Bytes& message, Decoded& out)
    {
        constexpr size_t h = sizeof (kHeader);
        if (message.size() < h + 5 || ! std::equal (std::begin (kHeader), std::end (kHeader), message.begin())
            || message.back() != 0xf7)
            return false;
        out.command = message[h];
        out.argument = message[h + 1];
        const size_t nibbles = message.size() - h - 3;
        if (nibbles % 2 != 0 || nibbles < 2)
            return false;
        const size_t size = nibbles / 2 - 1;
        if (out.command < 0x01 || out.command > 0x05 || (int) size != objectSize ((Object) (out.command - 1)))
            return false;
        out.data.resize (size);
        uint8_t checksum = 0;
        for (size_t i = 0; i < size; ++i)
        {
            const uint8_t hi = message[h + 2 + 2 * i], lo = message[h + 3 + 2 * i];
            if (hi > 15 || lo > 15) return false;
            out.data[i] = (uint8_t) ((hi << 4) | lo);
            checksum = (uint8_t) (checksum + out.data[i]);
        }
        const uint8_t hi = message[h + 2 + 2 * size], lo = message[h + 3 + 2 * size];
        return hi <= 15 && lo <= 15 && (uint8_t) ((hi << 4) | lo) == checksum;
    }

    int nrpnAddress (int parameterIndex)
    {
        const auto& t = tables();
        return parameterIndex >= 0 && parameterIndex < (int) t.addressOf.size()
            ? t.addressOf[(size_t) parameterIndex] : -1;
    }

    uint8_t hardwareShape (int shape, bool yam)
    {
        if (shape < 0) return 0;
        if (! yam)
            return EffectiveOscillatorShape ((uint8_t) shape, false);
        // YAM firmware numbering (the reverse of AmbikaImport's toEngineValues).
        switch (shape)
        {
            case 39: return 1;
            case 38: return 2;
            case 40: return 3;
            case 1: return 38;
            case 41: return 39;
            case 42: return 40;
            case 43: return 41;
            case 44: return 42;
            default: return (uint8_t) std::min (shape, 37);
        }
    }

    int nrpnValue (int address, const int* values, bool yam)
    {
        if (address < 0 || address > 255) return -1;
        const auto& t = tables();
        const int v = t.value[(size_t) address];
        if (v < 0) return -1;
        const auto& info = GetParameter (v);
        int value = values[v];
        if (info.target == TARGET_PATCH && (info.address == 0 || info.address == 4))
            return hardwareShape (value, yam);
        if (info.target == TARGET_PART && info.address == PART_POLYPHONY_MODE)
            value = std::clamp (value, 0, 3);
        if (const int f = t.flag[(size_t) address]; f >= 0)
            return (value & 0x7f) | (values[f] ? 0x80 : 0);
        return toByte (value);
    }

    int pluginShape (uint8_t shape, bool yam)
    {
        if (! yam)
            return shape < kNumWaveforms ? shape : 0;
        constexpr int map[] = { 1, 41, 42, 43, 44 };
        return shape == 1 ? 39 : shape == 2 ? 38 : shape == 3 ? 40
             : shape >= 38 && shape <= 42 ? map[shape - 38]
             : shape <= 37 ? shape : 0;
    }

    bool decodeEdit (int address, int data, bool yam, int& param, int& value, int& flagParam, int& flagValue)
    {
        if (address < 0 || address > 255) return false;
        const auto& t = tables();
        param = t.value[(size_t) address];
        if (param < 0) return false;
        const auto& info = GetParameter (param);
        flagParam = t.flag[(size_t) address];
        if (flagParam >= 0)
        {
            value = std::clamp<int> (data & 0x7f, info.min_value, info.max_value);
            flagValue = (data & 0x80) ? 1 : 0;
            return true;
        }
        if (info.target == TARGET_PATCH && (info.address == 0 || info.address == 4))
            value = pluginShape ((uint8_t) data, yam);
        else
        {
            value = info.min_value < 0 ? (int) (int8_t) data : data;
            if (info.target == TARGET_PART && info.address == PART_POLYPHONY_MODE && value == 4)
                value = 1;  // CHAIN: poly in a plug-in
        }
        value = std::clamp<int> (value, info.min_value, info.max_value);
        return true;
    }

    void encodeNrpn (uint8_t channel, int address, int value, bool sameAddress, Bytes& out)
    {
        const uint8_t cc = (uint8_t) (0xb0 | (channel & 15));
        if (! sameAddress)
        {
            out.insert (out.end(), { cc, 99, (uint8_t) ((address & 0x80) ? 1 : 0) });
            out.insert (out.end(), { cc, 98, (uint8_t) (address & 0x7f) });
        }
        out.insert (out.end(), { cc, 6, (uint8_t) ((value & 0x80) ? 1 : 0) });
        out.insert (out.end(), { cc, 38, (uint8_t) (value & 0x7f) });
    }

    void patchBytes (const int* values, bool yam, const PatchBytes& base, PatchBytes& out)
    {
        out = base;
        const auto& t = tables();
        for (int a = 0; a < 104; ++a)
            if (const int i = t.patchParam[(size_t) a]; i >= 0)
            {
                const bool shape = a == 0 || a == 4;
                // A byte the plug-in reads as the same value stays as it is:
                // out-of-range bytes in hardware programs survive a round trip.
                if (readByte (i, base[(size_t) a], shape, yam) != values[i])
                    out[(size_t) a] = shape ? hardwareShape (values[i], yam) : toByte (values[i]);
            }
        // Bytes 104/105: YAM's velocity and tracking; padding (kept) on stock.
        const auto byIndex = [] (int address)
        {
            for (int i = 0; i < NumParameters(); ++i)
                if (GetParameter (i).target == TARGET_PATCH && GetParameter (i).address == address)
                    return i;
            return -1;
        };
        static const int velocity = byIndex (kPatchYamVelocity), tracking = byIndex (kPatchYamTracking);
        if (yam)
        {
            if (velocity >= 0) out[104] = toByte (values[velocity]);
            if (tracking >= 0) out[105] = toByte (values[tracking]);
        }
    }

    void partBytes (const int* values, const PartBytes& base, PartBytes& out)
    {
        out = base;
        const auto& t = tables();
        for (int b = 0; b < 80; ++b)
        {
            const int i = t.partParam[(size_t) b];
            if (i < 0) continue;
            int v = values[i];
            if (b == 15) v = std::clamp (v, 0, 3);  // polyphony mode
            if (const int f = t.partFlag[(size_t) b]; f >= 0)
            {
                const uint8_t old = base[(size_t) b];
                if (readByte (i, old & 0x7f, false, false) != values[i] || ((old & 0x80) != 0) != (values[f] != 0))
                    out[(size_t) b] = (uint8_t) ((v & 0x7f) | (values[f] ? 0x80 : 0));
            }
            else if (readByte (i, base[(size_t) b], false, false) != values[i])
                out[(size_t) b] = toByte (v);
        }
    }

    MultiBytes initMulti()
    {
        return { 1, 0, 127, 0x15,  2, 0, 127, 0x2a,  3, 0, 127, 0,  4, 0, 127, 0,  5, 0, 127, 0,  6, 0, 127, 0,
                 120, 0, 0, 4,
                 0, 1, 0,  0, 16, 0,  1, 1, 0,  1, 16, 0,  0, 22, 0,  0, 42, 0,  1, 22, 0,  1, 42, 0,
                 0, 0, 0, 0 };
    }
}
