#include "SpectrumAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::dsp
{
SpectrumAnalyzer::SpectrumAnalyzer()
    : rtaRingL(static_cast<size_t>(kMaxFftSize), 0.0f),
      rtaRingR(static_cast<size_t>(kMaxFftSize), 0.0f),
      rtaWorkLowA(static_cast<size_t>(kMaxFftSize * 2), 0.0f),
      rtaWorkLowB(static_cast<size_t>(kMaxFftSize * 2), 0.0f),
      rtaWorkHighA(static_cast<size_t>(4096 * 2), 0.0f),
      rtaWorkHighB(static_cast<size_t>(4096 * 2), 0.0f),
      specRingL(static_cast<size_t>(kMaxFftSize), 0.0f),
      specRingR(static_cast<size_t>(kMaxFftSize), 0.0f),
      specWork(static_cast<size_t>(kMaxFftSize * 2), 0.0f),
      specColumns(static_cast<size_t>(kSpectrogramCols))
{
    for (int o = 0; o < 5; ++o)
        ffts[static_cast<size_t>(o)] = std::make_unique<juce::dsp::FFT>(11 + o);

    ensureRtaWindows(16384, 2048, RtaWindow::BlackmanHarris);
    reset();
}

void SpectrumAnalyzer::prepare(double newSampleRate) noexcept
{
    sampleRate = std::clamp(newSampleRate, 22050.0, 384000.0);
    reset();
}

void SpectrumAnalyzer::reset() noexcept
{
    std::fill(rtaRingL.begin(), rtaRingL.end(), 0.0f);
    std::fill(rtaRingR.begin(), rtaRingR.end(), 0.0f);
    rtaRingWrite = 0;
    rtaHopAccum = 0;
    hasPushedRtaSamples = false;
    hasCachedRtaCfg = false;

    liveCurveL.fill(-140.0f);
    liveCurveR.fill(-140.0f);
    liveRawCurve.fill(-140.0f);
    avgMaxCurve.fill(-140.0f);
    cumulAvgCurve.fill(-140.0f);
    cumulFrames = 0;
    sigmaEmaMean.fill(-140.0f);
    sigmaEmaVar.fill(0.0f);
    bandCrestDb.fill(0.0f);
    if (!avgCaptured)
        capturedCurve.fill(-140.0f);

    std::fill(specRingL.begin(), specRingL.end(), 0.0f);
    std::fill(specRingR.begin(), specRingR.end(), 0.0f);
    specRingWrite = 0;
    specHopAccum = 0;
    clearSpectrogram();

    spdEnergy.fill(0.0f);
    spdBinsDb.fill(-90.0f);
    scopeL.fill(0.0f);
    scopeR.fill(0.0f);
    scopeWriteIdx = 0;
}

void SpectrumAnalyzer::fillWindow(std::vector<float>& dst, int size, RtaWindow winType, float& outGainComp) noexcept
{
    dst.resize(static_cast<size_t>(size));
    if (size <= 1)
    {
        dst[0] = 1.0f;
        outGainComp = 1.0f;
        return;
    }

    double sum = 0.0;
    const double invNm1 = juce::MathConstants<double>::twoPi / static_cast<double>(size - 1);
    for (int i = 0; i < size; ++i)
    {
        const double p = invNm1 * static_cast<double>(i);
        double w = 1.0;
        switch (winType)
        {
            case RtaWindow::BlackmanHarris:
                w = 0.35875 - 0.48829 * std::cos(p) + 0.14128 * std::cos(2.0 * p) - 0.01168 * std::cos(3.0 * p);
                break;
            case RtaWindow::Nuttall:
                w = 0.355768 - 0.487396 * std::cos(p) + 0.144232 * std::cos(2.0 * p) - 0.012604 * std::cos(3.0 * p);
                break;
            case RtaWindow::FlatTop:
                w = 0.21557895 - 0.41663158 * std::cos(p) + 0.277263158 * std::cos(2.0 * p)
                  - 0.083578947 * std::cos(3.0 * p) + 0.006947368 * std::cos(4.0 * p);
                break;
            case RtaWindow::Hann:
            default:
                w = 0.5 * (1.0 - std::cos(p));
                break;
        }
        dst[static_cast<size_t>(i)] = static_cast<float>(w);
        sum += w;
    }
    const double meanW = sum / static_cast<double>(size);
    outGainComp = static_cast<float>(1.0 / std::max(0.05, meanW));
}

void SpectrumAnalyzer::ensureRtaWindows(int sizeLow, int sizeHigh, RtaWindow winType)
{
    if (cachedLowSize == sizeLow && cachedHighSize == sizeHigh && cachedWinType == winType)
        return;

    fillWindow(rtaWinLow, sizeLow, winType, lowWinGainComp);
    if (sizeHigh > 0)
        fillWindow(rtaWinHigh, sizeHigh, winType, highWinGainComp);

    cachedLowSize = sizeLow;
    cachedHighSize = sizeHigh;
    cachedWinType = winType;
}

int SpectrumAnalyzer::getFftOrderForSpecSize(SpectrogramSize s) noexcept
{
    return 11 + std::clamp(static_cast<int>(s), 0, 4); // 2048..32768
}

int SpectrumAnalyzer::getOverlapDivisor(SpectrogramOverlap ov) noexcept
{
    switch (ov)
    {
        case SpectrogramOverlap::X2:  return 2;
        case SpectrogramOverlap::X4:  return 4;
        case SpectrogramOverlap::X8:  return 8;
        case SpectrogramOverlap::X16: return 16;
        default: return 4;
    }
}

float SpectrumAnalyzer::evaluateSpecWindow(int idx, int size, SpectrogramWindow win) noexcept
{
    if (size <= 1 || win == SpectrogramWindow::None)
        return 1.0f;

    const float p = juce::MathConstants<float>::twoPi * static_cast<float>(idx) / static_cast<float>(size - 1);
    switch (win)
    {
        case SpectrogramWindow::Hann:
            return 0.5f * (1.0f - std::cos(p));
        case SpectrogramWindow::Hamming:
            return 0.54f - 0.46f * std::cos(p);
        case SpectrogramWindow::BlackmanHarris:
            return 0.35875f - 0.48829f * std::cos(p) + 0.14128f * std::cos(2.0f * p) - 0.01168f * std::cos(3.0f * p);
        case SpectrogramWindow::FlatTop:
            return 0.21557895f - 0.41663158f * std::cos(p) + 0.277263158f * std::cos(2.0f * p)
                 - 0.083578947f * std::cos(3.0f * p) + 0.006947368f * std::cos(4.0f * p);
        case SpectrogramWindow::None:
        default:
            return 1.0f;
    }
}

void SpectrumAnalyzer::ensureSpecWindow(int size, SpectrogramWindow winType)
{
    if (cachedSpecSize == size && cachedSpecWin == winType)
        return;

    specWinLut.resize(static_cast<size_t>(size));
    double sum = 0.0;
    for (int i = 0; i < size; ++i)
    {
        const float w = evaluateSpecWindow(i, size, winType);
        specWinLut[static_cast<size_t>(i)] = w;
        sum += static_cast<double>(w);
    }
    specWinSum = std::max(1.0, sum);
    cachedSpecSize = size;
    cachedSpecWin = winType;
}

void SpectrumAnalyzer::pushStereoSamples(const float* left, const float* right, int numSamples,
                                         const RtaConfig& rtaCfg, const SpectrogramConfig& specCfg,
                                         float scopePersistence01)
{
    if (numSamples <= 0 || left == nullptr)
        return;

    syncRtaConfigIfChanged(rtaCfg);
    hasPushedRtaSamples = true;

    const int rtaRefSize = (rtaCfg.fftMode == RtaFftMode::MultiRate)
                               ? 2048
                               : (1 << (11 + std::clamp(static_cast<int>(rtaCfg.fftMode) - 1, 0, 4)));
    const int rtaHop = std::clamp(juce::roundToInt(static_cast<float>(rtaRefSize)
                                  * (1.0f - std::clamp(rtaCfg.overlapPct, 25.0f, 94.0f) * 0.01f)),
                                  256, 2048);

    const int specSize = 1 << getFftOrderForSpecSize(specCfg.size);
    const int specHop = std::max(128, specSize / getOverlapDivisor(specCfg.overlap));

    // Fast linear ring copy without running FFTs inside the per-sample loop
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = sanitizeSample(left[i]);
        const float r = (right != nullptr) ? sanitizeSample(right[i]) : l;

        rtaRingL[static_cast<size_t>(rtaRingWrite)] = l;
        rtaRingR[static_cast<size_t>(rtaRingWrite)] = r;
        rtaRingWrite = (rtaRingWrite + 1) % kMaxFftSize;

        specRingL[static_cast<size_t>(specRingWrite)] = l;
        specRingR[static_cast<size_t>(specRingWrite)] = r;
        specRingWrite = (specRingWrite + 1) % kMaxFftSize;
    }

    rtaHopAccum += numSamples;
    specHopAccum += numSamples;

    // Run at most ONE RTA FFT and ONE Spectrogram FFT per drained UI tick
    if (rtaHopAccum >= rtaHop)
    {
        const float dtSec = std::clamp(static_cast<float>(rtaHopAccum) / static_cast<float>(sampleRate), 0.005f, 0.1f);
        rtaHopAccum = 0;
        computeRtaFrame(rtaCfg, dtSec);
    }

    if (specHopAccum >= specHop)
    {
        specHopAccum = 0;
        if (!specCfg.hold)
            computeSpectrogramFrame(specCfg);
    }

    if (numSamples > 4096)
    {
        const int offset = numSamples - 2048;
        updateStereoMetrics(left + offset, (right != nullptr) ? (right + offset) : nullptr, 2048, scopePersistence01);
    }
    else
    {
        updateStereoMetrics(left, right, numSamples, scopePersistence01);
    }
}

