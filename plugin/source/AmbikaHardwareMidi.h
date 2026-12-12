#pragma once

#include "AmbikaSysEx.h"

#include <optional>
#include <vector>

namespace ambika_plugin::stock_ambika
{
    using Patch = std::array<uint8_t, ambika_format::kPatchSize>;
    inline constexpr int kResonanceOffset = 17;
    inline constexpr int kPartCount = 6;

    enum class Firmware { stock, yam };

    enum class Object : uint8_t { patch = 1, sequence = 2, program = 3, multi = 4, part = 5 };

    struct Parameter
    {
        int offset, minimum, maximum;
        const char* name;

        int decode (uint8_t byte) const { return minimum < 0 && byte >= 128 ? byte - 256 : byte; }
        bool accepts (int value) const { return value >= minimum && value <= maximum; }
        Object object() const { return offset >= (int) ambika_format::kPatchSize ? Object::part : Object::patch; }
        size_t payloadOffset() const { return object() == Object::part ? offset - ambika_format::kPatchSize : offset; }
    };

    // Scalar fields verified against the stock controller's parameter table.
    inline constexpr std::array parameters {
        Parameter { 0, 0, 37, "Oscillator 1 waveform" },
        Parameter { 1, 0, 127, "Oscillator 1 parameter" },
        Parameter { 2, -24, 24, "Oscillator 1 range" },
        Parameter { 3, -64, 64, "Oscillator 1 tune" },
        Parameter { 4, 0, 37, "Oscillator 2 waveform" },
        Parameter { 5, 0, 127, "Oscillator 2 parameter" },
        Parameter { 6, -24, 24, "Oscillator 2 range" },
        Parameter { 7, -64, 64, "Oscillator 2 tune" },
        Parameter { 8, 0, 63, "Mixer balance" },
        Parameter { 9, 0, 5, "Mixer crossmod" },
        Parameter { 10, 0, 63, "Mixer crossmod amount" },
        Parameter { 11, 0, 10, "Sub oscillator waveform" },
        Parameter { 12, 0, 63, "Sub oscillator level" },
        Parameter { 13, 0, 63, "Mixer noise" },
        Parameter { 14, 0, 63, "Mixer fuzz" },
        Parameter { 15, 0, 31, "Mixer crush" },
        Parameter { 16, 0, 127, "Filter 1 cutoff" },
        Parameter { 17, 0, 63, "Filter 1 resonance" },
        Parameter { 18, 0, 2, "Filter 1 mode" },
        Parameter { 19, 0, 127, "Filter 2 cutoff" },
        Parameter { 20, 0, 63, "Filter 2 resonance" },
        Parameter { 21, 0, 2, "Filter 2 mode" },
        Parameter { 22, 0, 63, "Envelope 2 to filter" },
        Parameter { 23, 0, 63, "LFO 2 to filter" },
        Parameter { 24, 0, 127, "Envelope 1 attack" },
        Parameter { 25, 0, 127, "Envelope 1 decay" },
        Parameter { 26, 0, 127, "Envelope 1 sustain" },
        Parameter { 27, 0, 127, "Envelope 1 release" },
        Parameter { 28, 0, 19, "LFO 1 waveform" },
        Parameter { 29, 0, 142, "LFO 1 rate" },
        Parameter { 31, 0, 2, "LFO 1 trigger" },
        Parameter { 32, 0, 127, "Envelope 2 attack" },
        Parameter { 33, 0, 127, "Envelope 2 decay" },
        Parameter { 34, 0, 127, "Envelope 2 sustain" },
        Parameter { 35, 0, 127, "Envelope 2 release" },
        Parameter { 36, 0, 19, "LFO 2 waveform" },
        Parameter { 37, 0, 142, "LFO 2 rate" },
        Parameter { 39, 0, 2, "LFO 2 trigger" },
        Parameter { 40, 0, 127, "Envelope 3 attack" },
        Parameter { 41, 0, 127, "Envelope 3 decay" },
        Parameter { 42, 0, 127, "Envelope 3 sustain" },
        Parameter { 43, 0, 127, "Envelope 3 release" },
        Parameter { 44, 0, 19, "LFO 3 waveform" },
        Parameter { 45, 0, 142, "LFO 3 rate" },
        Parameter { 47, 0, 2, "LFO 3 trigger" },
        Parameter { 48, 0, 3, "Voice LFO waveform" },
        Parameter { 49, 0, 127, "Voice LFO rate" },
        Parameter { 50, 0, 24, "Modulation 1 source" },
        Parameter { 51, 0, 18, "Modulation 1 destination" },
        Parameter { 52, -63, 63, "Modulation 1 amount" },
        Parameter { 53, 0, 24, "Modulation 2 source" },
        Parameter { 54, 0, 18, "Modulation 2 destination" },
        Parameter { 55, -63, 63, "Modulation 2 amount" },
        Parameter { 56, 0, 24, "Modulation 3 source" },
        Parameter { 57, 0, 18, "Modulation 3 destination" },
        Parameter { 58, -63, 63, "Modulation 3 amount" },
        Parameter { 59, 0, 24, "Modulation 4 source" },
        Parameter { 60, 0, 18, "Modulation 4 destination" },
        Parameter { 61, -63, 63, "Modulation 4 amount" },
        Parameter { 62, 0, 24, "Modulation 5 source" },
        Parameter { 63, 0, 18, "Modulation 5 destination" },
        Parameter { 64, -63, 63, "Modulation 5 amount" },
        Parameter { 65, 0, 24, "Modulation 6 source" },
        Parameter { 66, 0, 18, "Modulation 6 destination" },
        Parameter { 67, -63, 63, "Modulation 6 amount" },
        Parameter { 68, 0, 24, "Modulation 7 source" },
        Parameter { 69, 0, 18, "Modulation 7 destination" },
        Parameter { 70, -63, 63, "Modulation 7 amount" },
        Parameter { 71, 0, 24, "Modulation 8 source" },
        Parameter { 72, 0, 18, "Modulation 8 destination" },
        Parameter { 73, -63, 63, "Modulation 8 amount" },
        Parameter { 74, 0, 24, "Modulation 9 source" },
        Parameter { 75, 0, 18, "Modulation 9 destination" },
        Parameter { 76, -63, 63, "Modulation 9 amount" },
        Parameter { 77, 0, 24, "Modulation 10 source" },
        Parameter { 78, 0, 18, "Modulation 10 destination" },
        Parameter { 79, -63, 63, "Modulation 10 amount" },
        Parameter { 80, 0, 24, "Modulation 11 source" },
        Parameter { 81, 0, 18, "Modulation 11 destination" },
        Parameter { 82, -63, 63, "Modulation 11 amount" },
        Parameter { 83, 0, 24, "Modulation 12 source" },
        Parameter { 84, 0, 18, "Modulation 12 destination" },
        Parameter { 85, -63, 63, "Modulation 12 amount" },
        Parameter { 86, 0, 24, "Modulation 13 source" },
        Parameter { 87, 0, 18, "Modulation 13 destination" },
        Parameter { 88, -63, 63, "Modulation 13 amount" },
        Parameter { 89, 0, 24, "Modulation 14 source" },
        Parameter { 90, 0, 18, "Modulation 14 destination" },
        Parameter { 91, -63, 63, "Modulation 14 amount" },
        Parameter { 92, 0, 30, "Modifier 1 input 1" },
        Parameter { 93, 0, 30, "Modifier 1 input 2" },
        Parameter { 94, 0, 10, "Modifier 1 operator" },
        Parameter { 95, 0, 30, "Modifier 2 input 1" },
        Parameter { 96, 0, 30, "Modifier 2 input 2" },
        Parameter { 97, 0, 10, "Modifier 2 operator" },
        Parameter { 98, 0, 30, "Modifier 3 input 1" },
        Parameter { 99, 0, 30, "Modifier 3 input 2" },
        Parameter { 100, 0, 10, "Modifier 3 operator" },
        Parameter { 101, 0, 30, "Modifier 4 input 1" },
        Parameter { 102, 0, 30, "Modifier 4 input 2" },
        Parameter { 103, 0, 10, "Modifier 4 operator" },
        Parameter { 112, 0, 127, "Part volume" },
        Parameter { 113, -2, 2, "Part octave" },
        Parameter { 114, -127, 127, "Part tuning" },
        Parameter { 115, 0, 40, "Part tuning spread" },
        Parameter { 116, 0, 31, "Part raga" },
        Parameter { 117, 0, 1, "Part legato" },
        Parameter { 118, 0, 63, "Part portamento" },
        Parameter { 119, 0, 2, "Part arp/seq mode" },
        Parameter { 120, 0, 5, "Part arp direction" },
        Parameter { 121, 1, 4, "Part arp octave" },
        Parameter { 122, 0, 21, "Part arp pattern" },
        Parameter { 123, 0, 14, "Part arp grid" },
        Parameter { 124, 1, 32, "Part sequence 1 length" },
        Parameter { 125, 1, 32, "Part sequence 2 length" },
        Parameter { 126, 1, 32, "Part pattern length" },
        Parameter { 127, 0, 4, "Part polyphony mode" }
    };

