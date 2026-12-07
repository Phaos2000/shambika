#include "engine.h"

#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string_view>

namespace {
using ambika::plugin::Engine;
using Clock = std::chrono::steady_clock;
constexpr int blockSize = 64;
constexpr int stageBlocks = 32;

template<class E>
concept PreparedSwitch = requires(E& engine, typename E::PreparedOversampling& token) {
    { E::PrepareOversampling(4, 48000.0) } -> std::same_as<typename E::PreparedOversampling>;
    { engine.InstallPreparedOversampling(4, token) } -> std::same_as<bool>;
};

struct Timing {
    std::int64_t prepare = 0, critical = 0, retire = 0, total = 0;
};

std::int64_t nanos(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}

// The uncontended mutex represents the processor's callback lock. The interval
// inside it measures just the engine call. No audio thread or DAW runs here.
template<class E>
Timing changeFactor(E& engine, std::mutex& callbackLock, int factor, double rate) {
    Timing timing;
    const auto start = Clock::now();
    if constexpr (PreparedSwitch<E>) {
        auto token = E::PrepareOversampling(factor, rate);
        timing.prepare = nanos(start, Clock::now());
        if (!token) throw std::runtime_error("oversampling preparation failed");
        bool installed;
        {
            std::lock_guard lock(callbackLock);
            const auto begin = Clock::now();
            installed = engine.InstallPreparedOversampling(factor, token);
            timing.critical = nanos(begin, Clock::now());
        }
        if (!installed) throw std::runtime_error("oversampling installation failed");
        const auto retireStart = Clock::now();
        token.reset();
        timing.retire = nanos(retireStart, Clock::now());
    } else {
        std::lock_guard lock(callbackLock);
        const auto begin = Clock::now();
        engine.SetOversampling(factor);
        timing.critical = nanos(begin, Clock::now());
    }
    timing.total = nanos(start, Clock::now());
    return timing;
}

struct AudioBlock {
    std::array<std::array<float, blockSize>, 14> channels{};
    std::array<float*, 12> direct{};

    AudioBlock() {
        for (std::size_t i = 0; i < direct.size(); ++i)
            direct[i] = channels[i + 2].data();
    }

    void render(Engine& engine) {
        engine.Render(channels[0].data(), channels[1].data(), blockSize, direct.data());
    }
};

void reportStage(Engine& engine, AudioBlock& audio, int rate, const char* name,
                 int factor, const Timing& timing) {
    if (engine.oversampling() != factor || engine.latency_samples() < 0)
        throw std::runtime_error("unexpected factor or latency");
    std::uint64_t hash = UINT64_C(14695981039346656037);
    bool mainSound = false, directSound = false;
    for (int block = 0; block < stageBlocks; ++block) {
        audio.render(engine);
        for (std::size_t channel = 0; channel < audio.channels.size(); ++channel) {
            for (float sample : audio.channels[channel]) {
                if (!std::isfinite(sample)) throw std::runtime_error("non-finite audio");
                (channel < 2 ? mainSound : directSound) |= sample != 0.0f;
                hash = (hash ^ std::bit_cast<std::uint32_t>(sample)) * UINT64_C(1099511628211);
            }
        }
    }
    int active = 0;
    for (int i = 0; i < 6; ++i)
        active += engine.voice(i).gate() && engine.voice_level(i) != 0;
    if (active != 6 || !mainSound || !directSound)
        throw std::runtime_error("expected six held voices and audio on main and direct outputs");

    std::cout << (PreparedSwitch<Engine> ? "prepared" : "synchronous") << ',' << rate << ',' << name
              << ',' << factor << ',' << stageBlocks * blockSize << ',' << active << ',' << engine.latency_samples()
              << ',' << std::hex << std::setfill('0') << std::setw(16) << hash << std::dec
              << ',' << timing.prepare << ',' << timing.critical << ',' << timing.retire << ',' << timing.total << '\n';
}
} // namespace

int main(int argc, char** argv) {
    int rate = 0;
    if (argc == 2) {
        const std::string_view input(argv[1]);
        const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rate);
        if (parsed.ec != std::errc{} || parsed.ptr != input.data() + input.size()) rate = 0;
    }
    if (rate != 44100 && rate != 48000 && rate != 96000) {
        std::cerr << "usage: live_oversampling_check 44100|48000|96000\n";
        return 2;
    }
    try {
        avrlib::Random::Seed(0x21);
        auto engine = std::make_unique<Engine>();
        engine->Init(rate);
        engine->SetDirectOutputs(0x15); // Voices 1,3,5 on direct outputs, 2,4,6 on main.
        for (int note : {48, 52, 55, 60, 64, 67}) engine->NoteOn(0, note, 100);
        AudioBlock audio;
        for (int i = 0; i < (rate / 4 + blockSize - 1) / blockSize; ++i) audio.render(*engine);

        std::mutex callbackLock;
        std::cout << "api,rate,stage,factor,frames,active,latency_samples,audio_hash,prepare_ns,critical_ns,retire_ns,total_ns\n";
        reportStage(*engine, audio, rate, "initial", 2, {});
        reportStage(*engine, audio, rate, "up", 4, changeFactor(*engine, callbackLock, 4, rate));
        reportStage(*engine, audio, rate, "down", 2, changeFactor(*engine, callbackLock, 2, rate));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
