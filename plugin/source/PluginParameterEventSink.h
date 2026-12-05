#pragma once

namespace juce
{
    class AudioProcessorParameter;
}

namespace ambika_plugin
{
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
    };
}