    // bjoeri/ambika d110867 extends waveform and filter mode bounds
    // and assigns patch offsets 104 and 105 to velocity and tracking.
    inline constexpr auto yamParameters = []
    {
        std::array<Parameter, parameters.size() + 2> result {};
        for (size_t i = 0; i < parameters.size(); ++i)
        {
            auto field = parameters[i];
            if (field.offset == 0 || field.offset == 4)
                field.maximum = 42;
            else if (field.offset == 18 || field.offset == 21)
                field.maximum = 3;
            result[i] = field;
        }
        result[parameters.size()] = { 104, 0, 63, "Filter cutoff velocity" };
        result[parameters.size() + 1] = { 105, -63, 63, "Filter cutoff tracking" };
        return result;
    }();

    inline std::span<const Parameter> parametersFor (Firmware firmware)
    {
        return firmware == Firmware::yam ? std::span<const Parameter> (yamParameters)
                                         : std::span<const Parameter> (parameters);
    }

    inline const Parameter* findParameter (int offset, Firmware firmware = Firmware::stock)
    {
        const auto fields = parametersFor (firmware);
        const auto it = std::find_if (fields.begin(), fields.end(),
                                      [offset] (const auto& p) { return p.offset == offset; });
        return it == fields.end() ? nullptr : &*it;
    }