void SpectrumAnalyzer::pushStereoSamplesForIpcOnly(const float* left, const float* right, int numSamples)
{
    if (numSamples <= 0 || left == nullptr)
        return;

    hasPushedRtaSamples = true;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = sanitizeSample(left[i]);
        const float r = (right != nullptr) ? sanitizeSample(right[i]) : l;
        rtaRingL[static_cast<size_t>(rtaRingWrite)] = l;
        rtaRingR[static_cast<size_t>(rtaRingWrite)] = r;
        rtaRingWrite = (rtaRingWrite + 1) % kMaxFftSize;
    }

    // Single lightweight 4096-pt mono-energy Blackman-Harris FFT (zero Spectrogram/SPD/Scope)
    constexpr int kIpcOrder = 12; // 4096
    constexpr int kIpcSize = 1 << kIpcOrder;
    ensureRtaWindows(kIpcSize, 0, RtaWindow::BlackmanHarris);

    const int start = (rtaRingWrite - kIpcSize + kMaxFftSize) % kMaxFftSize;
    const int tailCount = std::min(kIpcSize, kMaxFftSize - start);
    const int wrapCount = kIpcSize - tailCount;

    for (int i = 0; i < tailCount; ++i)
        rtaWorkLowA[static_cast<size_t>(i)] = 0.5f * (rtaRingL[static_cast<size_t>(start + i)]
                                                    + rtaRingR[static_cast<size_t>(start + i)]);
    for (int i = 0; i < wrapCount; ++i)
        rtaWorkLowA[static_cast<size_t>(tailCount + i)] = 0.5f * (rtaRingL[static_cast<size_t>(i)]
                                                                + rtaRingR[static_cast<size_t>(i)]);

    juce::FloatVectorOperations::multiply(rtaWorkLowA.data(), rtaWinLow.data(), kIpcSize);
    std::fill(rtaWorkLowA.begin() + kIpcSize, rtaWorkLowA.begin() + kIpcSize * 2, 0.0f);
    ffts[1]->performFrequencyOnlyForwardTransform(rtaWorkLowA.data());

    const double nyquistHz = sampleRate * 0.5;
    const double binHz = sampleRate / static_cast<double>(kIpcSize);
    const int nyqBin = kIpcSize / 2;
    const float invN = (2.0f * lowWinGainComp) / static_cast<float>(kIpcSize);

    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const float nCenter = static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1);
        const float fc = normToFreq(nCenter);
        if (fc >= static_cast<float>(nyquistHz * 0.992))
        {
            liveRawCurve[static_cast<size_t>(i)] = -140.0f;
            continue;
        }
        const double bExact = static_cast<double>(fc) / binHz;
        if (bExact < 0.75)
        {
            liveRawCurve[static_cast<size_t>(i)] = -140.0f;
            continue;
        }

        // Log-frequency Voronoi interval peak pooling so narrow high-frequency tones never fall between display points
        const float nLo = (i > 0) ? (0.5f * (nCenter + static_cast<float>(i - 1) / static_cast<float>(kSpectrumPoints - 1))) : nCenter;
        const float nHi = (i < kSpectrumPoints - 1) ? (0.5f * (nCenter + static_cast<float>(i + 1) / static_cast<float>(kSpectrumPoints - 1))) : nCenter;
        const int bLo = std::clamp(static_cast<int>(std::ceil(static_cast<double>(normToFreq(nLo)) / binHz)), 1, nyqBin - 1);
        const int bHi = std::clamp(static_cast<int>(std::floor(static_cast<double>(std::min(normToFreq(nHi), static_cast<float>(nyquistHz * 0.992))) / binHz)), 1, nyqBin - 1);

        double p = 0.0;
        if (bHi >= bLo)
        {
            for (int b = bLo; b <= bHi; ++b)
            {
                const double m = static_cast<double>(rtaWorkLowA[static_cast<size_t>(b)] * invN);
                p = std::max(p, m * m);
            }
        }
        else
        {
            const int b0 = std::clamp(static_cast<int>(std::floor(bExact)), 1, nyqBin - 2);
            const double frac = std::clamp(bExact - static_cast<double>(b0), 0.0, 1.0);
            const double m0 = static_cast<double>(rtaWorkLowA[static_cast<size_t>(b0)] * invN);
            const double m1 = static_cast<double>(rtaWorkLowA[static_cast<size_t>(b0 + 1)] * invN);
            p = (m0 * m0) * (1.0 - frac) + (m1 * m1) * frac;
        }

        liveRawCurve[static_cast<size_t>(i)] = (p <= 1.0e-14)
                                                   ? -140.0f
                                                   : std::clamp(static_cast<float>(10.0 * std::log10(p)), -140.0f, 18.0f);
    }
}

