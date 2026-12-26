#include "LoudnessMeter.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::dsp
{
void LoudnessMeter::prepare(double newSampleRate) noexcept
{
    sampleRate = std::clamp(newSampleRate, 22050.0, 384000.0);
    samplesPer100ms = std::max(1, static_cast<int>(std::llround(sampleRate * 0.1)));
    reset();
}

void LoudnessMeter::reset() noexcept
{
    for (int ch = 0; ch < 2; ++ch)
        computeKWeightingCoeffs(sampleRate, kStage1[static_cast<size_t>(ch)], kStage2[static_cast<size_t>(ch)]);

    blockSampleCounter = 0;
    accumSquareL = 0.0;
    accumSquareR = 0.0;
    blockEnergies.fill(0.0);
    blockWriteIdx = 0;
    blocksFilled = 0;

    gatingCounts400ms.fill(0);
    gatingEnergySum400ms.fill(0.0);
    lraCounts3s.fill(0);
    lraEnergySum3s.fill(0.0);

    shortTermDecimCounter = 0;
    for (auto& h : historyRing)
        h.store(-70.0f, std::memory_order_relaxed);
    historyWriteIdx.store(0, std::memory_order_release);
    historyCount.store(0, std::memory_order_release);

    current = LoudnessSnapshot{};
}

float LoudnessMeter::energyToLufs(double meanSquare) noexcept
{
    if (meanSquare <= 1.0e-12)
        return -70.0f;
    return std::max(-70.0f, static_cast<float>(-0.691 + 10.0 * std::log10(meanSquare)));
}

int LoudnessMeter::lufsToBin(float lufs) noexcept
{
    const int idx = static_cast<int>(std::floor((lufs - kHistMinDb) / kHistStepDb));
    return std::clamp(idx, 0, kHistBins - 1);
}

float LoudnessMeter::binToLufs(int bin) noexcept
{
    return kHistMinDb + (static_cast<float>(bin) + 0.5f) * kHistStepDb;
}

void LoudnessMeter::process(const float* left, const float* right, int numSamples, int numChannels) noexcept
{
    if (numSamples <= 0 || left == nullptr)
        return;

    const bool hasStereo = (numChannels >= 2 && right != nullptr);

    for (int i = 0; i < numSamples; ++i)
    {
        const double xL = static_cast<double>(sanitizeSample(left[i]));
        const double yL = kStage2[0].process(kStage1[0].process(xL));
        accumSquareL += yL * yL;

        if (hasStereo)
        {
            const double xR = static_cast<double>(sanitizeSample(right[i]));
            const double yR = kStage2[1].process(kStage1[1].process(xR));
            accumSquareR += yR * yR;
        }

        if (++blockSampleCounter >= samplesPer100ms)
            finalize100msBlock();
    }
}

void LoudnessMeter::finalize100msBlock() noexcept
{
    const double invN = 1.0 / static_cast<double>(samplesPer100ms);
    const double zL = accumSquareL * invN;
    // BS.1770-4 stereo sum of channel energies (or mono duplicated symmetrically? BS.1770-4: mono = L only)
    const double zR = accumSquareR * invN;
    const double blockEnergy = zL + zR;

    accumSquareL = 0.0;
    accumSquareR = 0.0;
    blockSampleCounter = 0;

    blockEnergies[static_cast<size_t>(blockWriteIdx)] = blockEnergy;
    blockWriteIdx = (blockWriteIdx + 1) % kBlockRingSize;
    if (blocksFilled < kBlockRingSize)
        ++blocksFilled;

    // 1. 400 ms Momentary loudness (last 4 x 100ms blocks)
    if (blocksFilled >= 4)
    {
        double sum4 = 0.0;
        for (int k = 1; k <= 4; ++k)
        {
            const int idx = (blockWriteIdx - k + kBlockRingSize) % kBlockRingSize;
            sum4 += blockEnergies[static_cast<size_t>(idx)];
        }
        const double e400 = sum4 * 0.25;
        const float mom = energyToLufs(e400);
        current.momentaryLufs = mom;
        if (mom > current.maxMomentaryLufs)
            current.maxMomentaryLufs = mom;

        // BS.1770-4 Absolute gate (-70 LUFS)
        if (mom > -70.0f)
        {
            const int bin = lufsToBin(mom);
            ++gatingCounts400ms[static_cast<size_t>(bin)];
            gatingEnergySum400ms[static_cast<size_t>(bin)] += e400;

            // Compute ungated mean above -70 LUFS, then apply -10 LU relative gate
            uint64_t totalCount = 0;
            double totalEnergy = 0.0;
            for (int b = 0; b < kHistBins; ++b)
            {
                totalCount += gatingCounts400ms[static_cast<size_t>(b)];
                totalEnergy += gatingEnergySum400ms[static_cast<size_t>(b)];
            }

            if (totalCount > 0)
            {
                const float ungatedLufs = energyToLufs(totalEnergy / static_cast<double>(totalCount));
                const float relGateLufs = ungatedLufs - 10.0f;
                const int startBin = lufsToBin(relGateLufs);

                uint64_t gatedCount = 0;
                double gatedEnergy = 0.0;
                for (int b = startBin; b < kHistBins; ++b)
                {
                    gatedCount += gatingCounts400ms[static_cast<size_t>(b)];
                    gatedEnergy += gatingEnergySum400ms[static_cast<size_t>(b)];
                }
                if (gatedCount > 0)
                    current.integratedLufs = energyToLufs(gatedEnergy / static_cast<double>(gatedCount));
            }
        }
    }

    // 2. 3000 ms Short-Term loudness (last 30 x 100ms blocks)
    if (blocksFilled >= kBlockRingSize)
    {
        double sum30 = 0.0;
        for (int k = 0; k < kBlockRingSize; ++k)
            sum30 += blockEnergies[static_cast<size_t>(k)];

        const double e3s = sum30 / static_cast<double>(kBlockRingSize);
        const float st = energyToLufs(e3s);
        current.shortTermLufs = st;
        if (st > current.maxShortTermLufs)
            current.maxShortTermLufs = st;

        if (++shortTermDecimCounter >= 5) // every 0.5 s push history point
        {
            shortTermDecimCounter = 0;
            const int w = historyWriteIdx.load(std::memory_order_relaxed);
            historyRing[static_cast<size_t>(w)].store(st, std::memory_order_relaxed);
            historyWriteIdx.store((w + 1) % kHistoryCapacity, std::memory_order_release);
            const int cnt = historyCount.load(std::memory_order_relaxed);
            if (cnt < kHistoryCapacity)
                historyCount.store(cnt + 1, std::memory_order_release);
        }

        // EBU Tech 3342 Loudness Range (LRA): -70 abs, -20 LU rel, 10th to 95th percentile
        if (st > -70.0f)
        {
            const int bin = lufsToBin(st);
            ++lraCounts3s[static_cast<size_t>(bin)];
            lraEnergySum3s[static_cast<size_t>(bin)] += e3s;

            uint64_t totalCount = 0;
            double totalEnergy = 0.0;
            for (int b = 0; b < kHistBins; ++b)
            {
                totalCount += lraCounts3s[static_cast<size_t>(b)];
                totalEnergy += lraEnergySum3s[static_cast<size_t>(b)];
            }

            if (totalCount >= 2)
            {
                const float meanLufs = energyToLufs(totalEnergy / static_cast<double>(totalCount));
                const int startBin = lufsToBin(meanLufs - 20.0f);

                uint64_t gatedCount = 0;
                for (int b = startBin; b < kHistBins; ++b)
                    gatedCount += lraCounts3s[static_cast<size_t>(b)];

                if (gatedCount >= 2)
                {
                    const uint64_t idx10 = static_cast<uint64_t>(std::floor(0.10 * static_cast<double>(gatedCount)));
                    const uint64_t idx95 = static_cast<uint64_t>(std::floor(0.95 * static_cast<double>(gatedCount - 1)));
                    uint64_t acc = 0;
                    float lowLufs = -70.0f;
                    float highLufs = -70.0f;
                    bool gotLow = false;

                    for (int b = startBin; b < kHistBins; ++b)
                    {
                        acc += lraCounts3s[static_cast<size_t>(b)];
                        if (!gotLow && acc > idx10)
                        {
                            lowLufs = binToLufs(b);
                            gotLow = true;
                        }
                        if (acc > idx95)
                        {
                            highLufs = binToLufs(b);
                            break;
                        }
                    }
                    current.lraLu = std::max(0.0f, highLufs - lowLufs);
                }
            }
        }
    }
}

LoudnessSnapshot LoudnessMeter::getSnapshot() const noexcept
{
    return current;
}

int LoudnessMeter::copyShortTermHistory(float* dest, int maxPoints) const noexcept
{
    if (dest == nullptr || maxPoints <= 0)
        return 0;

    const int count = historyCount.load(std::memory_order_acquire);
    const int writeIdx = historyWriteIdx.load(std::memory_order_acquire);
    const int n = std::min(count, maxPoints);
    const int start = (writeIdx - n + kHistoryCapacity) % kHistoryCapacity;
    for (int i = 0; i < n; ++i)
        dest[i] = historyRing[static_cast<size_t>((start + i) % kHistoryCapacity)].load(std::memory_order_relaxed);
    return n;
}
} // namespace obelisk::analyzer::dsp