    struct Frame
    {
        std::array<uint8_t, 11 + 2 * ambika_format::kPatchSize> bytes {};
        size_t size = 0;
    };

    inline Frame objectFrame (Object object, int part, std::span<const uint8_t> payload = {})
    {
        Frame result;
        if (payload.size() > ambika_format::kPatchSize)
            return result;
        for (auto byte : ambika_format::kSysExHeader)
            result.bytes[result.size++] = byte;
        result.bytes[result.size++] = static_cast<uint8_t> (object) + (payload.empty() ? 0x10 : 0);
        result.bytes[result.size++] = static_cast<uint8_t> (part);
        const auto appendByte = [&result] (uint8_t byte)
        {
            result.bytes[result.size++] = byte >> 4;
            result.bytes[result.size++] = byte & 15;
        };
        uint8_t checksum = 0;
        for (auto byte : payload)
        {
            appendByte (byte);
            checksum = static_cast<uint8_t> (checksum + byte);
        }
        appendByte (checksum);
        result.bytes[result.size++] = 0xf7;
        return result;
    }

    inline Frame patchFrame (int part, const Patch* payload = nullptr)
    {
        return objectFrame (Object::patch, part, payload == nullptr ? std::span<const uint8_t>() : std::span<const uint8_t> (*payload));
    }

    class PatchExchange
    {
    public:
        enum class State { idle, reading, ready, checking, settling, verifying, verified, changed, mismatch, timedOut };

