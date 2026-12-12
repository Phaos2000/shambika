#pragma once

#include "AmbikaSysEx.h"

#include <optional>

namespace ambika_plugin::stock_ambika
{
    using Patch = std::array<uint8_t, ambika_format::kPatchSize>;
    inline constexpr int kResonanceOffset = 17;
    inline constexpr int kPartCount = 6;

    struct Parameter
    {
        int offset, minimum, maximum;
        const char* name;

        int decode (uint8_t byte) const { return minimum < 0 && byte >= 128 ? byte - 256 : byte; }
        bool accepts (int value) const { return value >= minimum && value <= maximum; }
    };

    // Scalar fields verified against the stock controller's parameter table.
    inline constexpr std::array parameters {
        Parameter { 3, -64, 64, "Oscillator 1 tune" },
        Parameter { 2, -24, 24, "Oscillator 1 range" },
        Parameter { 7, -64, 64, "Oscillator 2 tune" },
        Parameter { 6, -24, 24, "Oscillator 2 range" },
        Parameter { 13, 0, 63, "Mixer noise" },
        Parameter { 16, 0, 127, "Filter 1 cutoff" },
        Parameter { kResonanceOffset, 0, 63, "Filter 1 resonance" }
    };

    inline const Parameter* findParameter (int offset)
    {
        const auto it = std::find_if (parameters.begin(), parameters.end(),
                                      [offset] (const auto& p) { return p.offset == offset; });
        return it == parameters.end() ? nullptr : &*it;
    }

    struct Frame
    {
        std::array<uint8_t, 11 + 2 * ambika_format::kPatchSize> bytes {};
        size_t size = 0;
    };

    inline Frame patchFrame (int part, const Patch* payload = nullptr)
    {
        Frame result;
        for (auto byte : ambika_format::kSysExHeader)
            result.bytes[result.size++] = byte;
        result.bytes[result.size++] = payload == nullptr ? 0x11 : 0x01;
        result.bytes[result.size++] = static_cast<uint8_t> (part);
        const auto appendByte = [&result] (uint8_t byte)
        {
            result.bytes[result.size++] = byte >> 4;
            result.bytes[result.size++] = byte & 15;
        };
        uint8_t checksum = 0;
        if (payload != nullptr)
            for (auto byte : *payload)
            {
                appendByte (byte);
                checksum = static_cast<uint8_t> (checksum + byte);
            }
        appendByte (checksum);
        result.bytes[result.size++] = 0xf7;
        return result;
    }

    class PatchExchange
    {
    public:
        enum class State { idle, reading, ready, checking, settling, verifying, verified, changed, mismatch, timedOut };

        State state() const { return phase; }
        const std::optional<Patch>& patch() const { return snapshot; }
        bool waiting() const
        {
            return phase == State::reading || phase == State::checking
                || phase == State::settling || phase == State::verifying;
        }
        bool canRequest (uint64_t now) const { return ! waiting() && now >= quietUntil; }

        std::optional<Frame> read (int alias, uint64_t now)
        {
            if (alias < 1 || alias > kPartCount || ! canRequest (now))
                return {};
            part = alias;
            snapshot.reset();
            return request (State::reading, now);
        }

        std::optional<Frame> editParameter (int offset, int value, uint64_t now)
        {
            const auto* parameter = findParameter (offset);
            if (! snapshot || (phase != State::ready && phase != State::verified) || ! canRequest (now)
                || parameter == nullptr || ! parameter->accepts (value)
                || static_cast<uint8_t> (value) == (*snapshot)[offset])
                return {};
            requestedOffset = offset;
            requestedValue = static_cast<uint8_t> (value);
            return request (State::checking, now);
        }

        std::optional<Frame> receive (std::span<const uint8_t> frame, uint64_t now)
        {
            using namespace ambika_format;
            if ((phase != State::reading && phase != State::checking && phase != State::verifying)
                || now >= deadline || frame.size() < 8
                || ! std::equal (kSysExHeader.begin(), kSysExHeader.end(), frame.begin())
                || frame[6] != 1 || frame[7] != 0)
                return {};

            // Stock Storage::ForEachObject sets the standalone patch reply alias to 0,
            // even for a request addressed to a specific part. The write echo keeps its alias.
            Patch observed {};
            if (decodeSysExPayload (frame, observed) != SysExError::none)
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
                expected = observed;
                expected[requestedOffset] = requestedValue;
                phase = State::settling;
                deadline = now + kWriteSettleMs;
                return patchFrame (part, &expected);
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
        std::optional<Frame> request (State next, uint64_t now)
        {
            phase = next;
            deadline = now + kResponseMs;
            return patchFrame (part);
        }

        // A stock patch frame occupies about 75 ms on DIN MIDI at 31.25 kbaud.
        static constexpr uint64_t kWriteSettleMs = 150, kReplyQuietMs = 150, kResponseMs = 1500;
        State phase = State::idle;
        std::optional<Patch> snapshot;
        Patch expected {};
        uint8_t requestedValue = 0;
        int requestedOffset = 0;
        int part = 0;
        uint64_t deadline = 0, quietUntil = 0;
    };

    class ParameterMonitor
    {
    public:
        struct Event { int offset, value; };

        std::optional<Event> receive (int controller, int value)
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
                    if (const auto* parameter = findParameter (address); parameter != nullptr && dataMsb <= 128)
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
