#pragma once

#include <atomic>
#include <cassert>
#include <cstdint>
#include <optional>

// No JUCE dependency. All producer/consumer operations remain
// allocation-free and lock-free on supported 64-bit targets. Generation
// transitions still require the caller's existing programTransaction guard.
namespace ambika_plugin
{
class MidiRootMailbox {
public:
    using Word = std::uint64_t;
    using Epoch = std::uint32_t;

    static_assert(std::atomic<Word>::is_always_lock_free,
                  "Program selection requires a lock-free 64-bit atomic");

    // Low 36 bits are selected bank[7], slot[8], root bank[7], slot[7],
    // part mask[6], pending[1]. High 28 bits invalidate delayed writers.
    static constexpr Epoch epochMask = 0x0fffffff;
    static constexpr Word bankMask = 0x7f;
    static constexpr Word slotMask = 0xffull << 7;
    static constexpr Word selectionMask = bankMask | slotMask;
    static constexpr Word pendingFlag = 1ull << 35;
    static constexpr Word pendingMask = ((1ull << 36) - 1) & ~selectionMask;

    struct Request {
        Epoch epoch;
        unsigned bank, slot, parts;
    };

    // Initial epoch argument permits deterministic wrap tests. Production 2.
    explicit MidiRootMailbox(Epoch initial = 2) noexcept
        : state(packEpoch(initial) | (128ull << 7)) {
        assert((initial & 1u) == 0);
    }

    Word snapshot() const noexcept { return state.load(std::memory_order_acquire); }
    static constexpr Epoch generation(Word w) noexcept { return Epoch(w >> 36); }
    static constexpr unsigned bank(Word w) noexcept { return unsigned(w & bankMask); }
    static constexpr unsigned slot(Word w) noexcept { return unsigned((w & slotMask) >> 7); }

    static std::optional<Request> pending(Word w) noexcept {
        if (!(w & pendingFlag)) return {};
        return Request { generation(w), unsigned((w >> 15) & 0x7f),
                         unsigned((w >> 22) & 0x7f), unsigned((w >> 29) & 0x3f) };
    }

    bool selectBank(Epoch epoch, unsigned value) noexcept {
        return value < 128 && selectField(epoch, bankMask, value);
    }
    bool selectRawSlot(Epoch epoch, unsigned value) noexcept {
        return value < 128 && selectField(epoch, slotMask, Word(value) << 7);
    }

    bool publishRoot(Epoch epoch, unsigned value, unsigned parts) noexcept {
        if (value > 128 || parts > 63) return false;
        auto old = snapshot();
        while (accepts(old, epoch))
            if (tryPublishRoot(old, epoch, value, parts)) return true;
        return false;
    }

    // Exposed to exercise a stale CAS deterministically without
    // adding timing hooks to the mailbox. CAS is the linearization point.
    bool tryPublishRoot(Word& old, Epoch epoch, unsigned value,
                        unsigned parts) noexcept {
        if (!accepts(old, epoch) || value > 128 || parts > 63) return false;
        auto next = (old & ~(slotMask | pendingMask)) | (Word(value) << 7);
        if (value != 128)
            next |= pendingFlag | (Word(bank(old)) << 15)
                  | (Word(value) << 22) | (Word(parts) << 29);
        return state.compare_exchange_strong(old, next, std::memory_order_acq_rel);
    }

    // Separate one-shot CAS allows deterministic stale-reader fixtures.
    bool tryClearObserved(Word& old) noexcept {
        if (!(old & pendingFlag) || (generation(old) & 1u)) return false;
        return state.compare_exchange_strong(old, old & ~pendingMask,
                                             std::memory_order_acq_rel);
    }

    // Consume the observed root, not an intervening different root. Unlike
    // the old separate atomic, raw bank/slot changes can cause CAS failure;
    // retry them while the generation and pending payload are identical.
    std::optional<Request> takePending() noexcept {
        auto old = snapshot();
        const auto request = pending(old);
        if (!request || (request->epoch & 1u)) return {};
        const auto original = old;
        do {
            if (tryClearObserved(old)) return request;
        } while ((old & ~selectionMask) == (original & ~selectionMask));
        return {};
    }

    // Generation transitions are serialized by the caller. Prepared rendering
    // keeps admission open. Adding two to the high epoch field preserves all
    // selector and request bits at the same atomic boundary, including at wrap.
    Epoch beginPreparedGeneration() noexcept {
        constexpr Word step = packEpoch(2);
        const auto old = state.fetch_add(step, std::memory_order_acq_rel);
        assert((generation(old) & 1u) == 0);
        return generation(old + step);
    }

    Epoch close(bool resetSelection) noexcept {
        auto old = snapshot();
        Word next;
        do {
            assert((generation(old) & 1u) == 0);
            next = packEpoch(generation(old) + 1u)
                 | (resetSelection ? (128ull << 7) : (old & selectionMask));
        } while (!state.compare_exchange_weak(old, next, std::memory_order_acq_rel));
        return generation(next);
    }

    Epoch reopen() noexcept {
        const auto old = snapshot();
        assert(generation(old) & 1u);
        // Producers cannot alter any field while closed.
        const auto next = packEpoch(generation(old) + 1u) | (old & selectionMask);
        state.store(next, std::memory_order_release);
        return generation(next);
    }

private:
    static constexpr Word packEpoch(Epoch e) noexcept {
        return Word(e & epochMask) << 36;
    }
    static constexpr bool accepts(Word w, Epoch epoch) noexcept {
        return !(epoch & 1u) && generation(w) == epoch;
    }
    bool selectField(Epoch epoch, Word mask, Word value) noexcept {
        auto old = snapshot();
        while (accepts(old, epoch))
            if (state.compare_exchange_weak(old, (old & ~mask) | value,
                                            std::memory_order_acq_rel))
                return true;
        return false;
    }

    std::atomic<Word> state;
};
}
