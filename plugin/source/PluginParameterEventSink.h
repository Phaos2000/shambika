#pragma once

#include <atomic>
#include <cstddef>
#include <vector>

namespace juce
{
    class AudioProcessorParameter;
}

namespace ambika_plugin
{
    // The host may deliver a cached processor-to-controller update after a
    // newer automation point has already reached the processor. During active
    // processing the audio/flush input queue owns these parameters, whether
    // or not transport is rolling. Controller-only edits still work at rest.
    class VST3NrpnControllerMirrors
    {
    public:
        explicit VST3NrpnControllerMirrors (std::size_t count) : reported (count) {}

        void setProcessing (bool active) noexcept
        {
            processing.store (active, std::memory_order_release);
        }

        void markReported (int index) noexcept
        {
            reported[static_cast<std::size_t> (index)].store (true, std::memory_order_release);
        }

        bool controllerOnly (int index) const noexcept
        {
            return index >= 0 && static_cast<std::size_t> (index) < reported.size()
                && processing.load (std::memory_order_acquire)
                && reported[static_cast<std::size_t> (index)].load (std::memory_order_acquire);
        }

    private:
        std::vector<std::atomic<bool>> reported;
        std::atomic<bool> processing { false };
    };

    // Narrow VST3-wrapper bridge. The generated JUCE wrapper forwards every
    // timestamped parameter point before AudioProcessor::processBlock.
    class VST3ParameterEventSink
    {
    public:
        virtual ~VST3ParameterEventSink() = default;

        // Lifecycle calls are made outside process(). They may prepare storage
        // and immutable banks, or reconcile a completed offline session.
        virtual bool prepareOfflineMidiBank() noexcept = 0;
        virtual bool beginOfflineProcessing() noexcept = 0;
        virtual bool finishOfflineProcessing() noexcept = 0;
        virtual bool offlinePreparationAvailable() const noexcept = 0;

        // Called by the VST3 process/flush path. These functions are bounded,
        // allocation-free ingress only; application happens in processBlock.
        virtual void beginVST3ParameterChanges (bool flush) noexcept = 0;
        virtual void addVST3ParameterPoint (juce::AudioProcessorParameter*,
                                            float normalizedValue,
                                            int sampleOffset) noexcept = 0;

        // Called after processBlock, including when the host omits its output queue.
        virtual void visitRealtimeNrpnOutputs (void* context,
            void (*report) (void*, int parameterIndex, int sampleOffset, float normalizedValue)) noexcept = 0;

        // Marks a deferred listener refresh of this exact parameter on this thread.
        inline static thread_local juce::AudioProcessorParameter* nrpnListenerRefresh = nullptr;

    };
}
