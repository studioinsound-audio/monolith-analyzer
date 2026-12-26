#include "PluginProcessor.h"
#include "state/ParameterIds.h"
#include <algorithm>

namespace obelisk::analyzer
{
MonolithAnalyzerAudioProcessor::MonolithAnalyzerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "MonolithAnalyzerState", state::PluginState::createParameterLayout()),
      drainBufL(4096, 0.0f),
      drainBufR(4096, 0.0f),
      bgDrainBufL(4096, 0.0f),
      bgDrainBufR(4096, 0.0f)
{
    paramPtrs = state::PluginState::bindPointers(apvts);
    engine.prepare(48000.0, 512, 2);
    spectrumAnalyzer.prepare(48000.0);

    ipcInstanceId = ipcBus->registerInstance("Track", [this] { drainAudioForIpcBackground(); });
    ipcColorIndex = static_cast<int>((ipcInstanceId - 1) % static_cast<uint64_t>(dsp::InterInstanceBus::kColorCount));
    trackDisplayName = "Track " + juce::String(ipcInstanceId);
    ipcBus->setInstanceName(ipcInstanceId, trackDisplayName);
    ipcBus->setInstanceColor(ipcInstanceId, ipcColorIndex);
}

MonolithAnalyzerAudioProcessor::~MonolithAnalyzerAudioProcessor()
{
    if (ipcInstanceId != 0)
        ipcBus->unregisterInstance(ipcInstanceId);
}

void MonolithAnalyzerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const double safeSr = std::clamp(sampleRate, 22050.0, 384000.0);
    const int safeBlock = std::max(1, samplesPerBlock);
    preparedSampleRate.store(safeSr, std::memory_order_release);
    preparedBlockSize.store(safeBlock, std::memory_order_release);

    const int channels = std::max(1, getTotalNumInputChannels());
    engine.prepare(safeSr, safeBlock, channels);
    pendingSpectrumPrepare.store(true, std::memory_order_release);
}

void MonolithAnalyzerAudioProcessor::releaseResources()
{
    engine.reset();
}

void MonolithAnalyzerAudioProcessor::reset()
{
    engine.reset();
    pendingSpectrumReset.store(true, std::memory_order_release);
}

bool MonolithAnalyzerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;
    if (mainIn != mainOut)
        return false;
    return mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo();
}

void MonolithAnalyzerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    const int vuChoice = (paramPtrs.vuRef != nullptr)
                             ? static_cast<int>(paramPtrs.vuRef->load(std::memory_order_relaxed))
                             : 1;
    engine.setVuReferenceDb(state::getVuRefDbFromChoice(vuChoice));

    const bool useTp = (paramPtrs.truePeakOn == nullptr)
                       || (paramPtrs.truePeakOn->load(std::memory_order_relaxed) >= 0.5f);
    engine.setUseTruePeak(useTp);

    // K-System scales enforce fixed 600 ms RMS integration, otherwise respect meterIntegration
    const int scaleIdx = (paramPtrs.peakScale != nullptr)
                             ? static_cast<int>(paramPtrs.peakScale->load(std::memory_order_relaxed))
                             : 2;
    const bool isKSystem = (scaleIdx >= 4 && scaleIdx <= 6);
    float rmsMs = 300.0f;
    if (isKSystem)
    {
        rmsMs = 600.0f;
    }
    else if (paramPtrs.meterIntegration != nullptr)
    {
        const int mIdx = static_cast<int>(paramPtrs.meterIntegration->load(std::memory_order_relaxed));
        rmsMs = (mIdx == 1) ? 600.0f : (mIdx == 2 ? 150.0f : 300.0f);
    }
    engine.setRmsIntegrationMs(rmsMs);

    auto audition = state::PluginState::readAuditionState(paramPtrs);
    audition.sweepActive = atomicSweepActive.load(std::memory_order_relaxed);
    audition.sweepFreqHz = atomicSweepFreqHz.load(std::memory_order_relaxed);
    audition.sweepQ = atomicSweepQ.load(std::memory_order_relaxed);

    engine.processBlock(buffer, audition);
}

