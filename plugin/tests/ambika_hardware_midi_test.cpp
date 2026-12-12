#include "AmbikaHardwareMidi.h"

#include <cstdlib>
#include <iostream>
#include <vector>

using namespace ambika_plugin::stock_ambika;

namespace
{
    void require (bool pass, const char* message)
    {
        if (! pass)
        {
            std::cerr << "FAIL: " << message << '\n';
            std::exit (1);
        }
    }

    std::vector<uint8_t> firmwareReply (const Patch& patch, uint8_t alias = 0)
    {
        std::vector<uint8_t> result { 0xf0, 0x00, 0x21, 0x02, 0x00, 0x04, 0x01, alias };
        unsigned sum = 0;
        for (auto byte : patch)
        {
            result.push_back (byte / 16);
            result.push_back (byte % 16);
            sum += byte;
        }
        result.push_back ((sum / 16) % 16);
        result.push_back (sum % 16);
        result.push_back (0xf7);
        return result;
    }

    std::vector<uint8_t> bytes (const std::optional<Frame>& message)
    {
        require (message.has_value(), "expected outgoing MIDI message");
        return { message->bytes.begin(), message->bytes.begin() + message->size };
    }
}

int main()
{
    using State = PatchExchange::State;
    Patch original {};
    for (size_t i = 0; i < original.size(); ++i)
        original[i] = static_cast<uint8_t> (i * 43);
    original[kResonanceOffset] = 27;
    auto edited = original;
    edited[kResonanceOffset] = 28;

    PatchExchange exchange;
    require (! exchange.editParameter (kResonanceOffset, 28, 0), "an unopened session cannot send an edit");
    require (! exchange.read (0, 0) && ! exchange.read (7, 0), "only explicit part aliases 1 through 6");
    const std::vector<uint8_t> request { 0xf0, 0, 0x21, 2, 0, 4, 0x11, 5, 0, 0, 0xf7 };
    require (bytes (exchange.read (5, 0)) == request, "stock part-five request bytes");
    require (! exchange.read (2, 1), "requests are serialized");
    require (! exchange.receive (request, 5) && exchange.state() == State::reading, "request echo is ignored");
    auto corrupt = firmwareReply (original);
    corrupt[corrupt.size() - 2] ^= 1;
    exchange.receive (corrupt, 7);
    corrupt = firmwareReply (original);
    corrupt[8] = 16;
    exchange.receive (corrupt, 8);
    corrupt.pop_back();
    exchange.receive (corrupt, 9);
    require (exchange.state() == State::reading && ! exchange.patch(), "invalid replies never replace the patch");
    exchange.receive (firmwareReply (original, 5), 12);
    require (exchange.state() == State::reading, "stock single patch replies require alias zero");
    exchange.receive (firmwareReply (original), 15);
    require (exchange.state() == State::ready && exchange.patch() == original, "stock reply is decoded byte for byte");
    require (! exchange.receive (firmwareReply (edited), 20) && exchange.patch() == original,
             "duplicate or unsolicited response does not replace the readback");
    require (! exchange.editParameter (kResonanceOffset, 28, 21), "reply quiet period blocks a new transaction");
    require (! exchange.editParameter (kResonanceOffset, -1, 166) && ! exchange.editParameter (kResonanceOffset, 64, 166)
          && ! exchange.editParameter (kResonanceOffset, 27, 166), "invalid and unchanged values do not send MIDI");

    require (bytes (exchange.editParameter (kResonanceOffset, 28, 167)) == request, "explicit edit starts with a fresh read");
    const auto write = exchange.receive (firmwareReply (original), 260);
    require (bytes (write) == firmwareReply (edited, 5), "addressed write changes exactly one byte");
    require (! exchange.receive (bytes (write), 262), "outgoing write echo is ignored");
    require (! exchange.tick (409), "readback waits for the write to clear DIN MIDI");
    require (bytes (exchange.tick (410)) == request, "request verifies the same part");
    exchange.receive (firmwareReply (edited), 505);
    require (exchange.state() == State::verified && exchange.patch() == edited, "byte-exact confirmation");

    require (bytes (exchange.editParameter (kResonanceOffset, 27, 670)) == request, "restore starts with a fresh read");
    require (bytes (exchange.receive (firmwareReply (edited), 750)) == firmwareReply (original, 5), "restore exact original");
    require (bytes (exchange.tick (900)) == request, "restore requests readback");
    exchange.receive (firmwareReply (original), 990);
    require (exchange.state() == State::verified && exchange.patch() == original, "restore verified");

    auto changed = original;
    changed[8] ^= 1;
    exchange.editParameter (kResonanceOffset, 28, 1150);
    require (! exchange.receive (firmwareReply (changed), 1235) && exchange.state() == State::changed,
             "a newer hardware patch cancels the write");
    require (! exchange.editParameter (kResonanceOffset, 28, 1400), "another write requires an explicit new read");
    exchange.read (5, 1410);
    require (! exchange.receive (firmwareReply (original), 2910), "a late reply is refused");
    exchange.tick (2910);
    require (exchange.state() == State::timedOut && ! exchange.patch(), "timeout drops the outstanding transaction");
    exchange.reset (2920);
    require (! exchange.receive (firmwareReply (original), 2930) && exchange.state() == State::idle,
             "cancellation discards a delayed reply");

    exchange.read (5, 3080);
    exchange.receive (firmwareReply (original), 3160);
    exchange.editParameter (kResonanceOffset, 28, 3320);
    exchange.receive (firmwareReply (original), 3390);
    exchange.tick (3540);
    edited[8] ^= 1;
    exchange.receive (firmwareReply (edited), 3620);
    require (exchange.state() == State::mismatch, "a change to any unrelated byte fails verification");

    ParameterMonitor monitor;
    require (! monitor.receive (38, 31), "orphan NRPN value ignored");
    monitor.receive (99, 0);
    monitor.receive (98, 17);
    monitor.receive (6, 0);
    require (monitor.receive (38, 31).value().value == 31 && monitor.receive (38, 32).value().value == 32,
             "monitor supports stock firmware's repeated data entry messages");
    monitor.receive (6, 1);
    require (! monitor.receive (38, 10), "over-range resonance value ignored");
    monitor.receive (100, 127);
    require (! monitor.receive (38, 42), "RPN selection clears the monitor");
    monitor.receive (99, 0);
    monitor.receive (98, 3);
    monitor.receive (6, 1);
    const auto tune = monitor.receive (38, 97);
    require (tune && tune->offset == 3 && tune->value == -31, "decode signed stock NRPN");
    monitor.receive (6, 2);
    require (! monitor.receive (38, 97), "out-of-range high data byte ignored");
    std::cout << "PASS: stock Ambika patch read, addressed edit, verify, restore and NRPN monitor\n";
}