        State state() const { return phase; }
        Object object() const { return target; }
        void setFirmware (Firmware value, uint64_t now)
        {
            if (firmware != value)
            {
                reset (now);
                firmware = value;
            }
        }
        const std::optional<Patch>& patch() const { return snapshot; }
        bool waiting() const
        {
            return phase == State::reading || phase == State::checking
                || phase == State::settling || phase == State::verifying;
        }
        bool canRequest (uint64_t now) const { return ! waiting() && now >= quietUntil; }

        std::optional<Frame> read (int alias, uint64_t now, Object object = Object::patch)
        {
            if (alias < 1 || alias > kPartCount || ! canRequest (now)
                || (object != Object::patch && object != Object::part))
                return {};
            part = alias;
            target = object;
            snapshot.reset();
            return request (State::reading, now);
        }

        std::optional<Frame> editParameter (int offset, int value, uint64_t now)
        {
            const auto* parameter = findParameter (offset, firmware);
            if (! snapshot || parameter == nullptr || parameter->object() != target || ! parameter->accepts (value))
                return {};
            auto candidate = *snapshot;
            candidate[parameter->payloadOffset()] = static_cast<uint8_t> (value);
            return editControls (candidate, now);
        }

        std::optional<Frame> editControls (const Patch& candidate, uint64_t now)
        {
            if (! snapshot || (phase != State::ready && phase != State::verified) || ! canRequest (now)
                || candidate == *snapshot)
                return {};
            const int base = target == Object::part ? static_cast<int> (ambika_format::kPatchSize) : 0;
            for (size_t i = 0; i < candidate.size(); ++i)
            {
                if (candidate[i] == (*snapshot)[i])
                    continue;
                const auto* field = findParameter (base + static_cast<int> (i), firmware);
                if (i >= payloadSize() || field == nullptr || field->object() != target || ! field->accepts (field->decode (candidate[i])))
                    return {};
            }
            expected = candidate;
            return request (State::checking, now);
        }

        std::optional<Frame> receive (std::span<const uint8_t> frame, uint64_t now)
        {
            using namespace ambika_format;
            if ((phase != State::reading && phase != State::checking && phase != State::verifying)
                || now >= deadline || frame.size() < 8
                || ! std::equal (kSysExHeader.begin(), kSysExHeader.end(), frame.begin())
                || frame[6] != static_cast<uint8_t> (target) || frame[7] != 0)
                return {};

            // Stock Storage::ForEachObject sets the single-object reply alias to 0,
            // even for a request addressed to a specific part. The write echo keeps its alias.
            Patch observed {};
            if (decodeSysExPayload (frame, std::span (observed).first (payloadSize())) != SysExError::none)
                return {};
            quietUntil = now + kReplyQuietMs;

            if (phase == State::checking)
            {
                if (observed != *snapshot)
                {
                    snapshot = observed;
                    phase = State::changed;
                    return {};
                }
                phase = State::settling;
                deadline = now + kWriteSettleMs;
                return objectFrame (target, part, std::span (expected).first (payloadSize()));
            }

            snapshot = observed;
            phase = phase == State::reading ? State::ready : observed == expected ? State::verified : State::mismatch;
            return {};
        }

        std::optional<Frame> tick (uint64_t now)
        {
            if (! waiting() || now < deadline)
                return {};
            if (phase == State::settling)
                return request (State::verifying, now);
            reset (now);
            phase = State::timedOut;
            return {};
        }

        void reset (uint64_t now)
        {
            phase = State::idle;
            snapshot.reset();
            quietUntil = now + kReplyQuietMs;
        }

    private:
        size_t payloadSize() const { return target == Object::part ? ambika_format::kPartSize : ambika_format::kPatchSize; }

        std::optional<Frame> request (State next, uint64_t now)
        {
            phase = next;
            deadline = now + kResponseMs;
            return objectFrame (target, part);
        }