void SpectrumAnalyzer::runFftPass(int order, const std::vector<float>& winLut, float /*winGainComp*/,
                                  bool needSecondFft, bool useRightOnly, bool isMidSide,
                                  std::vector<float>& workA, std::vector<float>& workB,
                                  int /*nyquistBin*/)
{
    const int size = 1 << order;
    auto& fft = *ffts[static_cast<size_t>(std::clamp(order - 11, 0, 4))];

    // Copy ring into contiguous head of workA/workB, then apply SIMD window multiply
    const int start = (rtaRingWrite - size + kMaxFftSize) % kMaxFftSize;
    const int tailCount = std::min(size, kMaxFftSize - start);
    const int wrapCount = size - tailCount;

    std::copy_n(rtaRingL.data() + start, tailCount, workA.data());
    if (wrapCount > 0)
        std::copy_n(rtaRingL.data(), wrapCount, workA.data() + tailCount);

    std::copy_n(rtaRingR.data() + start, tailCount, workB.data());
    if (wrapCount > 0)
        std::copy_n(rtaRingR.data(), wrapCount, workB.data() + tailCount);

    if (isMidSide)
    {
        for (int i = 0; i < size; ++i)
        {
            const float l = workA[static_cast<size_t>(i)];
            const float r = workB[static_cast<size_t>(i)];
            workA[static_cast<size_t>(i)] = 0.70710678f * (l + r); // Mid
            workB[static_cast<size_t>(i)] = 0.70710678f * (l - r); // Side
        }
    }
    else if (useRightOnly)
    {
        std::copy_n(workB.data(), size, workA.data());
    }

    juce::FloatVectorOperations::multiply(workA.data(), winLut.data(), size);
    std::fill(workA.begin() + size, workA.begin() + size * 2, 0.0f);
    fft.performFrequencyOnlyForwardTransform(workA.data());

    if (needSecondFft)
    {
        juce::FloatVectorOperations::multiply(workB.data(), winLut.data(), size);
        std::fill(workB.begin() + size, workB.begin() + size * 2, 0.0f);
        fft.performFrequencyOnlyForwardTransform(workB.data());
    }
}

