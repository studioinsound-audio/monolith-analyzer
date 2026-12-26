#pragma once

#include "dsp/AnalyzerEngine.h"
#include "dsp/InterInstanceBus.h"
#include "dsp/SpectrumAnalyzer.h"
#include "state/Localization.h"
#include "state/PluginState.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

namespace obelisk::analyzer
{
class MonolithAnalyzerAudioProcessor : public juce::AudioProcessor
{
public:
    MonolithAnalyzerAudioProcessor();
    ~MonolithAnalyzerAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MONOLITH ANALYZER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // UI / Test control & telemetry API (non-audio thread)
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const state::AnalyzerParamPointers& getParamPointers() const noexcept { return paramPtrs; }

    dsp::MeterSnapshot getMeterSnapshot() const noexcept { return engine.getSnapshot(); }
    int copyLoudnessHistory(float* dest, int maxPoints) const noexcept { return engine.copyLoudnessHistory(dest, maxPoints); }

    void drainAudioForSpectrum(float scopePersistence01);
    dsp::SpectrumAnalyzer& getSpectrumAnalyzer() noexcept { return spectrumAnalyzer; }
    const dsp::SpectrumAnalyzer& getSpectrumAnalyzer() const noexcept { return spectrumAnalyzer; }

    bool loadReferenceAudioFile(const juce::File& file);
    void clearReferenceAudioFile();

    // Narrow-band Ctrl+Drag sweep audition (lock-free audio atomics)
    void setSweepAudition(bool active, float freqHz, float q) noexcept;
    bool isSweepAuditionActive() const noexcept { return atomicSweepActive.load(std::memory_order_relaxed); }
    float getSweepFreqHz() const noexcept { return atomicSweepFreqHz.load(std::memory_order_relaxed); }
    float getSweepQ() const noexcept { return atomicSweepQ.load(std::memory_order_relaxed); }

    // Cross-instance Multi-Track IPC sharing (up to 6 simultaneous subgroups)
    static constexpr int kMaxIpcPeers = dsp::InterInstanceBus::kMaxWatchedPeers;

    uint64_t getIpcInstanceId() const noexcept { return ipcInstanceId; }
    void setTrackDisplayName(const juce::String& name);
    juce::String getTrackDisplayName() const;
    int getTrackColorIndex() const noexcept { return ipcColorIndex; }
    void setTrackColorIndex(int idx);
    void setEditorOpen(bool open);

    std::vector<dsp::InterInstanceBus::PeerInfo> listIpcPeers() const;
    bool copyIpcPeerCurve(uint64_t peerId, dsp::SpectrumAnalyzer::CurveArray& outRawCurve, double& outSr) const;

    void setIpcWatchedPeers(const std::vector<uint64_t>& peerIds);
    std::vector<uint64_t> getIpcWatchedPeers() const;
    bool toggleIpcWatchedPeer(uint64_t peerId);
    void clearIpcWatchedPeers();
    void setPeerDisplayColor(uint64_t peerId, int colorIdx);
    void syncPendingIpcReconnects();

    // A/B instant visual/mode comparison
    void selectAbSlot(int slot); // 0=A, 1=B
    int getActiveAbSlot() const noexcept { return activeAbSlot; }

    void resetPeakHold(int channelIndex) noexcept { engine.resetPeakHold(channelIndex); }
    void resetOver(int channelIndex) noexcept { engine.resetOver(channelIndex); }
    void resetAllMeters();

    void setActiveTab(int tabIdx) noexcept { activeTab.store(std::clamp(tabIdx, 0, 2), std::memory_order_relaxed); }
    int getActiveTab() const noexcept { return activeTab.load(std::memory_order_relaxed); }

    void setShowTooltips(bool show) noexcept { showTooltips.store(show, std::memory_order_relaxed); }
    bool getShowTooltips() const noexcept { return showTooltips.load(std::memory_order_relaxed); }

    double getPreparedSampleRate() const noexcept { return preparedSampleRate.load(std::memory_order_relaxed); }
    int getPreparedBlockSize() const noexcept { return preparedBlockSize.load(std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState apvts;
    state::AnalyzerParamPointers paramPtrs {};

    dsp::AnalyzerEngine engine;
    dsp::SpectrumAnalyzer spectrumAnalyzer;

    void drainAudioForIpcBackground();

    juce::SharedResourcePointer<dsp::InterInstanceBus> ipcBus;
    uint64_t ipcInstanceId = 0;
    juce::String trackDisplayName;
    int ipcColorIndex = 0;
    std::atomic<bool> editorOpen { false };
    std::vector<uint64_t> watchedIpcPeerIds;
    juce::StringArray pendingAutoReconnectNames;

    std::array<juce::ValueTree, 2> abSnapshots {};
    std::array<int, 2> abActiveTab { 0, 0 };
    int activeAbSlot = 0;
    bool abInitialized = false;

    std::vector<float> drainBufL;
    std::vector<float> drainBufR;
    std::vector<float> bgDrainBufL;
    std::vector<float> bgDrainBufR;

    std::atomic<bool> atomicSweepActive { false };
    std::atomic<float> atomicSweepFreqHz { 1000.0f };
    std::atomic<float> atomicSweepQ { 4.0f };

    std::atomic<double> preparedSampleRate { 48000.0 };
    std::atomic<int> preparedBlockSize { 512 };
    std::atomic<bool> pendingSpectrumPrepare { false };
    std::atomic<bool> pendingSpectrumReset { false };
    mutable juce::CriticalSection spectrumStateLock; // Non-audio lock only (UI / host state serialization)
    std::atomic<int> activeTab { 0 };
    std::atomic<bool> showTooltips { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MonolithAnalyzerAudioProcessor)
};
} // namespace obelisk::analyzer
