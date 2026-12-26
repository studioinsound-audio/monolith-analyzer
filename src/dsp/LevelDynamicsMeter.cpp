#include "LevelDynamicsMeter.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::dsp
{
void LevelDynamicsMeter::initTruePeakCoeffs() noexcept
{
    // Windowed-sinc (Kaiser-style Hann/Blackman blend) 48-tap 4x interpolator (12 taps per phase)
    constexpr double halfSpan = static_cast<double>(kTapsPerPhase) * 0.5;
    for (int phase = 0; phase < kOversampleFactor; ++phase)
    {
        const double frac = static_cast<double>(phase) / static_cast<double>(kOversampleFactor);
        double sum = 0.0;
        for (int tap = 0; tap < kTapsPerPhase; ++tap)
        {
            const double x = (static_cast<double>(tap) - halfSpan + 1.0) - frac;
            const double sinc = (std::abs(x) < 1.0e-9)
                                    ? 1.0
                                    : std::sin(juce::MathConstants<double>::pi * x) /
                                          (juce::MathConstants<double>::pi * x);
            // Blackman window over [-halfSpan .. +halfSpan]
            const double u = (static_cast<double>(tap) + 0.5 - frac) / static_cast<double>(kTapsPerPhase);
            const double win = (u >= 0.0 && u <= 1.0)
                                   ? (0.42 - 0.50 * std::cos(2.0 * juce::MathConstants<double>::pi * u)
                                      + 0.08 * std::cos(4.0 * juce::MathConstants<double>::pi * u))
                                   : 0.0;
            const double h = sinc * win;
            tpCoeffs[static_cast<size_t>(phase)][static_cast<size_t>(tap)] = static_cast<float>(h);
            sum += h;
        }
        if (std::abs(sum) > 1.0e-9)
        {
            for (int tap = 0; tap < kTapsPerPhase; ++tap)
                tpCoeffs[static_cast<size_t>(phase)][static_cast<size_t>(tap)] /= static_cast<float>(sum);
        }
    }
}

void LevelDynamicsMeter::prepare(double newSampleRate) noexcept
{
    sampleRate = std::clamp(newSampleRate, 22050.0, 384000.0);
    initTruePeakCoeffs();

    auto timeConstCoeff = [this](double tauSeconds) noexcept -> float
    {
        return static_cast<float>(std::exp(-1.0 / (std::max(1.0, sampleRate) * tauSeconds)));
    };

    rmsCoeff = timeConstCoeff(static_cast<double>(rmsIntegrationMs) * 0.001);
    peakDecayCoeff = timeConstCoeff(0.450);  // smooth peak bar decay
    corrCoeff = timeConstCoeff(0.150);       // 150 ms phase correlator
    balanceCoeff = timeConstCoeff(3.000);    // 3.0 s L/R channel balance
    vuCoeff = timeConstCoeff(0.300);         // 300 ms VU meter averaging
    ppmAttackCoeff = timeConstCoeff(0.005);  // 5 ms fast PPM transient capture
    ppmReleaseCoeff = timeConstCoeff(0.850); // ~1.7 s / 20 dB PPM fall
    drSlowCoeff = timeConstCoeff(1.200);

    auto makeBtLp = [this](double fc) noexcept -> BiquadState
    {
        constexpr double q = 0.7071067811865475;
        const double k = std::tan(juce::MathConstants<double>::pi * std::clamp(fc, 10.0, sampleRate * 0.44) / sampleRate);
        const double norm = 1.0 / (1.0 + k / q + k * k);
        BiquadState bq;
        bq.b0 = k * k * norm; bq.b1 = 2.0 * bq.b0; bq.b2 = bq.b0;
        bq.a1 = 2.0 * (k * k - 1.0) * norm; bq.a2 = (1.0 - k / q + k * k) * norm;
        return bq;
    };
    auto makeBtHp = [this](double fc) noexcept -> BiquadState
    {
        constexpr double q = 0.7071067811865475;
        const double k = std::tan(juce::MathConstants<double>::pi * std::clamp(fc, 10.0, sampleRate * 0.44) / sampleRate);
        const double norm = 1.0 / (1.0 + k / q + k * k);
        BiquadState bq;
        bq.b0 = norm; bq.b1 = -2.0 * norm; bq.b2 = norm;
        bq.a1 = 2.0 * (k * k - 1.0) * norm; bq.a2 = (1.0 - k / q + k * k) * norm;
        return bq;
    };
    for (int c = 0; c < 2; ++c)
    {
        const size_t ci = static_cast<size_t>(c);
        mbLp250[ci] = makeBtLp(250.0);
        mbHp250[ci] = makeBtHp(250.0);
        mbLp4000[ci] = makeBtLp(4000.0);
        mbHp4000[ci] = makeBtHp(4000.0);
    }

    reset();
}

void LevelDynamicsMeter::reset() noexcept
{
    for (auto& dl : tpDelayLine)
        dl.fill(0.0f);
    tpDelayIdx.fill(0);

    rmsSqL = rmsSqR = rmsSqSum = rmsSqMid = rmsSqSide = 0.0;
    corrCross = corrSqL = corrSqR = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        const size_t ci = static_cast<size_t>(c);
        mbLp250[ci].reset();
        mbHp250[ci].reset();
        mbLp4000[ci].reset();
        mbHp4000[ci].reset();
    }
    mbCorrCross.fill(0.0);
    mbCorrSqL.fill(0.0);
    mbCorrSqR.fill(0.0);
    balSqL = 0.0;
    balSqR = 0.0;

    samplePeakLinL = samplePeakLinR = samplePeakLinSum = 0.0f;
    truePeakLinL = truePeakLinR = truePeakLinSum = 0.0f;
    peakHoldDbL = peakHoldDbR = peakHoldDbSum = -140.0f;

    consecutiveOverL = consecutiveOverR = 0;
    overL = overR = false;

    vuEnvLin = 0.0f;
    ppmEnvLin = 0.0f;
    drUpperDb = -140.0f;
    drLowerDb = -140.0f;
}

