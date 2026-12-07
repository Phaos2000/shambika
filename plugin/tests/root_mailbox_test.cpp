#include "../source/MidiRootMailbox.h"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>

using M = ambika_plugin::MidiRootMailbox;
static int checks = 0;
static void check(bool ok, const char* detail) {
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << detail << '\n'; std::exit(1); }
}
static bool isRequest(const std::optional<M::Request>& r, M::Epoch e,
                      unsigned b, unsigned s, unsigned p) {
    return r && r->epoch == e && r->bank == b && r->slot == s && r->parts == p;
}

int main() {
    M m;
    auto e = M::generation(m.snapshot());
    check(e == 2 && M::slot(m.snapshot()) == 128 && !M::pending(m.snapshot()), "initial empty");
    check(m.selectBank(e, 17), "select bank");
    auto a = m.snapshot(); // A paused after reading, before its CAS
    check(m.publishRoot(e, 22, 0x15), "B completes");
    check(!m.tryPublishRoot(a, e, 11, 0x2a), "A's stale CAS cannot overwrite B");
    check(M::slot(a) == 22 && isRequest(M::pending(a), e, 17, 22, 0x15), "B coherent");
    check(m.tryPublishRoot(a, e, 11, 0x2a), "A retries and linearizes later");
    auto w = m.snapshot();
    check(M::slot(w) == 11 && isRequest(M::pending(w), e, 17, 11, 0x2a), "A coherent");
    check(isRequest(m.takePending(), e, 17, 11, 0x2a), "consume A exactly");
    check(!m.takePending() && M::slot(m.snapshot()) == 11, "consume does not change selector");

    // Delayed cancellation and converse order. Last successful CAS wins,
    // never a split selector/pending state.
    a = m.snapshot();
    check(m.publishRoot(e, 42, 0x3f), "new root before cancel");
    check(!m.tryPublishRoot(a, e, 128, 0), "stale cancellation cannot split state");
    check(m.tryPublishRoot(a, e, 128, 0), "cancel commits later");
    check(M::slot(m.snapshot()) == 128 && !m.takePending(), "128 cancels pending root");
    a = m.snapshot();
    check(m.publishRoot(e, 128, 0), "repeat cancel");
    check(m.tryPublishRoot(a, e, 127, 63), "later root after identical cancel");
    check(M::slot(m.snapshot()) == 127 && isRequest(m.takePending(), e, 17, 127, 63), "later root wins");

    // Root captures the bank of its actual successful selection. A later raw
    // bank and slot change is distinct; it must not rewrite the pending root.
    a = m.snapshot();
    check(m.selectBank(e, 18), "raw bank after stale root read");
    check(!m.tryPublishRoot(a, e, 7, 3), "bank update invalidates stale capture");
    check(m.tryPublishRoot(a, e, 7, 3), "root retry captures new bank");
    check(m.selectBank(e, 127) && m.selectRawSlot(e, 9), "raw MIDI changes selection");
    w = m.snapshot();
    check(M::bank(w) == 127 && M::slot(w) == 9, "raw MIDI selected fields retained");
    check(isRequest(m.takePending(), e, 18, 7, 3), "later MIDI does not overwrite root event capture");
    check(M::bank(m.snapshot()) == 127 && M::slot(m.snapshot()) == 9, "drain preserves raw selector");
    check(m.publishRoot(e, 0, 0) && isRequest(m.takePending(), e, 127, 0, 0),
          "unsupported bank, zero mask preserved for normal loader");

    // Deterministic drain race: raw writes only change selection fields,
    // so retrying the same observed pending payload is safe. A newer root
    // changes the payload; the stale drain must leave that root untouched.
    check(m.selectBank(e, 19) && m.publishRoot(e, 10, 12), "root before drain race");
    auto drain = m.snapshot();
    check(m.selectBank(e, 20) && m.selectRawSlot(e, 14), "raw writes before drain CAS");
    check(!m.tryClearObserved(drain) && isRequest(M::pending(drain), e, 19, 10, 12),
          "stale drain CAS sees unchanged root but updated selector");
    check(m.tryClearObserved(drain) && M::slot(m.snapshot()) == 14 && M::bank(m.snapshot()) == 20,
          "retrying same observed root does not clear raw selector");
    check(m.publishRoot(e, 15, 2), "root before replacement race");
    drain = m.snapshot();
    check(m.publishRoot(e, 16, 4), "newer root before drain CAS");
    check(!m.tryClearObserved(drain) && isRequest(m.takePending(), e, 20, 16, 4),
          "stale drain cannot remove newer distinct root");

    // Recall / RX generation: delayed roots and raw writers cannot cross.
    a = m.snapshot();
    check(m.publishRoot(e, 66, 17), "pending before recall");
    check(m.close(true) == 3 && !M::pending(m.snapshot()), "recall closes and clears");
    check(!m.tryPublishRoot(a, e, 2, 63) && !m.publishRoot(e, 2, 63)
          && !m.selectBank(3, 0) && !m.selectRawSlot(3, 3), "closed rejects producers");
    check(m.reopen() == 4 && M::slot(m.snapshot()) == 128 && M::bank(m.snapshot()) == 0,
          "recall reset selection and reopen");
    check(!m.publishRoot(e, 3, 63) && !m.selectRawSlot(e, 5) && !m.takePending(),
          "old epoch cannot resurrect pending");
    e = 4;

    // Prepared entry retains the current selection and the independently
    // captured root request in a single transition to the next open epoch.
    check(m.selectBank(e, 26) && m.publishRoot(e, 71, 9), "root before prepared session");
    check(m.selectBank(e, 27) && m.selectRawSlot(e, 14), "raw selection after root");
    a = drain = m.snapshot();
    check(m.beginPreparedGeneration() == 6, "prepared entry advances directly to next open epoch");
    w = m.snapshot();
    check(M::bank(w) == 27 && M::slot(w) == 14 && isRequest(M::pending(w), 6, 26, 71, 9),
          "handoff preserves raw selection and captured request");
    check(!m.tryPublishRoot(a, e, 128, 0) && !m.publishRoot(e, 11, 3)
          && !m.selectBank(e, 9) && !m.selectRawSlot(e, 10) && !m.tryClearObserved(drain),
          "old cancel, root, raw writers and drain cannot cross prepared handoff");
    check(isRequest(m.takePending(), 6, 26, 71, 9) && !m.takePending(),
          "new epoch can consume the preserved root once");

    check(m.publishRoot(6, 13, 4) && m.publishRoot(6, 128, 0)
          && m.beginPreparedGeneration() == 8, "cancel immediately before prepared handoff");
    check(M::slot(m.snapshot()) == 128 && !m.takePending(), "handoff preserves cancellation");
    check(m.publishRoot(8, 13, 4) && m.beginPreparedGeneration() == 10
          && m.publishRoot(10, 128, 0), "cancel immediately after prepared handoff");
    check(M::slot(m.snapshot()) == 128 && !m.takePending(), "new epoch cancellation clears retained root");

    check(m.publishRoot(10, 13, 4) && m.publishRoot(10, 16, 7)
          && m.beginPreparedGeneration() == 12, "replace immediately before prepared handoff");
    check(isRequest(M::pending(m.snapshot()), 12, 27, 16, 7), "handoff retains latest replacement");
    check(m.publishRoot(12, 19, 21) && isRequest(m.takePending(), 12, 27, 19, 21)
          && !m.takePending(), "new epoch replacement supersedes retained root");

    // Full epoch wrap. As with any finite epoch, a token can ABA only after
    // the entire epoch space cycles, not on the immediate wrap boundary.
    M wrap(M::epochMask - 1);
    const auto beforeWrap = wrap.snapshot();
    check(wrap.publishRoot(M::epochMask - 1, 8, 7), "root before wrap");
    check(wrap.beginPreparedGeneration() == 0, "prepared handoff wraps directly to open epoch zero");
    auto stale = beforeWrap;
    check(!wrap.tryPublishRoot(stale, M::epochMask - 1, 77, 63)
          && !wrap.publishRoot(M::epochMask - 1, 77, 63), "pre-wrap token rejected");
    check(isRequest(wrap.takePending(), 0, 0, 8, 7) && wrap.publishRoot(0, 14, 2),
          "preserved root crosses wrap and new generation works");
    M recallWrap(M::epochMask - 1);
    check(recallWrap.publishRoot(M::epochMask - 1, 8, 7) && recallWrap.close(false) == M::epochMask
          && recallWrap.reopen() == 0 && M::slot(recallWrap.snapshot()) == 8 && !recallWrap.takePending(),
          "ordinary closing transition clears the request and preserves selection across wrap");

    // Concurrent root callers with distinct selector/mask pairs. Observer
    // repeatedly checks single snapshots; one selector must never disagree
    // with the pending root, and cancellation never has a pending payload.
    M stress;
    std::atomic<bool> go {false}, bad {false};
    std::atomic<int> done {0};
    auto producer = [&](unsigned value, unsigned mask) {
        while (!go.load(std::memory_order_acquire)) std::this_thread::yield();
        for (int i = 0; i != 20000; ++i) {
            if (!stress.publishRoot(2, value, mask)) bad.store(true);
            if ((i & 31) == 0 && !stress.publishRoot(2, 128, 0)) bad.store(true);
        }
        if (!stress.publishRoot(2, value, mask)) bad.store(true);
        done.fetch_add(1, std::memory_order_release);
    };
    std::thread p1(producer, 11, 7), p2(producer, 79, 55);
    go.store(true, std::memory_order_release);
    int observations = 0;
    while (done.load(std::memory_order_acquire) != 2) {
        const auto x = stress.snapshot();
        const auto r = M::pending(x);
        if (r) {
            if (r->slot != M::slot(x) || r->bank != 0
                || !((r->slot == 11 && r->parts == 7) || (r->slot == 79 && r->parts == 55)))
                bad.store(true);
        } else if (M::slot(x) != 128) bad.store(true);
        ++observations;
    }
    p1.join();
    p2.join();
    check(!bad.load(), "concurrent root snapshots coherent");
    const auto last = stress.snapshot();
    const auto final = stress.takePending();
    check(final && final->slot == M::slot(last) && !stress.takePending(), "final concurrent root consumed");
    std::cout << "PASS " << checks << " checks, " << observations
              << " concurrent observations\n";
}