void MonolithAnalyzerAudioProcessor::drainAudioForSpectrum(float scopePersistence01)
{
    const auto rtaCfg = state::PluginState::readRtaConfig(paramPtrs);
    const auto specCfg = state::PluginState::readSpectrogramConfig(paramPtrs);

    const juce::ScopedLock sl(spectrumStateLock);

    if (pendingSpectrumPrepare.exchange(false, std::memory_order_acq_rel))
    {
        spectrumAnalyzer.prepare(preparedSampleRate.load(std::memory_order_acquire));
        pendingSpectrumReset.store(false, std::memory_order_release);
    }
    else if (pendingSpectrumReset.exchange(false, std::memory_order_acq_rel))
    {
        spectrumAnalyzer.reset();
    }

    // Drain up to 2 chunks (max 8192 samples). If FIFO grew excessively (> 16384),
    // drop stale frames first so multi-instance recovery after pauses stays instant.
    int totalPulled = 0;
    for (int iter = 0; iter < 16; ++iter)
    {
        const int pulled = engine.pullStereoFromFifo(drainBufL.data(), drainBufR.data(),
                                                     static_cast<int>(drainBufL.size()));
        if (pulled <= 0)
            break;

        totalPulled += pulled;
        if (iter >= 2 && totalPulled > 8192)
            continue;

        spectrumAnalyzer.pushStereoSamples(drainBufL.data(), drainBufR.data(), pulled,
                                           rtaCfg, specCfg, scopePersistence01);
        if (totalPulled >= 8192)
            break;
    }

    if (totalPulled > 0)
    {
        if (ipcInstanceId != 0)
            ipcBus->publishCurve(ipcInstanceId, spectrumAnalyzer.getLiveRawCurve(), preparedSampleRate.load(std::memory_order_acquire), true);
    }
    else
    {
        spectrumAnalyzer.syncRtaConfigIfChanged(rtaCfg);
    }
}

void MonolithAnalyzerAudioProcessor::drainAudioForIpcBackground()
{
    if (editorOpen.load(std::memory_order_acquire))
        return;

    const juce::ScopedLock sl(spectrumStateLock);
    if (editorOpen.load(std::memory_order_acquire))
        return;

    if (pendingSpectrumPrepare.exchange(false, std::memory_order_acq_rel))
    {
        spectrumAnalyzer.prepare(preparedSampleRate.load(std::memory_order_acquire));
        pendingSpectrumReset.store(false, std::memory_order_release);
    }
    else if (pendingSpectrumReset.exchange(false, std::memory_order_acq_rel))
    {
        spectrumAnalyzer.reset();
    }

    int lastPulled = 0;
    int totalPulled = 0;
    for (int iter = 0; iter < 16; ++iter)
    {
        const int pulled = engine.pullStereoFromFifo(bgDrainBufL.data(), bgDrainBufR.data(),
                                                     static_cast<int>(bgDrainBufL.size()));
        if (pulled <= 0)
            break;
        lastPulled = pulled;
        totalPulled += pulled;
        if (totalPulled >= 8192)
            break;
    }

    if (lastPulled > 0)
    {
        spectrumAnalyzer.pushStereoSamplesForIpcOnly(bgDrainBufL.data(), bgDrainBufR.data(), lastPulled);
        if (ipcInstanceId != 0)
            ipcBus->publishCurve(ipcInstanceId, spectrumAnalyzer.getLiveRawCurve(), preparedSampleRate.load(std::memory_order_acquire), true);
    }
    else if (ipcInstanceId != 0)
    {
        ipcBus->decayIdlePeer(ipcInstanceId);
    }
}

bool MonolithAnalyzerAudioProcessor::loadReferenceAudioFile(const juce::File& file)
{
    const juce::ScopedLock sl(spectrumStateLock);
    return spectrumAnalyzer.analyzeAudioFile(file);
}

void MonolithAnalyzerAudioProcessor::clearReferenceAudioFile()
{
    const juce::ScopedLock sl(spectrumStateLock);
    spectrumAnalyzer.clearReferenceCurve();
}

void MonolithAnalyzerAudioProcessor::setSweepAudition(bool active, float freqHz, float q) noexcept
{
    atomicSweepFreqHz.store(std::clamp(freqHz, 15.0f, 22000.0f), std::memory_order_relaxed);
    atomicSweepQ.store(std::clamp(q, 0.5f, 24.0f), std::memory_order_relaxed);
    atomicSweepActive.store(active, std::memory_order_relaxed);
}

void MonolithAnalyzerAudioProcessor::setTrackDisplayName(const juce::String& name)
{
    trackDisplayName = name.trim().isNotEmpty() ? name.trim().substring(0, 24) : ("Track " + juce::String(ipcInstanceId));
    if (ipcInstanceId != 0)
        ipcBus->setInstanceName(ipcInstanceId, trackDisplayName);
}

juce::String MonolithAnalyzerAudioProcessor::getTrackDisplayName() const
{
    return trackDisplayName;
}

void MonolithAnalyzerAudioProcessor::setTrackColorIndex(int idx)
{
    ipcColorIndex = ((idx % dsp::InterInstanceBus::kColorCount) + dsp::InterInstanceBus::kColorCount)
                    % dsp::InterInstanceBus::kColorCount;
    if (ipcInstanceId != 0)
        ipcBus->setInstanceColor(ipcInstanceId, ipcColorIndex);
}