void SpectrumAnalyzer::computeRtaFrame(const RtaConfig& cfg, float dtSeconds)
{
    const bool isMultiRate = (cfg.fftMode == RtaFftMode::MultiRate);
    const int fixedOrder = 11 + std::clamp(static_cast<int>(cfg.fftMode) - 1, 0, 4);
    const int lowOrder = isMultiRate ? 14 : fixedOrder;   // 16384 in Multi-Rate (~2.93 Hz/bin @ 48k)
    const int highOrder = isMultiRate ? 11 : fixedOrder;  // 2048 in Multi-Rate
    const int lowSize = 1 << lowOrder;
    const int highSize = 1 << highOrder;

    ensureRtaWindows(lowSize, isMultiRate ? highSize : 0, cfg.window);

    const bool isEarMode = (static_cast<int>(cfg.resolution) >= static_cast<int>(RtaResolution::Ear40Hz));
    const bool isMidSide = (cfg.channelMode == RtaChannelMode::MidSide);
    const bool isDualLR  = (cfg.channelMode == RtaChannelMode::DualLR);
    const bool useRightOnly = (cfg.channelMode == RtaChannelMode::RightOnly);
    const bool energySumBoth = (cfg.channelMode == RtaChannelMode::SumEnergy);

    const bool needSecondFft = isMidSide || isDualLR || energySumBoth;

    runFftPass(lowOrder, rtaWinLow, lowWinGainComp, needSecondFft, useRightOnly, isMidSide,
               rtaWorkLowA, rtaWorkLowB, lowSize / 2);

    if (isMultiRate)
    {
        runFftPass(highOrder, rtaWinHigh, highWinGainComp, needSecondFft, useRightOnly, isMidSide,
                   rtaWorkHighA, rtaWorkHighB, highSize / 2);
    }

    const double nyquistHz = sampleRate * 0.5;
    const float invLowN  = (2.0f * lowWinGainComp) / static_cast<float>(lowSize);
    const float invHighN = (2.0f * highWinGainComp) / static_cast<float>(highSize);

    const float relSec = (cfg.release == RtaRelease::Ms250) ? 0.25f
                       : (cfg.release == RtaRelease::Ms1000 ? 1.0f : 0.50f);
    const float decayCoeff = std::exp(-dtSeconds / std::max(0.02f, relSec));
    const float rmsRiseCoeff = std::exp(-dtSeconds / 0.05f);

    const float earLfBw = (cfg.resolution == RtaResolution::Ear40Hz) ? 40.0f
                        : (cfg.resolution == RtaResolution::Ear20Hz ? 20.0f : 10.0f);

    auto evalInterpolatedPower = [&](const std::vector<float>& specA, const std::vector<float>& specB,
                                     int fftSize, float invN, float fc, float fLo, float fHi, bool rightSide) -> double
    {
        const int nyqBin = fftSize / 2;
        const double binHz = sampleRate / static_cast<double>(fftSize);
        const double bExact = static_cast<double>(fc) / binHz;

        // Prevent copying higher bins down below the lowest real DFT bin
        if (bExact < 0.75 || fc >= static_cast<float>(nyquistHz * 0.992))
            return 0.0;

        auto binPower = [&](int b) noexcept -> double
        {
            const double mA = static_cast<double>(specA[static_cast<size_t>(b)] * invN);
            if (isMidSide)
            {
                const double mS = static_cast<double>(specB[static_cast<size_t>(b)] * invN);
                return rightSide ? (mS * mS) : (mA * mA);
            }
            if (isDualLR)
            {
                const double mR = static_cast<double>(specB[static_cast<size_t>(b)] * invN);
                return rightSide ? (mR * mR) : (mA * mA);
            }
            if (energySumBoth)
            {
                const double mR = static_cast<double>(specB[static_cast<size_t>(b)] * invN);
                return 0.5 * (mA * mA + mR * mR);
            }
            return mA * mA;
        };

        if (isEarMode)
        {
            const float bw = (fc < 250.0f) ? earLfBw : (fc / 10.0f);
            const float fLow = std::max(5.0f, fc - 0.5f * bw);
            const float fHigh = std::min(static_cast<float>(nyquistHz * 0.99), fc + 0.5f * bw);
            const int bStart = std::clamp(static_cast<int>(std::floor(fLow / binHz)), 1, nyqBin - 1);
            const int bEnd = std::clamp(static_cast<int>(std::ceil(fHigh / binHz)), bStart, nyqBin - 1);
            double pSum = 0.0;
            for (int b = bStart; b <= bEnd; ++b)
                pSum += binPower(b);
            return pSum;
        }

        // Log-frequency Voronoi peak pooling for mid/high bins; exact linear interpolation at sub/low freqs
        const int bLo = std::clamp(static_cast<int>(std::ceil(static_cast<double>(fLo) / binHz)), 1, nyqBin - 1);
        const int bHi = std::clamp(static_cast<int>(std::floor(static_cast<double>(std::min(fHi, static_cast<float>(nyquistHz * 0.992))) / binHz)), 1, nyqBin - 1);
        if (bHi >= bLo)
        {
            double maxP = 0.0;
            for (int b = bLo; b <= bHi; ++b)
                maxP = std::max(maxP, binPower(b));
            return maxP;
        }

        // Exact fractional linear interpolation between adjacent bins (no fake bleed!)
        const int b0 = std::clamp(static_cast<int>(std::floor(bExact)), 1, nyqBin - 2);
        const int b1 = b0 + 1;
        const double frac = std::clamp(bExact - static_cast<double>(b0), 0.0, 1.0);
        return binPower(b0) * (1.0 - frac) + binPower(b1) * frac;
    };

    CurveArray rawFrameA {};
    CurveArray rawFrameB {};

    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const float nCenter = static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1);
        const float fc = normToFreq(nCenter);
        if (fc >= static_cast<float>(nyquistHz * 0.992))
        {
            rawFrameA[static_cast<size_t>(i)] = -140.0f;
            rawFrameB[static_cast<size_t>(i)] = -140.0f;
            continue;
        }
        const float nLo = (i > 0) ? (0.5f * (nCenter + static_cast<float>(i - 1) / static_cast<float>(kSpectrumPoints - 1))) : nCenter;
        const float nHi = (i < kSpectrumPoints - 1) ? (0.5f * (nCenter + static_cast<float>(i + 1) / static_cast<float>(kSpectrumPoints - 1))) : nCenter;
        const float fLo = normToFreq(nLo);
        const float fHi = normToFreq(nHi);

        auto evalPoint = [&](bool secondCurve) -> float
        {
            double p = evalInterpolatedPower(rtaWorkLowA, rtaWorkLowB, lowSize, invLowN, fc, fLo, fHi, secondCurve);
            if (isMultiRate && !isEarMode && fc >= 220.0f)
            {
                const double pHi = evalInterpolatedPower(rtaWorkHighA, rtaWorkHighB, highSize, invHighN, fc, fLo, fHi, secondCurve);
                if (fc >= 380.0f)
                {
                    p = pHi;
                }
                else
                {
                    const double mix = static_cast<double>(fc - 220.0f) / 160.0;
                    p = p * (1.0 - mix) + pHi * mix;
                }
            }
            if (p <= 1.0e-14)
                return -140.0f;
            return std::clamp(static_cast<float>(10.0 * std::log10(p)), -140.0f, 18.0f);
        };

        rawFrameA[static_cast<size_t>(i)] = evalPoint(false);
        rawFrameB[static_cast<size_t>(i)] = (isDualLR || isMidSide) ? evalPoint(true) : rawFrameA[static_cast<size_t>(i)];
    }

    // Apply fractional-octave Gaussian smoothing strictly below Nyquist
    CurveArray smoothedA = rawFrameA;
    CurveArray smoothedB = rawFrameB;
    if (!isEarMode && cfg.smoothing != RtaSmoothing::Off)
    {
        double smoothOct = 1.0 / 12.0;
        switch (cfg.smoothing)
        {
            case RtaSmoothing::Oct1_24: smoothOct = 1.0 / 24.0; break;
            case RtaSmoothing::Oct1_12: smoothOct = 1.0 / 12.0; break;
            case RtaSmoothing::Oct1_6:  smoothOct = 1.0 / 6.0; break;
            case RtaSmoothing::Oct1_3:  smoothOct = 1.0 / 3.0; break;
            case RtaSmoothing::Oct1_2:  smoothOct = 0.5; break;
            default: break;
        }
        // ~11.96 octaves across kSpectrumPoints (10 Hz .. 40 kHz)
        const double ptsPerOct = static_cast<double>(kSpectrumPoints - 1) / std::log2(kMaxFreqHz / kMinFreqHz);
        const double sigmaPts = std::max(0.5, smoothOct * 0.35 * ptsPerOct);
        const int radius = std::clamp(static_cast<int>(std::ceil(sigmaPts * 2.2)), 1, 16);

        // Precompute linear powers and Gaussian kernel weights once per frame
        std::array<double, kSpectrumPoints> rawLinPowerA {};
        std::array<double, kSpectrumPoints> rawLinPowerB {};
        for (int j = 0; j < kSpectrumPoints; ++j)
        {
            const float dbA = rawFrameA[static_cast<size_t>(j)];
            const float dbB = rawFrameB[static_cast<size_t>(j)];
            rawLinPowerA[static_cast<size_t>(j)] = (dbA <= -135.0f) ? 0.0 : std::pow(10.0, 0.1 * static_cast<double>(dbA));
            rawLinPowerB[static_cast<size_t>(j)] = (dbB <= -135.0f) ? 0.0 : std::pow(10.0, 0.1 * static_cast<double>(dbB));
        }

        std::array<double, 33> gaussW {};
        for (int k = -radius; k <= radius; ++k)
            gaussW[static_cast<size_t>(k + 16)] = std::exp(-0.5 * (static_cast<double>(k * k) / (sigmaPts * sigmaPts)));

        for (int i = 0; i < kSpectrumPoints; ++i)
        {
            const float fc = normToFreq(static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1));
            if (fc >= static_cast<float>(nyquistHz * 0.992))
            {
                smoothedA[static_cast<size_t>(i)] = -140.0f;
                smoothedB[static_cast<size_t>(i)] = -140.0f;
                continue;
            }

            double sumPA = 0.0, sumPB = 0.0, wSum = 0.0;
            for (int k = -radius; k <= radius; ++k)
            {
                const int j = i + k;
                if (j < 0 || j >= kSpectrumPoints)
                    continue;
                const float fcJ = normToFreq(static_cast<float>(j) / static_cast<float>(kSpectrumPoints - 1));
                if (fcJ >= static_cast<float>(nyquistHz * 0.992))
                    continue;

                const double w = gaussW[static_cast<size_t>(k + 16)];
                sumPA += rawLinPowerA[static_cast<size_t>(j)] * w;
                sumPB += rawLinPowerB[static_cast<size_t>(j)] * w;
                wSum += w;
            }
            if (wSum > 0.0)
            {
                const double avgPA = sumPA / wSum;
                const double avgPB = sumPB / wSum;
                smoothedA[static_cast<size_t>(i)] = (avgPA <= 1.0e-14) ? -140.0f
                    : std::clamp(static_cast<float>(10.0 * std::log10(avgPA)), -140.0f, 18.0f);
                smoothedB[static_cast<size_t>(i)] = (avgPB <= 1.0e-14) ? -140.0f
                    : std::clamp(static_cast<float>(10.0 * std::log10(avgPB)), -140.0f, 18.0f);
            }
        }
    }

    ++cumulFrames;
    const float invCumul = 1.0f / static_cast<float>(std::min<uint64_t>(cumulFrames, 600));
    const float alignShift = cfg.align0Db ? 3.0103f : 0.0f;

    std::array<float, kRegionCount> regPeakDb {};
    std::array<double, kRegionCount> regSumDb {};
    std::array<int, kRegionCount> regCnt {};
    regPeakDb.fill(-140.0f);

    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        const float fc = normToFreq(static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1));
        if (fc >= static_cast<float>(nyquistHz * 0.992))
        {
            liveRawCurve[idx] = -140.0f;
            liveCurveL[idx] = -140.0f;
            liveCurveR[idx] = -140.0f;
            continue;
        }

        const float slope = isEarMode ? 0.0f : slopeOffsetDb(fc, cfg.slopeDbPerOct);
        const float weight = weightingOffsetDb(fc, cfg.weighting);
        const float rawUnsloped = std::clamp(smoothedA[idx] + weight + alignShift, -140.0f, 18.0f);
        liveRawCurve[idx] = rawUnsloped;

        const float targetA = std::clamp(rawUnsloped + slope, -140.0f, 18.0f);
        const float targetB = std::clamp(smoothedB[idx] + weight + slope + alignShift, -140.0f, 18.0f);

        const float attackCoeff = (cfg.detector == RtaDetector::Peak || cfg.readType == RtaReadType::RtMax)
                                      ? 0.0f
                                      : rmsRiseCoeff;

        if (cfg.readType == RtaReadType::AvgCumul)
        {
            cumulAvgCurve[idx] = (cumulAvgCurve[idx] < -130.0f)
                                     ? targetA
                                     : (cumulAvgCurve[idx] * (1.0f - invCumul) + targetA * invCumul);
            liveCurveL[idx] = cumulAvgCurve[idx];
            liveCurveR[idx] = targetB;
        }
        else if (cfg.readType == RtaReadType::MaxInf)
        {
            liveCurveL[idx] = std::max(liveCurveL[idx], targetA);
            liveCurveR[idx] = std::max(liveCurveR[idx], targetB);
        }
        else if (cfg.readType == RtaReadType::RtSigma)
        {
            const float diff = targetA - (sigmaEmaMean[idx] < -130.0f ? targetA : sigmaEmaMean[idx]);
            sigmaEmaMean[idx] = (sigmaEmaMean[idx] < -130.0f) ? targetA : (sigmaEmaMean[idx] * 0.92f + targetA * 0.08f);
            sigmaEmaVar[idx] = sigmaEmaVar[idx] * 0.90f + (diff * diff) * 0.10f;
            liveCurveL[idx] = std::clamp(sigmaEmaMean[idx] + std::sqrt(std::max(0.0f, sigmaEmaVar[idx])) * 1.5f, -140.0f, 18.0f);
            liveCurveR[idx] = targetB;
        }
        else
        {
            liveCurveL[idx] = (targetA > liveCurveL[idx])
                                  ? (liveCurveL[idx] * attackCoeff + targetA * (1.0f - attackCoeff))
                                  : (liveCurveL[idx] * decayCoeff + targetA * (1.0f - decayCoeff));

            liveCurveR[idx] = (targetB > liveCurveR[idx])
                                  ? (liveCurveR[idx] * attackCoeff + targetB * (1.0f - attackCoeff))
                                  : (liveCurveR[idx] * decayCoeff + targetB * (1.0f - decayCoeff));
        }

        const float envVal = std::max(liveCurveL[idx], liveCurveR[idx]);
        if (envVal > avgMaxCurve[idx])
            avgMaxCurve[idx] = (avgMaxCurve[idx] < -125.0f) ? envVal : (avgMaxCurve[idx] * 0.55f + envVal * 0.45f);

        for (int r = 0; r < kRegionCount; ++r)
        {
            if (fc >= kRegionEdgesHz[static_cast<size_t>(r)] && fc < kRegionEdgesHz[static_cast<size_t>(r + 1)])
            {
                regPeakDb[static_cast<size_t>(r)] = std::max(regPeakDb[static_cast<size_t>(r)], targetA);
                regSumDb[static_cast<size_t>(r)] += static_cast<double>(liveCurveL[idx]);
                ++regCnt[static_cast<size_t>(r)];
                break;
            }
        }
    }

    // Track smoothed per-band crest factor (peak - avg in region)
    for (int r = 0; r < kRegionCount; ++r)
    {
        const size_t ri = static_cast<size_t>(r);
        if (regCnt[ri] > 0 && regPeakDb[ri] > -120.0f)
        {
            const float avgDb = static_cast<float>(regSumDb[ri] / static_cast<double>(regCnt[ri]));
            const float instCrest = std::clamp(std::abs(regPeakDb[ri] - avgDb) + 6.0f, 3.0f, 24.0f);
            bandCrestDb[ri] = (bandCrestDb[ri] <= 0.1f) ? instCrest : (bandCrestDb[ri] * 0.90f + instCrest * 0.10f);
        }
    }
}

