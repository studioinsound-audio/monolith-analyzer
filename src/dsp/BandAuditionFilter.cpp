#include "BandAuditionFilter.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::dsp
{
BiquadState BandAuditionFilter::makeButterworthLp2(double fc, double fs) noexcept
{
    constexpr double q = 0.7071067811865475; // 1 / sqrt(2)
    const double k = std::tan(juce::MathConstants<double>::pi * std::clamp(fc, 5.0, fs * 0.44) / fs);
    const double norm = 1.0 / (1.0 + k / q + k * k);
    BiquadState bq;
    bq.b0 = k * k * norm;
    bq.b1 = 2.0 * bq.b0;
    bq.b2 = bq.b0;
    bq.a1 = 2.0 * (k * k - 1.0) * norm;
    bq.a2 = (1.0 - k / q + k * k) * norm;
    return bq;
}

BiquadState BandAuditionFilter::makeButterworthHp2(double fc, double fs) noexcept
{
    constexpr double q = 0.7071067811865475;
    const double k = std::tan(juce::MathConstants<double>::pi * std::clamp(fc, 5.0, fs * 0.44) / fs);
    const double norm = 1.0 / (1.0 + k / q + k * k);
    BiquadState bq;
    bq.b0 = 1.0 * norm;
    bq.b1 = -2.0 * norm;
    bq.b2 = 1.0 * norm;
    bq.a1 = 2.0 * (k * k - 1.0) * norm;
    bq.a2 = (1.0 - k / q + k * k) * norm;
    return bq;
}

BiquadState BandAuditionFilter::makeAllpass2(double fc, double fs) noexcept
{
    constexpr double q = 0.7071067811865475;
    const double k = std::tan(juce::MathConstants<double>::pi * std::clamp(fc, 5.0, fs * 0.44) / fs);
    const double norm = 1.0 / (1.0 + k / q + k * k);
    BiquadState bq;
    bq.b0 = (1.0 - k / q + k * k) * norm;
    bq.b1 = 2.0 * (k * k - 1.0) * norm;
    bq.b2 = 1.0;
    bq.a1 = bq.b1;
    bq.a2 = bq.b0;
    return bq;
}

BiquadState BandAuditionFilter::makeBandPass2(double fc, double q, double fs) noexcept
{
    const double safeFc = std::clamp(fc, 12.0, fs * 0.46);
    const double safeQ = std::clamp(q, 0.5, 24.0);
    const double w0 = juce::MathConstants<double>::twoPi * safeFc / fs;
    const double alpha = std::sin(w0) / (2.0 * safeQ);
    const double a0 = 1.0 + alpha;
    BiquadState bq;
    bq.b0 = alpha / a0;
    bq.b1 = 0.0;
    bq.b2 = -alpha / a0;
    bq.a1 = (-2.0 * std::cos(w0)) / a0;
    bq.a2 = (1.0 - alpha) / a0;
    return bq;
}

void BandAuditionFilter::updateSweepCoeffs(double fc, double q) noexcept
{
    const double clampedFc = std::clamp(fc, 12.0, sampleRate * 0.46);
    const double clampedQ = std::clamp(q, 0.5, 24.0);
    if (std::abs(clampedFc - lastSweepFreqHz) < 0.05 && std::abs(clampedQ - lastSweepQ) < 0.005)
        return;

    const BiquadState proto = makeBandPass2(clampedFc, clampedQ, sampleRate);
    for (int ch = 0; ch < 2; ++ch)
    {
        const size_t c = static_cast<size_t>(ch);
        bpStageA[c].b0 = proto.b0; bpStageA[c].b1 = proto.b1; bpStageA[c].b2 = proto.b2;
        bpStageA[c].a1 = proto.a1; bpStageA[c].a2 = proto.a2;
        bpStageB[c].b0 = proto.b0; bpStageB[c].b1 = proto.b1; bpStageB[c].b2 = proto.b2;
        bpStageB[c].a1 = proto.a1; bpStageB[c].a2 = proto.a2;
    }
    lastSweepFreqHz = clampedFc;
    lastSweepQ = clampedQ;
}

void BandAuditionFilter::prepare(double newSampleRate, int maxChannels) noexcept
{
    sampleRate = std::clamp(newSampleRate, 22050.0, 384000.0);
    preparedChannels = std::clamp(maxChannels, 1, 2);

    for (auto& g : bandGains)
    {
        g.reset(sampleRate, 0.010); // 10 ms click-free smoothing
        g.setCurrentAndTargetValue(1.0f);
    }
    sweepMix.reset(sampleRate, 0.010);
    sweepMix.setCurrentAndTargetValue(0.0f);

    reset();
}

void BandAuditionFilter::reset() noexcept
{
    static constexpr std::array<double, kSplitCount> kSplitsHz {
        60.0, 250.0, 500.0, 2000.0, 6000.0, 12000.0
    };

    for (int ch = 0; ch < 2; ++ch)
    {
        const size_t c = static_cast<size_t>(ch);
        for (int s = 0; s < kSplitCount; ++s)
        {
            const size_t si = static_cast<size_t>(s);
            const double fc = std::min(kSplitsHz[si], sampleRate * 0.42);
            lpStageA[c][si] = makeButterworthLp2(fc, sampleRate);
            lpStageB[c][si] = makeButterworthLp2(fc, sampleRate);
            hpStageA[c][si] = makeButterworthHp2(fc, sampleRate);
            hpStageB[c][si] = makeButterworthHp2(fc, sampleRate);

            for (int b = 0; b < kRegionCount; ++b)
                allpassChain[c][static_cast<size_t>(b)][si] = makeAllpass2(fc, sampleRate);
        }
    }

    for (auto& g : bandGains)
        g.setCurrentAndTargetValue(1.0f);

    for (int ch = 0; ch < 2; ++ch)
    {
        bpStageA[static_cast<size_t>(ch)].reset();
        bpStageB[static_cast<size_t>(ch)].reset();
    }
    lastSweepFreqHz = -1.0;
    lastSweepQ = -1.0;
    updateSweepCoeffs(1000.0, 4.0);
    sweepMix.setCurrentAndTargetValue(0.0f);
    wasSweepActive = false;

    wasFiltering = false;
}

void BandAuditionFilter::process(juce::AudioBuffer<float>& buffer, const AuditionState& audition) noexcept
{
    const bool isFiltering = audition.isAnyBandFiltered();
    if (!isFiltering)
    {
        if (wasFiltering)
        {
            reset();
            wasFiltering = false;
        }
        return;
    }

    if (!wasFiltering)
    {
        for (int b = 0; b < kRegionCount; ++b)
            bandGains[static_cast<size_t>(b)].setCurrentAndTargetValue(1.0f);
        wasFiltering = true;
    }

    if (audition.sweepActive)
    {
        updateSweepCoeffs(static_cast<double>(audition.sweepFreqHz), static_cast<double>(audition.sweepQ));
        if (!wasSweepActive)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                bpStageA[static_cast<size_t>(ch)].reset();
                bpStageB[static_cast<size_t>(ch)].reset();
            }
            wasSweepActive = true;
        }

        const int numChannels = std::min(buffer.getNumChannels(), preparedChannels);
        const int numSamples = buffer.getNumSamples();
        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const size_t c = static_cast<size_t>(ch);
                const double x = static_cast<double>(sanitizeSample(buffer.getSample(ch, i)));
                const double y = bpStageB[c].process(bpStageA[c].process(x));
                buffer.setSample(ch, i, static_cast<float>(y));
            }
        }
        return;
    }
    wasSweepActive = false;

    for (int b = 0; b < kRegionCount; ++b)
        bandGains[static_cast<size_t>(b)].setTargetValue(audition.targetGainForBand(b));

    const int numChannels = std::min(buffer.getNumChannels(), preparedChannels);
    const int numSamples = buffer.getNumSamples();

    for (int i = 0; i < numSamples; ++i)
    {
        std::array<float, kRegionCount> gSample {};
        for (int b = 0; b < kRegionCount; ++b)
            gSample[static_cast<size_t>(b)] = bandGains[static_cast<size_t>(b)].getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const size_t c = static_cast<size_t>(ch);
            double rem = static_cast<double>(sanitizeSample(buffer.getSample(ch, i)));
            double outSum = 0.0;

            for (int s = 0; s < kSplitCount; ++s)
            {
                const size_t si = static_cast<size_t>(s);
                double band = lpStageB[c][si].process(lpStageA[c][si].process(rem));
                rem = hpStageB[c][si].process(hpStageA[c][si].process(rem));

                // Align phase of this lower band to match all downstream crossover splits
                for (int ap = s + 1; ap < kSplitCount; ++ap)
                    band = allpassChain[c][si][static_cast<size_t>(ap)].process(band);

                outSum += band * static_cast<double>(gSample[si]);
            }

            // Top band (12 kHz - 20 kHz Super-High / Air)
            outSum += rem * static_cast<double>(gSample[static_cast<size_t>(kRegionCount - 1)]);
            buffer.setSample(ch, i, static_cast<float>(outSum));
        }
    }
}
} // namespace obelisk::analyzer::dsp