void MonolithAnalyzerAudioProcessor::setEditorOpen(bool open)
{
    editorOpen.store(open, std::memory_order_release);
    if (ipcInstanceId != 0)
        ipcBus->setEditorOpen(ipcInstanceId, open);
}

std::vector<dsp::InterInstanceBus::PeerInfo> MonolithAnalyzerAudioProcessor::listIpcPeers() const
{
    return ipcBus->listPeers(ipcInstanceId);
}

bool MonolithAnalyzerAudioProcessor::copyIpcPeerCurve(uint64_t peerId,
                                                      dsp::SpectrumAnalyzer::CurveArray& outRawCurve,
                                                      double& outSr) const
{
    return ipcBus->copyPeerCurve(peerId, outRawCurve, outSr);
}

void MonolithAnalyzerAudioProcessor::setIpcWatchedPeers(const std::vector<uint64_t>& peerIds)
{
    std::vector<uint64_t> clean;
    clean.reserve(static_cast<size_t>(kMaxIpcPeers));
    for (uint64_t pid : peerIds)
    {
        if (pid == 0 || pid == ipcInstanceId)
            continue;
        if (std::find(clean.begin(), clean.end(), pid) != clean.end())
            continue;
        clean.push_back(pid);
        if (static_cast<int>(clean.size()) >= kMaxIpcPeers)
            break;
    }
    {
        const juce::ScopedLock sl(spectrumStateLock);
        watchedIpcPeerIds = clean;
    }
    if (ipcInstanceId != 0)
        ipcBus->setWatchedPeers(ipcInstanceId, clean);
}

std::vector<uint64_t> MonolithAnalyzerAudioProcessor::getIpcWatchedPeers() const
{
    const auto livePeers = ipcBus->listPeers(ipcInstanceId);
    std::vector<uint64_t> active;
    {
        const juce::ScopedLock sl(spectrumStateLock);
        for (uint64_t id : watchedIpcPeerIds)
        {
            const bool alive = std::any_of(livePeers.begin(), livePeers.end(),
                                           [id](const auto& p) { return p.id == id; });
            if (alive)
                active.push_back(id);
        }
    }
    return active;
}

bool MonolithAnalyzerAudioProcessor::toggleIpcWatchedPeer(uint64_t peerId)
{
    if (peerId == 0 || peerId == ipcInstanceId)
        return false;

    auto current = getIpcWatchedPeers();
    if (auto it = std::find(current.begin(), current.end(), peerId); it != current.end())
    {
        current.erase(it);
        setIpcWatchedPeers(current);
        return true;
    }

    if (static_cast<int>(current.size()) >= kMaxIpcPeers)
        return false;

    current.push_back(peerId);
    setIpcWatchedPeers(current);
    return true;
}

void MonolithAnalyzerAudioProcessor::clearIpcWatchedPeers()
{
    {
        const juce::ScopedLock sl(spectrumStateLock);
        watchedIpcPeerIds.clear();
        pendingAutoReconnectNames.clear();
    }
    if (ipcInstanceId != 0)
        ipcBus->setWatchedPeers(ipcInstanceId, {});
}

void MonolithAnalyzerAudioProcessor::setPeerDisplayColor(uint64_t peerId, int colorIdx)
{
    if (peerId == ipcInstanceId)
        setTrackColorIndex(colorIdx);
    else if (peerId != 0)
        ipcBus->setInstanceColor(peerId, colorIdx);
}

void MonolithAnalyzerAudioProcessor::syncPendingIpcReconnects()
{
    juce::StringArray pending;
    std::vector<uint64_t> current;
    {
        const juce::ScopedLock sl(spectrumStateLock);
        if (pendingAutoReconnectNames.isEmpty())
            return;
        pending = pendingAutoReconnectNames;
        current = watchedIpcPeerIds;
    }

    const auto peers = listIpcPeers();
    juce::StringArray remaining;
    bool changed = false;

    for (const auto& name : pending)
    {
        if (static_cast<int>(current.size()) >= kMaxIpcPeers)
            break;

        bool matched = false;
        for (const auto& p : peers)
        {
            if (p.name.equalsIgnoreCase(name))
            {
                if (std::find(current.begin(), current.end(), p.id) == current.end())
                {
                    current.push_back(p.id);
                    changed = true;
                }
                matched = true;
                break;
            }
        }
        if (!matched)
            remaining.add(name);
    }

    {
        const juce::ScopedLock sl(spectrumStateLock);
        pendingAutoReconnectNames = remaining;
        if (changed)
            watchedIpcPeerIds = current;
    }
    if (changed && ipcInstanceId != 0)
        ipcBus->setWatchedPeers(ipcInstanceId, current);
}