void SpectrumAnalyzer::computeSpectrogramFrame(const SpectrogramConfig& cfg)
{
    const int sizeIdx = std::clamp(static_cast<int>(cfg.size), 0, 4);
    const int fftSize = 1 << (11 + sizeIdx);
    auto& fft = *ffts[static_cast<size_t>(sizeIdx)];

    ensureSpecWindow(fftSize, cfg.window);

    const int start = (specRingWrite - fftSize + kMaxFftSize) % kMaxFftSize;
    const int tailCount = std::min(fftSize, kMaxFftSize - start);
    const int wrapCount = fftSize - tailCount;

    if (cfg.channel == SpectrogramChannel::Left)
    {
        std::copy_n(specRingL.data() + start, tailCount, specWork.data());
        if (wrapCount > 0)
            std::copy_n(specRingL.data(), wrapCount, specWork.data() + tailCount);
    }
    else if (cfg.channel == SpectrogramChannel::Right)
    {
        std::copy_n(specRingR.data() + start, tailCount, specWork.data());
        if (wrapCount > 0)
            std::copy_n(specRingR.data(), wrapCount, specWork.data() + tailCount);
    }
    else
    {
        for (int i = 0; i < tailCount; ++i)
            specWork[static_cast<size_t>(i)] = 0.5f * (specRingL[static_cast<size_t>(start + i)] + specRingR[static_cast<size_t>(start + i)]);
        for (int i = 0; i < wrapCount; ++i)
            specWork[static_cast<size_t>(tailCount + i)] = 0.5f * (specRingL[static_cast<size_t>(i)] + specRingR[static_cast<size_t>(i)]);
    }

    juce::FloatVectorOperations::multiply(specWork.data(), specWinLut.data(), fftSize);
    std::fill(specWork.begin() + fftSize, specWork.begin() + fftSize * 2, 0.0f);
    fft.performFrequencyOnlyForwardTransform(specWork.data());

    const int nyquistBin = fftSize / 2;
    const double binHz = sampleRate / static_cast<double>(fftSize);
    const double nyquistHz = sampleRate * 0.5;
    const float invN = static_cast<float>(2.0 / std::max(1.0, specWinSum));

    CurveArray col {};
    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const float n = static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1);
        const float fc = normToFreq(n);
        if (fc >= static_cast<float>(nyquistHz * 0.992))
        {
            col[static_cast<size_t>(i)] = -140.0f;
            continue;
        }
        const double bExact = static_cast<double>(fc) / binHz;
        if (bExact < 0.75)
        {
            col[static_cast<size_t>(i)] = -140.0f;
            continue;
        }
        const int b0 = std::clamp(static_cast<int>(std::floor(bExact)), 1, nyquistBin - 2);
        const int b1 = b0 + 1;
        const double frac = std::clamp(bExact - static_cast<double>(b0), 0.0, 1.0);
        const double m0 = static_cast<double>(specWork[static_cast<size_t>(b0)] * invN);
        const double m1 = static_cast<double>(specWork[static_cast<size_t>(b1)] * invN);
        const double p = (m0 * m0) * (1.0 - frac) + (m1 * m1) * frac;
        col[static_cast<size_t>(i)] = (p <= 1.0e-14)
                                          ? -140.0f
                                          : std::clamp(static_cast<float>(10.0 * std::log10(p)), -140.0f, 12.0f);
    }

    specColumns[static_cast<size_t>(specWriteCol)] = col;
    specWriteCol = (specWriteCol + 1) % kSpectrogramCols;
    if (specColCount < kSpectrogramCols)
        ++specColCount;
    ++specFrameCounter;
}