void LevelDynamicsMeter::setVuReferenceDb(float refDb) noexcept
{
    vuReferenceDb = std::clamp(refDb, -30.0f, -6.0f);
}

void LevelDynamicsMeter::setUseTruePeak(bool enableTruePeak) noexcept
{
    useTruePeak = enableTruePeak;
}

void LevelDynamicsMeter::setRmsIntegrationMs(float ms) noexcept
{
    const float clamped = std::clamp(ms, 50.0f, 2000.0f);
    if (std::abs(clamped - rmsIntegrationMs) < 1.0f)
        return;
    rmsIntegrationMs = clamped;
    rmsCoeff = static_cast<float>(std::exp(-1.0 / (std::max(1.0, sampleRate) * (static_cast<double>(clamped) * 0.001))));
}

void LevelDynamicsMeter::resetPeakHold(int channelIndex) noexcept
{
    if (channelIndex == 0 || channelIndex == -1)
        peakHoldDbL = -140.0f;
    if (channelIndex == 1 || channelIndex == -1)
        peakHoldDbR = -140.0f;
    if (channelIndex == 2 || channelIndex == -1)
        peakHoldDbSum = -140.0f;
}

void LevelDynamicsMeter::resetOver(int channelIndex) noexcept
{
    if (channelIndex == 0 || channelIndex == -1)
    {
        overL = false;
        consecutiveOverL = 0;
    }
    if (channelIndex == 1 || channelIndex == -1)
    {
        overR = false;
        consecutiveOverR = 0;
    }
}

float LevelDynamicsMeter::processTruePeakSample(int ch, float sample) noexcept
{
    const size_t c = static_cast<size_t>(ch);
    int idx = tpDelayIdx[c];
    tpDelayLine[c][static_cast<size_t>(idx)] = sample;

    float maxAbs = std::abs(sample);
    for (int phase = 1; phase < kOversampleFactor; ++phase)
    {
        float acc = 0.0f;
        int d = idx;
        for (int tap = 0; tap < kTapsPerPhase; ++tap)
        {
            acc += tpCoeffs[static_cast<size_t>(phase)][static_cast<size_t>(tap)]
                 * tpDelayLine[c][static_cast<size_t>(d)];
            d = (d - 1 + kTapsPerPhase) % kTapsPerPhase;
        }
        maxAbs = std::max(maxAbs, std::abs(acc));
    }

    tpDelayIdx[c] = (idx + 1) % kTapsPerPhase;
    return maxAbs;
}