void MonolithAnalyzerAudioProcessor::selectAbSlot(int slot)
{
    const int target = std::clamp(slot, 0, 1);
    if (!abInitialized)
    {
        abSnapshots[0] = apvts.copyState();
        abSnapshots[1] = abSnapshots[0].createCopy();
        abActiveTab[0] = activeTab.load(std::memory_order_relaxed);
        abActiveTab[1] = abActiveTab[0];
        abInitialized = true;
    }

    if (target == activeAbSlot)
        return;

    abSnapshots[static_cast<size_t>(activeAbSlot)] = apvts.copyState();
    abActiveTab[static_cast<size_t>(activeAbSlot)] = activeTab.load(std::memory_order_relaxed);

    activeAbSlot = target;
    activeTab.store(std::clamp(abActiveTab[static_cast<size_t>(target)], 0, 2), std::memory_order_relaxed);
    const auto& nextTree = abSnapshots[static_cast<size_t>(target)];
    if (nextTree.isValid())
        apvts.replaceState(nextTree.createCopy());
}

void MonolithAnalyzerAudioProcessor::resetAllMeters()
{
    engine.resetPeakHold(-1);
    engine.resetOver(-1);
    engine.resetLoudness();

    const juce::ScopedLock sl(spectrumStateLock);
    spectrumAnalyzer.clearAvgMax();
    spectrumAnalyzer.clearSpectrogram();
    spectrumAnalyzer.clearLiveCurves();
}

void MonolithAnalyzerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    state::StateSnapshot extra;
    extra.activeTab = activeTab.load(std::memory_order_relaxed);
    extra.showTooltips = showTooltips.load(std::memory_order_relaxed);
    extra.trackDisplayName = trackDisplayName;
    extra.ipcColorIndex = ipcColorIndex;

    const auto peers = listIpcPeers();
    {
        const juce::ScopedLock sl(spectrumStateLock);
        for (uint64_t wid : watchedIpcPeerIds)
        {
            for (const auto& p : peers)
            {
                if (p.id == wid && !extra.ipcWatchedNames.contains(p.name))
                {
                    extra.ipcWatchedNames.add(p.name);
                    break;
                }
            }
            if (extra.ipcWatchedNames.size() >= kMaxIpcPeers)
                break;
        }
        for (const auto& pending : pendingAutoReconnectNames)
        {
            if (extra.ipcWatchedNames.size() >= kMaxIpcPeers)
                break;
            if (!extra.ipcWatchedNames.contains(pending))
                extra.ipcWatchedNames.add(pending);
        }

        if (spectrumAnalyzer.hasReferenceCurve())
        {
            extra.hasReference = true;
            extra.refName = spectrumAnalyzer.getReferenceName();
            extra.refCurve = spectrumAnalyzer.getReferenceCurve();
            extra.refP15Curve = spectrumAnalyzer.getReferenceP15Curve();
            extra.refP85Curve = spectrumAnalyzer.getReferenceP85Curve();
        }
        if (spectrumAnalyzer.isAvgCaptured())
        {
            extra.hasCapturedAvg = true;
            extra.capturedAvgCurve = spectrumAnalyzer.getAvgMaxCurve();
        }
    }

    state::PluginState::saveToBinary(apvts, extra, destData);
}

void MonolithAnalyzerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    state::StateSnapshot extra;
    if (!state::PluginState::loadFromBinary(apvts, data, sizeInBytes, extra))
        return;

    activeTab.store(extra.activeTab, std::memory_order_relaxed);
    showTooltips.store(extra.showTooltips, std::memory_order_relaxed);
    setTrackDisplayName(extra.trackDisplayName);
    if (extra.ipcColorIndex >= 0)
        setTrackColorIndex(extra.ipcColorIndex);

    {
        const juce::ScopedLock sl(spectrumStateLock);
        pendingAutoReconnectNames = extra.ipcWatchedNames;
        watchedIpcPeerIds.clear();

        if (extra.hasReference)
            spectrumAnalyzer.setReferenceCurves(extra.refCurve, extra.refP15Curve, extra.refP85Curve, extra.refName);
        else
            spectrumAnalyzer.clearReferenceCurve();

        if (extra.hasCapturedAvg)
            spectrumAnalyzer.setCapturedCurve(extra.capturedAvgCurve);
        else
            spectrumAnalyzer.releaseCapture();
    }

    syncPendingIpcReconnects();
    engine.reset();
}
} // namespace obelisk::analyzer