void SpectrumAnalyzer::updateStereoMetrics(const float* left, const float* right, int numSamples,
                                           float scopePersistence01)
{
    const float persist = std::clamp(scopePersistence01, 0.1f, 0.96f);
    for (float& e : spdEnergy)
        e *= persist;

    const int step = std::max(1, numSamples / 32);
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = sanitizeSample(left[i]);
        const float r = (right != nullptr) ? sanitizeSample(right[i]) : l;

        if ((i % step) == 0)
        {
            scopeL[static_cast<size_t>(scopeWriteIdx)] = l;
            scopeR[static_cast<size_t>(scopeWriteIdx)] = r;
            scopeWriteIdx = (scopeWriteIdx + 1) % kScopePoints;
        }

        const float mid = 0.70710678f * (l + r);
        const float side = 0.70710678f * (l - r);
        const float energy = l * l + r * r;
        if (energy > 1.0e-10f)
        {
            const float magAngle = std::atan2(std::abs(side), std::abs(mid));
            const float lrSign = (r * r > l * l) ? 1.0f : -1.0f;
            const float signedNorm = lrSign * (magAngle / juce::MathConstants<float>::halfPi);
            const int bin = std::clamp(static_cast<int>(std::floor((signedNorm * 0.5f + 0.5f) * static_cast<float>(kSpdBins))),
                                       0, kSpdBins - 1);
            spdEnergy[static_cast<size_t>(bin)] += energy * (1.0f - persist) * 2.5f;
        }
    }

    for (int b = 0; b < kSpdBins; ++b)
    {
        const float e = spdEnergy[static_cast<size_t>(b)];
        spdBinsDb[static_cast<size_t>(b)] = (e <= 1.0e-9f)
                                                ? -90.0f
                                                : std::clamp(static_cast<float>(10.0 * std::log10(e)), -90.0f, 0.0f);
    }
}