        // A stock patch frame occupies about 75 ms on DIN MIDI at 31.25 kbaud.
        static constexpr uint64_t kWriteSettleMs = 150, kReplyQuietMs = 150, kResponseMs = 1500;
        State phase = State::idle;
        std::optional<Patch> snapshot;
        Patch expected {};
        Object target = Object::patch;
        Firmware firmware = Firmware::stock;
        int part = 0;
        uint64_t deadline = 0, quietUntil = 0;
    };

    inline size_t objectSize (Object object)
    {
        using namespace ambika_format;
        switch (object)
        {
            case Object::patch: return kPatchSize;
            case Object::sequence: return kSequenceSize;
            case Object::part: return kPartSize;
            case Object::multi: return kMultiSize;
            case Object::program: break;
        }
        return 0;
    }

    struct DumpObject
    {
        Object type;
        int alias;
        Patch data {};
        bool operator== (const DumpObject&) const = default;
        size_t size() const { return objectSize (type); }
    };

    struct CardRecall
    {
        Object kind;
        int part, bank, slot;

        bool valid() const
        {
            return (kind == Object::program || kind == Object::multi) && part >= 1 && part <= kPartCount
                && bank >= 0 && bank < 26 && slot >= 0 && slot <= 127;
        }
    };

    struct CardRecallAddress { int channel, bank, program; };

    inline std::optional<CardRecallAddress> resolveCardRecall (CardRecall recall, const DumpObject& multi)
    {
        if (! recall.valid() || multi.type != Object::multi || multi.alias != 0)
            return {};
        // The controller selects a whole multi on any channel for bank 26–51.
        if (recall.kind == Object::multi)
            return CardRecallAddress { 1, recall.bank + 26, recall.slot };

        // Program Change affects every part with the selected channel or Omni.
        // Address the target only when the fresh multi proves it is the sole recipient.
        std::array<int, kPartCount> channels {};
        for (size_t i = 0; i < channels.size(); ++i)
        {
            channels[i] = multi.data[4 * i];
            if (channels[i] > 16)
                return {};
        }
        const auto part = static_cast<size_t> (recall.part - 1);
        for (int channel = 1; channel <= 16; ++channel)
        {
            if (channels[part] != channel && channels[part] != 0)
                continue;
            const auto listeners = std::count_if (channels.begin(), channels.end(),
                                                 [channel] (int value) { return value == 0 || value == channel; });
            if (listeners == 1)
                return CardRecallAddress { channel, recall.bank, recall.slot };
        }
        return {};
    }

    // Stock request replies have an ordered shape. Only multi child frames carry part aliases.
    inline std::vector<DumpObject> dumpLayout (Object type)
    {
        if (type == Object::program)
            return { { Object::patch, 0 }, { Object::part, 0 } };
        std::vector<DumpObject> result { { type, 0 } };
        if (type == Object::multi)
            for (int part = 1; part <= kPartCount; ++part)
            {
                result.push_back ({ Object::patch, part });
                result.push_back ({ Object::part, part });
            }
        return result;
    }

    inline bool decodeObject (std::span<const uint8_t> frame, DumpObject& object)
    {
        if (frame.size() != 11 + 2 * object.size()
            || ! std::equal (ambika_format::kSysExHeader.begin(), ambika_format::kSysExHeader.end(), frame.begin())
            || frame[6] != static_cast<uint8_t> (object.type) || frame[7] != object.alias)
            return false;
        return ambika_format::decodeSysExPayload (frame, std::span (object.data).first (object.size()))
            == ambika_format::SysExError::none;
    }

    inline std::optional<std::vector<DumpObject>> parseDump (Object type, std::span<const uint8_t> file)
    {
        auto layout = dumpLayout (type);
        for (auto& object : layout)
        {
            const size_t frameSize = 11 + 2 * object.size();
            if (frameSize > file.size() || ! decodeObject (file.first (frameSize), object))
                return {};
            // The controller indexes a groove table and divides by BPM in Multi::Touch.
            if (object.type == Object::multi && (object.data[24] == 0 || object.data[25] > 5))
                return {};
            file = file.subspan (frameSize);
        }
        if (! file.empty())
            return {};
        return layout;
    }