void LevelDynamicsMeter::process(const float* left, const float* right, int numSamples, int numChannels) noexcept
{
    if (numSamples <= 0 || left == nullptr)
        return;

    const bool hasStereo = (numChannels >= 2 && right != nullptr);
    const double oneMinusRms = 1.0 - static_cast<double>(rmsCoeff);
    const double oneMinusCorr = 1.0 - static_cast<double>(corrCoeff);
    const double oneMinusBal = 1.0 - static_cast<double>(balanceCoeff);

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = sanitizeSample(left[i]);
        const float r = hasStereo ? sanitizeSample(right[i]) : l;

        // Sample peak + OVER (>3 consecutive 0 dBFS samples => 4+ samples)
        const float absL = std::abs(l);
        const float absR = std::abs(r);

        if (absL >= 1.0f)
        {
            if (++consecutiveOverL > 3)
                overL = true;
        }
        else
        {
            consecutiveOverL = 0;
        }

        if (hasStereo)
        {
            if (absR >= 1.0f)
            {
                if (++consecutiveOverR > 3)
                    overR = true;
            }
            else
            {
                consecutiveOverR = 0;
            }
        }

        // L+R - 6 dB sum (0.5 * (L + R) for peak/RMS evaluation)
        const float sumSignal = 0.5f * (l + r);
        const float absSum = std::abs(sumSignal);

        samplePeakLinL = std::max(absL, samplePeakLinL * peakDecayCoeff);
        samplePeakLinR = std::max(absR, samplePeakLinR * peakDecayCoeff);
        samplePeakLinSum = std::max(absSum, samplePeakLinSum * peakDecayCoeff);

        const float tpL = processTruePeakSample(0, l);
        const float tpR = hasStereo ? processTruePeakSample(1, r) : tpL;
        const float tpSum = 0.5f * (tpL + tpR);

        truePeakLinL = std::max(tpL, truePeakLinL * peakDecayCoeff);
        truePeakLinR = std::max(tpR, truePeakLinR * peakDecayCoeff);
        truePeakLinSum = std::max(tpSum, truePeakLinSum * peakDecayCoeff);

        const float holdSrcL = useTruePeak ? tpL : absL;
        const float holdSrcR = useTruePeak ? tpR : absR;
        const float holdSrcSum = useTruePeak ? tpSum : absSum;

        peakHoldDbL = std::max(peakHoldDbL, linearToDb(holdSrcL));
        peakHoldDbR = std::max(peakHoldDbR, linearToDb(holdSrcR));
        peakHoldDbSum = std::max(peakHoldDbSum, linearToDb(holdSrcSum));

        // RMS & Mid/Side (0.70710678 preserves total energy: M^2 + S^2 = L^2 + R^2)
        const double dl = static_cast<double>(l);
        const double dr = static_cast<double>(r);
        const double dm = 0.7071067811865475 * (dl + dr);
        const double ds = 0.7071067811865475 * (dl - dr);
        const double dsum = 0.5 * (dl + dr);

        rmsSqL = rmsSqL * rmsCoeff + dl * dl * oneMinusRms;
        rmsSqR = rmsSqR * rmsCoeff + dr * dr * oneMinusRms;
        rmsSqSum = rmsSqSum * rmsCoeff + dsum * dsum * oneMinusRms;
        rmsSqMid = rmsSqMid * rmsCoeff + dm * dm * oneMinusRms;
        rmsSqSide = rmsSqSide * rmsCoeff + ds * ds * oneMinusRms;

        // Phase correlation (broadband + multiband <250, 250..4k, >4k) & 3s L/R balance
        corrCross = corrCross * corrCoeff + (dl * dr) * oneMinusCorr;
        corrSqL = corrSqL * corrCoeff + (dl * dl) * oneMinusCorr;
        corrSqR = corrSqR * corrCoeff + (dr * dr) * oneMinusCorr;

        balSqL = balSqL * balanceCoeff + (dl * dl) * oneMinusBal;
        balSqR = balSqR * balanceCoeff + (dr * dr) * oneMinusBal;

        const double lowL = mbLp250[0].process(dl);
        const double lowR = mbLp250[1].process(dr);
        const double remL = mbHp250[0].process(dl);
        const double remR = mbHp250[1].process(dr);
        const double midL = mbLp4000[0].process(remL);
        const double midR = mbLp4000[1].process(remR);
        const double hiL  = mbHp4000[0].process(remL);
        const double hiR  = mbHp4000[1].process(remR);

        const double bandL[3] = { lowL, midL, hiL };
        const double bandR[3] = { lowR, midR, hiR };
        for (size_t b = 0; b < 3; ++b)
        {
            mbCorrCross[b] = mbCorrCross[b] * corrCoeff + (bandL[b] * bandR[b]) * oneMinusCorr;
            mbCorrSqL[b]   = mbCorrSqL[b]   * corrCoeff + (bandL[b] * bandL[b]) * oneMinusCorr;
            mbCorrSqR[b]   = mbCorrSqR[b]   * corrCoeff + (bandR[b] * bandR[b]) * oneMinusCorr;
        }

        // Classic VU (rectified average ~300 ms) & PPM (fast attack / slow decay)
        const float rectAvg = 0.5f * (absL + absR);
        // Sine-wave calibration: average rectified of full-scale sine is 2/pi -> scale by pi/(2*sqrt(2)) so RMS aligns
        const float vuCalibrated = rectAvg * 1.1107207f;
        vuEnvLin = vuEnvLin * vuCoeff + vuCalibrated * (1.0f - vuCoeff);

        const float maxAbs = std::max(absL, absR);
        if (maxAbs > ppmEnvLin)
            ppmEnvLin = ppmEnvLin * ppmAttackCoeff + maxAbs * (1.0f - ppmAttackCoeff);
        else
            ppmEnvLin = ppmEnvLin * ppmReleaseCoeff;

        // Dynamic Range envelope tracking
        const float instPeakDb = linearToDb(maxAbs);
        const float instRmsDb = linearToDb(static_cast<float>(std::sqrt(0.5 * (rmsSqL + rmsSqR))));
        drUpperDb = drUpperDb < -130.0f ? instPeakDb : (drUpperDb * drSlowCoeff + instPeakDb * (1.0f - drSlowCoeff));
        drLowerDb = drLowerDb < -130.0f ? instRmsDb : (drLowerDb * drSlowCoeff + instRmsDb * (1.0f - drSlowCoeff));
    }
}