const SpectrumAnalyzer::CurveArray& SpectrumAnalyzer::getAvgMaxCurve() const noexcept
{
    return avgCaptured ? capturedCurve : avgMaxCurve;
}

void SpectrumAnalyzer::clearAvgMax() noexcept
{
    avgMaxCurve.fill(-140.0f);
    cumulAvgCurve.fill(-140.0f);
    cumulFrames = 0;
    avgCaptured = false;
    capturedCurve.fill(-140.0f);
}

void SpectrumAnalyzer::captureAvgMax() noexcept
{
    capturedCurve = avgMaxCurve;
    avgCaptured = true;
}

void SpectrumAnalyzer::releaseCapture() noexcept
{
    avgCaptured = false;
}

void SpectrumAnalyzer::setCapturedCurve(const CurveArray& curve) noexcept
{
    capturedCurve = curve;
    avgCaptured = true;
}

float SpectrumAnalyzer::computeAutoMatchOffsetDb() const noexcept
{
    if (!hasReference)
        return 0.0f;

    double sumLive = 0.0;
    double sumRef = 0.0;
    int count = 0;

    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const float hz = normToFreq(static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1));
        if (hz < 100.0f || hz > 8000.0f)
            continue;
        if (liveCurveL[static_cast<size_t>(i)] > -115.0f && referenceCurve[static_cast<size_t>(i)] > -115.0f)
        {
            sumLive += static_cast<double>(liveCurveL[static_cast<size_t>(i)]);
            sumRef += static_cast<double>(referenceCurve[static_cast<size_t>(i)]);
            ++count;
        }
    }

    if (count == 0)
        return 0.0f;
    return std::clamp(static_cast<float>((sumLive - sumRef) / static_cast<double>(count)), -36.0f, 36.0f);
}

bool SpectrumAnalyzer::analyzeAudioFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return false;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return false;

    const double fileSr = reader->sampleRate;
    const int fftOrder = 13; // 8192 for balanced file analysis
    const int fftSize = 1 << fftOrder;
    juce::dsp::FFT fileFft(fftOrder);

    std::vector<float> win;
    float winGainComp = 2.8f;
    fillWindow(win, fftSize, RtaWindow::BlackmanHarris, winGainComp);

    const int numChannels = std::min(2, static_cast<int>(reader->numChannels));
    const juce::int64 maxFramesToRead = std::min<juce::int64>(reader->lengthInSamples, static_cast<juce::int64>(fileSr * 120.0));
    const int hop = fftSize;
    juce::AudioBuffer<float> chunk(numChannels, fftSize);
    std::vector<float> work(static_cast<size_t>(fftSize * 2), 0.0f);
    std::vector<double> meanDb(static_cast<size_t>(kSpectrumPoints), 0.0);
    std::vector<double> m2Db(static_cast<size_t>(kSpectrumPoints), 0.0);
    int framesAnalyzed = 0;

    const double binHz = fileSr / static_cast<double>(fftSize);
    const int nyquistBin = fftSize / 2;
    const double fileNyquist = fileSr * 0.5;
    const float invN = (2.0f * winGainComp) / static_cast<float>(fftSize);

    for (juce::int64 pos = 0; pos + fftSize <= maxFramesToRead; pos += hop)
    {
        chunk.clear();
        if (!reader->read(&chunk, 0, fftSize, pos, true, true))
            break;

        const float* ch0 = chunk.getReadPointer(0);
        const float* ch1 = (numChannels >= 2) ? chunk.getReadPointer(1) : ch0;

        for (int i = 0; i < fftSize; ++i)
            work[static_cast<size_t>(i)] = 0.5f * (sanitizeSample(ch0[i]) + sanitizeSample(ch1[i])) * win[static_cast<size_t>(i)];

        std::fill(work.begin() + fftSize, work.end(), 0.0f);
        fileFft.performFrequencyOnlyForwardTransform(work.data());
        ++framesAnalyzed;

        for (int i = 0; i < kSpectrumPoints; ++i)
        {
            const float fc = normToFreq(static_cast<float>(i) / static_cast<float>(kSpectrumPoints - 1));
            double frameDb = -130.0;
            if (fc < static_cast<float>(fileNyquist * 0.99))
            {
                const double bExact = static_cast<double>(fc) / binHz;
                if (bExact >= 0.75)
                {
                    const int b0 = std::clamp(static_cast<int>(std::floor(bExact)), 1, nyquistBin - 2);
                    const double frac = std::clamp(bExact - static_cast<double>(b0), 0.0, 1.0);
                    const double m0 = static_cast<double>(work[static_cast<size_t>(b0)] * invN);
                    const double m1 = static_cast<double>(work[static_cast<size_t>(b0 + 1)] * invN);
                    const double p = (m0 * m0) * (1.0 - frac) + (m1 * m1) * frac;
                    frameDb = std::clamp(10.0 * std::log10(std::max(1.0e-13, p)), -130.0, 12.0);
                }
            }

            // Welford online mean & variance for real P15..P85 dynamic spread
            const size_t si = static_cast<size_t>(i);
            const double delta = frameDb - meanDb[si];
            meanDb[si] += delta / static_cast<double>(framesAnalyzed);
            m2Db[si] += delta * (frameDb - meanDb[si]);
        }
    }

    if (framesAnalyzed == 0)
        return false;

    CurveArray extracted {};
    CurveArray p15 {};
    CurveArray p85 {};
    for (int i = 0; i < kSpectrumPoints; ++i)
    {
        const size_t si = static_cast<size_t>(i);
        const float mean = static_cast<float>(meanDb[si]);
        const float stddev = (framesAnalyzed > 1)
                                 ? static_cast<float>(std::sqrt(std::max(0.0, m2Db[si] / static_cast<double>(framesAnalyzed - 1))))
                                 : 2.5f;
        const float halfBand = std::clamp(stddev * 1.04f, 1.0f, 9.0f);
        extracted[si] = mean;
        p15[si] = std::clamp(mean - halfBand, -130.0f, 12.0f);
        p85[si] = std::clamp(mean + halfBand, -130.0f, 12.0f);
    }

    setReferenceCurves(extracted, p15, p85, file.getFileName());
    return true;
}

