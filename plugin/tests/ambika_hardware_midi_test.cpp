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

    require (parameters.size() == 117 && ! findParameter (30) && ! findParameter (104),
             "101 editable patch bytes and 16 part parameters, excluding padding");
    PatchExchange part;
    const std::vector<uint8_t> partRequest { 0xf0, 0, 0x21, 2, 0, 4, 0x15, 6, 0, 0, 0xf7 };
    require (bytes (part.read (6, 0, Object::part)) == partRequest, "part data request targets part six");
    part.receive (firmwareReply (original), 5);
    require (part.state() == State::reading, "patch replies cannot satisfy a part data request");
    std::array<uint8_t, ambika_plugin::ambika_format::kPartSize> config {};
    config[2] = 25;
    config.back() = 179;
    const auto response = objectFrame (Object::part, 0, config);
    part.receive ({ response.bytes.data(), response.size }, 20);
    require (part.state() == State::ready && part.patch()->at (2) == 25, "part data decoded");
    require (! part.editParameter (2, 13, 180), "patch parameter cannot edit part data");
    require (bytes (part.editParameter (114, -25, 180)) == partRequest, "signed part tuning preflight");
    const auto partWrite = bytes (part.receive ({ response.bytes.data(), response.size }, 200));
    config[2] = static_cast<uint8_t> (-25);
    const auto target = objectFrame (Object::part, 6, config);
    require (partWrite == std::vector<uint8_t> (target.bytes.begin(), target.bytes.begin() + target.size),
             "part edit preserves sequence data and padding byte for byte");
    require (bytes (part.tick (350)) == partRequest, "part verification targets the same part");
    const auto readback = objectFrame (Object::part, 0, config);
    part.receive ({ readback.bytes.data(), readback.size }, 370);
    require (part.state() == State::verified, "complete part verification");

    using DumpState = DumpExchange::State;
    // The layout below is stock Storage::ForEachObject's response to 0x14.
    auto stockMulti = dumpLayout (Object::multi);
    stockMulti.front().data[24] = 120;
    require (stockMulti.size() == 13 && stockMulti[0].type == Object::multi
          && stockMulti[1].type == Object::patch && stockMulti[1].alias == 1
          && stockMulti[12].type == Object::part && stockMulti[12].alias == 6,
             "multi starts with settings and carries six addressed patch/part pairs");
    const auto stockProgram = dumpLayout (Object::program);
    require (stockProgram.size() == 2 && stockProgram[0].type == Object::patch && stockProgram[0].alias == 0
          && stockProgram[1].type == Object::part && stockProgram[1].alias == 0,
             "program response contains an unaliased patch followed by part data");
    auto sendObject = [] (DumpExchange& dump, const DumpObject& object, uint64_t now)
    {
        const auto frame = objectFrame (object.type, object.alias, std::span (object.data).first (object.size()));
        dump.receive ({ frame.bytes.data(), frame.size }, now);
    };
    DumpExchange dumps;
    const std::vector<uint8_t> multiRequest { 0xf0, 0, 0x21, 2, 0, 4, 0x14, 0, 0, 0, 0xf7 };
    require (bytes (dumps.read (Object::multi, 4, 0)) == multiRequest, "multi request uses the global alias");
    sendObject (dumps, stockMulti.back(), 5);
    require (dumps.state() == DumpState::reading, "an out-of-order frame cannot complete a dump");
    std::vector<uint8_t> backup;
    uint64_t now = 50;
    for (const auto& object : stockMulti)
    {
        sendObject (dumps, object, now += 100);
        const auto reply = objectFrame (object.type, object.alias, std::span (object.data).first (object.size()));
        backup.insert (backup.end(), reply.bytes.begin(), reply.bytes.begin() + reply.size);
    }
    require (dumps.state() == DumpState::ready && dumps.captured() == stockMulti, "multi captures all thirteen messages");
    auto unusableClock = backup;
    const auto zeroBpm = objectFrame (Object::multi, 0, std::array<uint8_t, 56> {});
    std::copy_n (zeroBpm.bytes.begin(), zeroBpm.size, unusableClock.begin());
    require (! dumps.restore (Object::multi, 1, unusableClock, 1700), "valid checksum does not permit an invalid multi clock");
    auto damaged = backup;
    damaged.back() = 0;
    require (! dumps.restore (Object::multi, 1, damaged, 1700), "a malformed file sends no writes");
    require (! dumps.restore (Object::program, 1, backup, 1700), "a different file type sends no writes");
    auto pending = dumps.restore (Object::multi, 4, backup, 1700);
    now = 1700;
    for (const auto& object : stockMulti)
    {
        const auto message = bytes (pending);
        require (message[6] == static_cast<uint8_t> (object.type) && message[7] == object.alias,
                 "multi restore preserves every destination");
        require (! dumps.tick (now + 149), "DIN output is paced");
        pending = dumps.tick (now += 150);
    }
    require (bytes (pending) == multiRequest && dumps.state() == DumpState::verifying, "multi restore begins full verification");
    for (const auto& object : stockMulti)
        sendObject (dumps, object, now += 80);
    require (dumps.state() == DumpState::verified && dumps.captured() == stockMulti,
             "multi restore verifies all settings and all six active parts");

    PatchExchange controls;
    controls.read (5, 0);
    controls.receive (firmwareReply (original), 10);
    auto section = original;
    section[3] = static_cast<uint8_t> (-23);
    section[17] = 43;
    auto invalidSection = section;
    invalidSection[104] ^= 1;
    require (! controls.editControls (invalidSection, 170), "a grouped write cannot change reserved bytes");
    invalidSection = section;
    invalidSection[0] = 255;
    require (! controls.editControls (invalidSection, 170), "a grouped write cannot send an unsupported oscillator");
    require (bytes (controls.editControls (section, 170)) == request, "grouped write uses the selected part preflight");
    require (bytes (controls.receive (firmwareReply (original), 200)) == firmwareReply (section, 5),
             "one grouped write changes only the prepared controls");
    require (bytes (controls.tick (350)) == request, "grouped write requests full verification");
    controls.receive (firmwareReply (section), 370);
    require (controls.state() == State::verified, "grouped controls are verified byte for byte");

    PatchExchange yam;
    yam.read (5, 0);
    yam.receive (firmwareReply (original), 10);
    yam.setFirmware (Firmware::yam, 170);
    require (! yam.patch() && ! yam.editParameter (105, -47, 325), "changing firmware invalidates stale readback");
    yam.read (5, 330);
    yam.receive (firmwareReply (original), 350);
    require (! yam.editParameter (104, -1, 510), "YAM velocity bytes are unsigned");
    require (bytes (yam.editParameter (105, -47, 510)) == request, "YAM tracking uses stock targeted preflight");
    auto yamPatch = original;
    yamPatch[105] = static_cast<uint8_t> (-47);
    require (bytes (yam.receive (firmwareReply (original), 540)) == firmwareReply (yamPatch, 5),
             "YAM tracking changes byte 105 only");
    yam.tick (690);
    yam.receive (firmwareReply (yamPatch), 710);
    require (yam.state() == State::verified, "YAM tracking verifies full patch");
    require (findParameter (18, Firmware::yam)->accepts (3) && ! findParameter (18)->accepts (3),
             "YAM notch mode remains separate from stock");
    require (findParameter (0, Firmware::yam)->accepts (42) && ! findParameter (0)->accepts (42),
             "extended YAM waveforms remain separate from stock");
    ParameterMonitor yamMonitor;
    yamMonitor.receive (99, 0);
    yamMonitor.receive (98, 105);
    yamMonitor.receive (6, 1);
    require (! yamMonitor.receive (38, 81), "stock monitor ignores YAM tracking address");
    const auto yamTracking = yamMonitor.receive (38, 81, Firmware::yam);
    require (yamTracking && yamTracking->offset == 105 && yamTracking->value == -47, "YAM tracking NRPN decoded");

    DumpObject routing { Object::multi, 0 };
    for (int i = 0; i < 6; ++i)
        routing.data[static_cast<size_t> (i * 4)] = static_cast<uint8_t> (i + 1);
    const CardRecall program { Object::program, 3, 25, 127 };
    const auto direct = resolveCardRecall (program, routing);
    require (direct && direct->channel == 3 && direct->bank == 25 && direct->program == 127,
             "program recall uses the selected hardware part's exclusive channel");
    routing.data[4] = 3;
    require (! resolveCardRecall (program, routing), "a shared channel would affect another part");
    routing.data[4] = 0;
    require (! resolveCardRecall (program, routing), "another omni part blocks a targeted recall");
    routing.data[4] = 2;
    routing.data[8] = 0;
    const auto omni = resolveCardRecall (program, routing);
    require (omni && omni->channel == 3, "a single omni part can receive on an unused channel");
    const auto global = resolveCardRecall ({ Object::multi, 3, 0, 1 }, routing);
    require (global && global->bank == 26 && global->program == 1, "global multi recall uses bank 26 plus the card bank");
    require (! resolveCardRecall ({ Object::program, 3, 26, 1 }, routing)
          && ! resolveCardRecall ({ Object::program, 3, 1, 128 }, routing),
             "invalid card locations cannot create a recall");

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
    monitor.receive (99, 0);
    monitor.receive (98, 114);
    monitor.receive (6, 1);
    const auto hardwareTuning = monitor.receive (38, 103);
    require (hardwareTuning && hardwareTuning->offset == 114 && hardwareTuning->value == -25,
             "stock part tuning NRPN is decoded independently of patch tuning");
    std::cout << "PASS: stock Ambika patch and part edit, multi backup and restore, and NRPN monitor\n";
}