    inline Frame dumpFrame (const DumpObject& object, int selectedPart)
    {
        const int alias = object.type == Object::multi ? 0 : object.alias > 0 ? object.alias : selectedPart;
        return objectFrame (object.type, alias, std::span (object.data).first (object.size()));
    }

    class DumpExchange
    {
    public:
        enum class State { idle, reading, ready, sending, verifying, verified, mismatch, timedOut };
        State state() const { return phase; }
        bool waiting() const { return phase == State::reading || phase == State::sending || phase == State::verifying; }
        bool canRequest (uint64_t now) const { return ! waiting() && now >= quietUntil; }
        const std::vector<DumpObject>& captured() const { return observed; }

        std::optional<Frame> read (Object type, int part, uint64_t now)
        {
            if (waiting() || now < quietUntil || part < 1 || part > kPartCount)
                return {};
            target = part;
            kind = type;
            expected.clear();
            return beginRead (State::reading, now);
        }

        std::optional<Frame> restore (Object type, int part, std::span<const uint8_t> file, uint64_t now)
        {
            if (waiting() || now < quietUntil || part < 1 || part > kPartCount)
                return {};
            auto parsed = parseDump (type, file);
            if (! parsed)
                return {};
            expected = std::move (*parsed);
            target = part;
            kind = type;
            phase = State::sending;
            cursor = 0;
            deadline = now;
            return tick (now);
        }

        void receive (std::span<const uint8_t> frame, uint64_t now)
        {
            if ((phase != State::reading && phase != State::verifying) || now >= deadline
                || ! decodeObject (frame, observed[cursor]))
                return;
            if (++cursor == observed.size())
            {
                quietUntil = now + kFrameGap;
                phase = phase == State::reading ? State::ready
                                               : observed == expected ? State::verified : State::mismatch;
            }
        }

        std::optional<Frame> tick (uint64_t now)
        {
            if (! waiting() || now < deadline)
                return {};
            if (phase == State::sending)
            {
                if (cursor == expected.size())
                    return beginRead (State::verifying, now);
                deadline = now + kFrameGap;
                return dumpFrame (expected[cursor++], target);
            }
            reset (now);
            phase = State::timedOut;
            return {};
        }

        void reset (uint64_t now)
        {
            observed.clear();
            expected.clear();
            quietUntil = now + kFrameGap;
            phase = State::idle;
        }

    private:
        Frame beginRead (State next, uint64_t now)
        {
            observed = dumpLayout (kind);
            cursor = 0;
            phase = next;
            deadline = now + 4500;
            return objectFrame (kind, kind == Object::multi ? 0 : target);
        }

        // The longest stock frame takes approximately 75 ms over DIN MIDI.
        static constexpr uint64_t kFrameGap = 150;
        State phase = State::idle;
        Object kind = Object::patch;
        int target = 1;
        size_t cursor = 0;
        uint64_t deadline = 0, quietUntil = 0;
        std::vector<DumpObject> observed, expected;
    };

    class ParameterMonitor
    {
    public:
        struct Event { int offset, value; };

        std::optional<Event> receive (int controller, int value, Firmware firmware = Firmware::stock)
        {
            if (value < 0 || value > 127)
                return {};
            switch (controller)
            {
                case 99: addressMsb = value << 7; address = -1; dataMsb = 0; break;
                case 98: address = addressMsb | value; dataMsb = 0; break;
                case 6: dataMsb = value << 7; break;
                case 100:
                case 101: address = -1; addressMsb = 0; dataMsb = 0; break;
                case 38:
                    if (const auto* parameter = findParameter (address, firmware); parameter != nullptr && dataMsb <= 128)
                    {
                        const int decoded = parameter->decode (static_cast<uint8_t> (dataMsb | value));
                        if (parameter->accepts (decoded))
                            return Event { address, decoded };
                    }
                    break;
                default: break;
            }
            return {};
        }

    private:
        int address = -1, addressMsb = 0, dataMsb = 0;
    };
}