void SpectrumAnalyzer::setReferenceCurve(const CurveArray& curve, const juce::String& name)
{
    CurveArray p15 {};
    CurveArray p85 {};
    for (size_t i = 0; i < kSpectrumPoints; ++i)
    {
        p15[i] = curve[i] - 2.2f;
        p85[i] = curve[i] + 2.2f;
    }
    setReferenceCurves(curve, p15, p85, name);
}

void SpectrumAnalyzer::setReferenceCurves(const CurveArray& mean, const CurveArray& p15, const CurveArray& p85,
                                          const juce::String& name)
{
    referenceCurve = mean;
    referenceP15Curve = p15;
    referenceP85Curve = p85;
    referenceName = name;
    hasReference = true;
}

void SpectrumAnalyzer::clearReferenceCurve() noexcept
{
    referenceCurve.fill(-140.0f);
    referenceP15Curve.fill(-140.0f);
    referenceP85Curve.fill(-140.0f);
    referenceName.clear();
    hasReference = false;
}

void SpectrumAnalyzer::clearLiveCurves() noexcept
{
    std::fill(rtaRingL.begin(), rtaRingL.end(), 0.0f);
    std::fill(rtaRingR.begin(), rtaRingR.end(), 0.0f);
    rtaRingWrite = 0;
    rtaHopAccum = 0;
    hasPushedRtaSamples = false;
    hasCachedRtaCfg = false;
    hasPushedRtaSamples = false;

    liveCurveL.fill(-140.0f);
    liveCurveR.fill(-140.0f);
    liveRawCurve.fill(-140.0f);
    cumulAvgCurve.fill(-140.0f);
    cumulFrames = 0;
    sigmaEmaMean.fill(-140.0f);
    sigmaEmaVar.fill(0.0f);
    bandCrestDb.fill(0.0f);
}

void SpectrumAnalyzer::syncRtaConfigIfChanged(const RtaConfig& cfg)
{
    const bool same = hasCachedRtaCfg
        && cfg.resolution == cachedRtaCfg.resolution
        && cfg.detector == cachedRtaCfg.detector
        && cfg.weighting == cachedRtaCfg.weighting
        && cfg.channelMode == cachedRtaCfg.channelMode
        && cfg.release == cachedRtaCfg.release
        && cfg.fftMode == cachedRtaCfg.fftMode
        && cfg.smoothing == cachedRtaCfg.smoothing
        && cfg.window == cachedRtaCfg.window
        && std::abs(cfg.overlapPct - cachedRtaCfg.overlapPct) < 0.1f
        && std::abs(cfg.slopeDbPerOct - cachedRtaCfg.slopeDbPerOct) < 0.01f
        && cfg.readType == cachedRtaCfg.readType
        && cfg.align0Db == cachedRtaCfg.align0Db;

    if (same)
        return;

    cachedRtaCfg = cfg;
    hasCachedRtaCfg = true;

    // Reset temporal accumulators cleanly so new mode/slope/smoothing/channel settings apply immediately
    liveCurveL.fill(-140.0f);
    liveCurveR.fill(-140.0f);
    cumulAvgCurve.fill(-140.0f);
    cumulFrames = 0;
    sigmaEmaMean.fill(-140.0f);
    sigmaEmaVar.fill(0.0f);

    if (hasPushedRtaSamples)
        computeRtaFrame(cfg, 0.25f);
}

void SpectrumAnalyzer::clearSpectrogram() noexcept
{
    for (auto& col : specColumns)
        col.fill(-140.0f);
    specWriteCol = 0;
    specColCount = 0;
    ++specFrameCounter;
    ++specClearGeneration;
}

const SpectrumAnalyzer::CurveArray& SpectrumAnalyzer::getSpectrogramColumn(int ageOrderIdx) const noexcept
{
    static const CurveArray kEmpty = [] {
        CurveArray c {};
        c.fill(-140.0f);
        return c;
    }();
    if (ageOrderIdx < 0 || ageOrderIdx >= specColCount)
        return kEmpty;

    const int start = (specWriteCol - specColCount + kSpectrogramCols) % kSpectrogramCols;
    const int idx = (start + ageOrderIdx) % kSpectrogramCols;
    return specColumns[static_cast<size_t>(idx)];
}
} // namespace obelisk::analyzer::dsp
