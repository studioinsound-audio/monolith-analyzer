#include "AnalyzerEngine.h"
#include <algorithm>

namespace obelisk::analyzer::dsp
{
AnalyzerEngine::AnalyzerEngine()
    : fifoL(static_cast<size_t>(kFifoCapacity), 0.0f),
      fifoR(static_cast<size_t>(kFifoCapacity), 0.0f)
{
}

void AnalyzerEngine::prepare(double newSampleRate, int /*maxBlockSize*/, int numChannels) noexcept
{
    sampleRate = std::clamp(newSampleRate, 22050.0, 384000.0);
    loudnessMeter.prepare(sampleRate);
    levelMeter.prepare(sampleRate);
    auditionFilter.prepare(sampleRate, std::max(1, numChannels));
    reset();
}

void AnalyzerEngine::reset() noexcept
{
    loudnessMeter.reset();
    levelMeter.reset();
    auditionFilter.reset();
    audioFifo.reset();
    std::fill(fifoL.begin(), fifoL.end(), 0.0f);
    std::fill(fifoR.begin(), fifoR.end(), 0.0f);
    pendingPeakHoldReset.store(-2, std::memory_order_relaxed);
    pendingOverReset.store(-2, std::memory_order_relaxed);
    pendingLoudnessReset.store(false, std::memory_order_relaxed);
    publishAtomics(false);
}

void AnalyzerEngine::setVuReferenceDb(float refDb) noexcept
{
    atomicVuRefDb.store(refDb, std::memory_order_relaxed);
}

void AnalyzerEngine::setUseTruePeak(bool enableTruePeak) noexcept
{
    atomicUseTruePeak.store(enableTruePeak, std::memory_order_relaxed);
}

void AnalyzerEngine::setRmsIntegrationMs(float ms) noexcept
{
    atomicRmsMs.store(ms, std::memory_order_relaxed);
}

void AnalyzerEngine::resetPeakHold(int channelIndex) noexcept
{
    pendingPeakHoldReset.store(channelIndex, std::memory_order_release);
    if (channelIndex <= 0)
        outPeakHoldL.store(-120.0f, std::memory_order_relaxed);
    if (channelIndex == -1 || channelIndex == 1)
        outPeakHoldR.store(-120.0f, std::memory_order_relaxed);
    if (channelIndex == -1 || channelIndex == 2)
        outPeakHoldSum.store(-120.0f, std::memory_order_relaxed);
}

void AnalyzerEngine::resetOver(int channelIndex) noexcept
{
    pendingOverReset.store(channelIndex, std::memory_order_release);
    if (channelIndex <= 0)
        outOverL.store(false, std::memory_order_relaxed);
    if (channelIndex == -1 || channelIndex == 1)
        outOverR.store(false, std::memory_order_relaxed);
}

void AnalyzerEngine::resetLoudness() noexcept
{
    pendingLoudnessReset.store(true, std::memory_order_release);
    outMomentaryLufs.store(-70.0f, std::memory_order_relaxed);
    outShortTermLufs.store(-70.0f, std::memory_order_relaxed);
    outIntegratedLufs.store(-70.0f, std::memory_order_relaxed);
    outMaxMomentaryLufs.store(-70.0f, std::memory_order_relaxed);
    outMaxShortTermLufs.store(-70.0f, std::memory_order_relaxed);
    outLraLu.store(0.0f, std::memory_order_relaxed);
}

void AnalyzerEngine::processBlock(juce::AudioBuffer<float>& buffer, const AuditionState& audition) noexcept
{
    juce::ScopedNoDenormals noDenormals;

    // Consume pending UI reset requests deterministically on the audio thread
    const int holdReset = pendingPeakHoldReset.exchange(-2, std::memory_order_acq_rel);
    if (holdReset >= -1)
        levelMeter.resetPeakHold(holdReset);

    const int overReset = pendingOverReset.exchange(-2, std::memory_order_acq_rel);
    if (overReset >= -1)
        levelMeter.resetOver(overReset);

    if (pendingLoudnessReset.exchange(false, std::memory_order_acq_rel))
        loudnessMeter.reset();

    levelMeter.setVuReferenceDb(atomicVuRefDb.load(std::memory_order_relaxed));
    levelMeter.setUseTruePeak(atomicUseTruePeak.load(std::memory_order_relaxed));
    levelMeter.setRmsIntegrationMs(atomicRmsMs.load(std::memory_order_relaxed));

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    const bool auditionActive = audition.isAnyBandFiltered();

    // Optional band audition filter (7-band Solo/Mute); bypassed cleanly when off so input == output bit-exact
    if (auditionActive)
        auditionFilter.process(buffer, audition);

    const float* left = buffer.getReadPointer(0);
    const float* right = (numChannels >= 2) ? buffer.getReadPointer(1) : nullptr;

    loudnessMeter.process(left, right, numSamples, numChannels);
    levelMeter.process(left, right, numSamples, numChannels);

    // Push stereo samples into lock-free FIFO for UI Spectrum / SPD / Phase Scope
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    const int toWrite = std::min(numSamples, audioFifo.getFreeSpace());
    if (toWrite > 0)
    {
        audioFifo.prepareToWrite(toWrite, start1, size1, start2, size2);
        for (int i = 0; i < size1; ++i)
        {
            fifoL[static_cast<size_t>(start1 + i)] = sanitizeSample(left[i]);
            fifoR[static_cast<size_t>(start1 + i)] = sanitizeSample(right != nullptr ? right[i] : left[i]);
        }
        for (int i = 0; i < size2; ++i)
        {
            fifoL[static_cast<size_t>(start2 + i)] = sanitizeSample(left[size1 + i]);
            fifoR[static_cast<size_t>(start2 + i)] = sanitizeSample(right != nullptr ? right[size1 + i] : left[size1 + i]);
        }
        audioFifo.finishedWrite(size1 + size2);
    }

    publishAtomics(auditionActive);
}

void AnalyzerEngine::publishAtomics(bool auditionActive) noexcept
{
    const auto l = loudnessMeter.getSnapshot();
    const auto m = levelMeter.getSnapshot();

    outMomentaryLufs.store(l.momentaryLufs, std::memory_order_relaxed);
    outShortTermLufs.store(l.shortTermLufs, std::memory_order_relaxed);
    outIntegratedLufs.store(l.integratedLufs, std::memory_order_relaxed);
    outMaxMomentaryLufs.store(l.maxMomentaryLufs, std::memory_order_relaxed);
    outMaxShortTermLufs.store(l.maxShortTermLufs, std::memory_order_relaxed);
    outLraLu.store(l.lraLu, std::memory_order_relaxed);

    outSamplePeakL.store(m.samplePeakDbL, std::memory_order_relaxed);
    outSamplePeakR.store(m.samplePeakDbR, std::memory_order_relaxed);
    outSamplePeakSum.store(m.samplePeakDbSum, std::memory_order_relaxed);
    outTruePeakL.store(m.truePeakDbL, std::memory_order_relaxed);
    outTruePeakR.store(m.truePeakDbR, std::memory_order_relaxed);
    outTruePeakSum.store(m.truePeakDbSum, std::memory_order_relaxed);
    outPeakHoldL.store(m.peakHoldDbL, std::memory_order_relaxed);
    outPeakHoldR.store(m.peakHoldDbR, std::memory_order_relaxed);
    outPeakHoldSum.store(m.peakHoldDbSum, std::memory_order_relaxed);
    outRmsL.store(m.rmsDbL, std::memory_order_relaxed);
    outRmsR.store(m.rmsDbR, std::memory_order_relaxed);
    outRmsSum.store(m.rmsDbSum, std::memory_order_relaxed);
    outMidRms.store(m.midRmsDb, std::memory_order_relaxed);
    outSideRms.store(m.sideRmsDb, std::memory_order_relaxed);
    outMidPercent.store(m.midPercent, std::memory_order_relaxed);
    outCorrelation.store(m.correlation, std::memory_order_relaxed);
    outCorrLow.store(m.corrLow, std::memory_order_relaxed);
    outCorrMid.store(m.corrMid, std::memory_order_relaxed);
    outCorrHigh.store(m.corrHigh, std::memory_order_relaxed);
    outLrBalanceDb.store(m.lrBalanceDb, std::memory_order_relaxed);
    outCrestDb.store(m.crestFactorDb, std::memory_order_relaxed);
    outDrDb.store(m.dynamicRangeDb, std::memory_order_relaxed);
    outVuDb.store(m.vuDb, std::memory_order_relaxed);
    outPpmDb.store(m.ppmDb, std::memory_order_relaxed);
    outOverL.store(m.overL, std::memory_order_relaxed);
    outOverR.store(m.overR, std::memory_order_relaxed);
    outAuditionActive.store(auditionActive, std::memory_order_relaxed);
}

MeterSnapshot AnalyzerEngine::getSnapshot() const noexcept
{
    MeterSnapshot s;
    s.loudness.momentaryLufs = outMomentaryLufs.load(std::memory_order_relaxed);
    s.loudness.shortTermLufs = outShortTermLufs.load(std::memory_order_relaxed);
    s.loudness.integratedLufs = outIntegratedLufs.load(std::memory_order_relaxed);
    s.loudness.maxMomentaryLufs = outMaxMomentaryLufs.load(std::memory_order_relaxed);
    s.loudness.maxShortTermLufs = outMaxShortTermLufs.load(std::memory_order_relaxed);
    s.loudness.lraLu = outLraLu.load(std::memory_order_relaxed);

    s.levels.samplePeakDbL = outSamplePeakL.load(std::memory_order_relaxed);
    s.levels.samplePeakDbR = outSamplePeakR.load(std::memory_order_relaxed);
    s.levels.samplePeakDbSum = outSamplePeakSum.load(std::memory_order_relaxed);
    s.levels.truePeakDbL = outTruePeakL.load(std::memory_order_relaxed);
    s.levels.truePeakDbR = outTruePeakR.load(std::memory_order_relaxed);
    s.levels.truePeakDbSum = outTruePeakSum.load(std::memory_order_relaxed);
    s.levels.peakHoldDbL = outPeakHoldL.load(std::memory_order_relaxed);
    s.levels.peakHoldDbR = outPeakHoldR.load(std::memory_order_relaxed);
    s.levels.peakHoldDbSum = outPeakHoldSum.load(std::memory_order_relaxed);
    s.levels.rmsDbL = outRmsL.load(std::memory_order_relaxed);
    s.levels.rmsDbR = outRmsR.load(std::memory_order_relaxed);
    s.levels.rmsDbSum = outRmsSum.load(std::memory_order_relaxed);
    s.levels.midRmsDb = outMidRms.load(std::memory_order_relaxed);
    s.levels.sideRmsDb = outSideRms.load(std::memory_order_relaxed);
    s.levels.midPercent = outMidPercent.load(std::memory_order_relaxed);
    s.levels.correlation = outCorrelation.load(std::memory_order_relaxed);
    s.levels.corrLow = outCorrLow.load(std::memory_order_relaxed);
    s.levels.corrMid = outCorrMid.load(std::memory_order_relaxed);
    s.levels.corrHigh = outCorrHigh.load(std::memory_order_relaxed);
    s.levels.lrBalanceDb = outLrBalanceDb.load(std::memory_order_relaxed);
    s.levels.crestFactorDb = outCrestDb.load(std::memory_order_relaxed);
    s.levels.dynamicRangeDb = outDrDb.load(std::memory_order_relaxed);
    s.levels.vuDb = outVuDb.load(std::memory_order_relaxed);
    s.levels.ppmDb = outPpmDb.load(std::memory_order_relaxed);
    s.levels.overL = outOverL.load(std::memory_order_relaxed);
    s.levels.overR = outOverR.load(std::memory_order_relaxed);
    s.auditionActive = outAuditionActive.load(std::memory_order_relaxed);
    return s;
}

int AnalyzerEngine::copyLoudnessHistory(float* dest, int maxPoints) const noexcept
{
    return loudnessMeter.copyShortTermHistory(dest, maxPoints);
}

int AnalyzerEngine::pullStereoFromFifo(float* destL, float* destR, int maxSamples) noexcept
{
    if (destL == nullptr || destR == nullptr || maxSamples <= 0)
        return 0;

    const int available = audioFifo.getNumReady();
    const int toRead = std::min(available, maxSamples);
    if (toRead <= 0)
        return 0;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    audioFifo.prepareToRead(toRead, start1, size1, start2, size2);

    for (int i = 0; i < size1; ++i)
    {
        destL[i] = fifoL[static_cast<size_t>(start1 + i)];
        destR[i] = fifoR[static_cast<size_t>(start1 + i)];
    }
    for (int i = 0; i < size2; ++i)
    {
        destL[size1 + i] = fifoL[static_cast<size_t>(start2 + i)];
        destR[size1 + i] = fifoR[static_cast<size_t>(start2 + i)];
    }

    audioFifo.finishedRead(size1 + size2);
    return size1 + size2;
}
} // namespace obelisk::analyzer::dsp
