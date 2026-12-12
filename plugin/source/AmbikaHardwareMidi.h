#pragma once

#include "AmbikaSysEx.h"

#include <optional>

namespace ambika_plugin::stock_ambika
{
    using Patch = std::array<uint8_t, ambika_format::kPatchSize>;
    inline constexpr size_t kResonanceOffset = 17;
    inline constexpr int kMaxResonance = 63;
    inline constexpr int kPartCount = 6;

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

        std::optional<Frame> editResonance (int value, uint64_t now)
        {
            if (! snapshot || (phase != State::ready && phase != State::verified) || ! canRequest (now)
                || value < 0 || value > kMaxResonance || value == (*snapshot)[kResonanceOffset])
                return {};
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
                expected[kResonanceOffset] = requestedValue;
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
        int part = 0;
        uint64_t deadline = 0, quietUntil = 0;
    };

    class ResonanceMonitor
    {
    public:
        std::optional<int> receive (int controller, int value)
        {
            if (value < 0 || value > 127)
                return {};
            switch (controller)
            {
                case 99: addressMsb = value == 0 ? 0 : 128; dataMsb = 0; break;
                case 98: address = addressMsb | value; addressMsb = 0; dataMsb = 0; break;
                case 6: dataMsb = value == 0 ? 0 : 128; break;
                case 100:
                case 101: address = -1; addressMsb = 0; dataMsb = 0; break;
                case 38:
                    if (address == kResonanceOffset && dataMsb == 0 && value <= kMaxResonance)
                        return value;
                    break;
                default: break;
            }
            return {};
        }

    private:
        int address = -1, addressMsb = 0, dataMsb = 0;
    };
}