LevelDynamicsSnapshot LevelDynamicsMeter::getSnapshot() const noexcept
{
    LevelDynamicsSnapshot s;
    s.samplePeakDbL = linearToDb(samplePeakLinL);
    s.samplePeakDbR = linearToDb(samplePeakLinR);
    s.samplePeakDbSum = linearToDb(samplePeakLinSum);

    s.truePeakDbL = linearToDb(truePeakLinL);
    s.truePeakDbR = linearToDb(truePeakLinR);
    s.truePeakDbSum = linearToDb(truePeakLinSum);

    s.peakHoldDbL = peakHoldDbL;
    s.peakHoldDbR = peakHoldDbR;
    s.peakHoldDbSum = peakHoldDbSum;

    s.rmsDbL = linearToDb(static_cast<float>(std::sqrt(std::max(0.0, rmsSqL))));
    s.rmsDbR = linearToDb(static_cast<float>(std::sqrt(std::max(0.0, rmsSqR))));
    s.rmsDbSum = linearToDb(static_cast<float>(std::sqrt(std::max(0.0, rmsSqSum))));

    s.midRmsDb = linearToDb(static_cast<float>(std::sqrt(std::max(0.0, rmsSqMid))));
    s.sideRmsDb = linearToDb(static_cast<float>(std::sqrt(std::max(0.0, rmsSqSide))));

    const double totalMs = rmsSqMid + rmsSqSide;
    s.midPercent = totalMs > 1.0e-12
                       ? static_cast<float>(100.0 * (rmsSqMid / totalMs))
                       : 100.0f;

    const double denom = std::sqrt(std::max(0.0, corrSqL * corrSqR));
    s.correlation = denom > 1.0e-12
                        ? std::clamp(static_cast<float>(corrCross / denom), -1.0f, 1.0f)
                        : 1.0f;

    auto calcBandCorr = [&](size_t b) noexcept -> float
    {
        const double d = std::sqrt(std::max(0.0, mbCorrSqL[b] * mbCorrSqR[b]));
        return d > 1.0e-14 ? std::clamp(static_cast<float>(mbCorrCross[b] / d), -1.0f, 1.0f) : 1.0f;
    };
    s.corrLow  = calcBandCorr(0);
    s.corrMid  = calcBandCorr(1);
    s.corrHigh = calcBandCorr(2);

    if (balSqL > 1.0e-14 || balSqR > 1.0e-14)
    {
        const double ratio = std::max(1.0e-14, balSqR) / std::max(1.0e-14, balSqL);
        s.lrBalanceDb = std::clamp(static_cast<float>(10.0 * std::log10(ratio)), -12.0f, 12.0f);
    }
    else
    {
        s.lrBalanceDb = 0.0f;
    }

    const float avgPeakDb = 0.5f * (s.samplePeakDbL + s.samplePeakDbR);
    const float avgRmsDb = 0.5f * (s.rmsDbL + s.rmsDbR);
    s.crestFactorDb = std::max(0.0f, avgPeakDb - avgRmsDb);
    s.dynamicRangeDb = std::max(0.0f, drUpperDb - drLowerDb);

    // Calibrate VU/PPM relative to vuReferenceDb (default -18 dBFS => 0 VU)
    s.vuDb = std::clamp(linearToDb(vuEnvLin) - vuReferenceDb, -24.0f, 3.5f);
    s.ppmDb = std::clamp(linearToDb(ppmEnvLin) - vuReferenceDb, -24.0f, 3.5f);

    s.overL = overL;
    s.overR = overR;
    return s;
}
} // namespace obelisk::analyzer::dsp
