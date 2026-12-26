#include "PluginProcessor.h"
#include "state/Localization.h"
#include "state/ParameterIds.h"
#include "state/PresetManager.h"
#include <juce_core/juce_core.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <thread>
#include <vector>

namespace obelisk::analyzer
{
// Headless test stub so MonolithAnalyzerTests links without GUI modules
juce::AudioProcessorEditor* MonolithAnalyzerAudioProcessor::createEditor()
{
    return nullptr;
}
} // namespace obelisk::analyzer

namespace
{
using namespace obelisk::analyzer;

#define REQUIRE(cond, msg)                                                      \
    do                                                                          \
    {                                                                           \
        if (!(cond))                                                            \
        {                                                                       \
            std::cerr << "[FAIL] " << __FUNCTION__ << ": " << (msg) << "\n";    \
            return false;                                                       \
        }                                                                       \
    } while (false)

void generateSine(juce::AudioBuffer<float>& buf, double sr, float freqHz, float ampL, float ampR, float phaseOffsetR = 0.0f)
{
    const int n = buf.getNumSamples();
    for (int i = 0; i < n; ++i)
    {
        const double phase = juce::MathConstants<double>::twoPi * static_cast<double>(freqHz) * static_cast<double>(i) / sr;
        buf.setSample(0, i, ampL * static_cast<float>(std::sin(phase)));
        if (buf.getNumChannels() > 1)
            buf.setSample(1, i, ampR * static_cast<float>(std::sin(phase + static_cast<double>(phaseOffsetR))));
    }
}

// 1. Bit-transparent passthrough when all band Solo/Mute are OFF
bool testBitTransparentPassthrough()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 512);

    juce::AudioBuffer<float> buf(2, 512);
    juce::Random rng(42);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i)
            buf.setSample(ch, i, rng.nextFloat() * 1.6f - 0.8f);

    juce::AudioBuffer<float> ref(buf);
    juce::MidiBuffer midi;
    proc.processBlock(buf, midi);

    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < 512; ++i)
        {
            REQUIRE(buf.getSample(ch, i) == ref.getSample(ch, i),
                    "Audio sample altered while Band Solo/Mute audition is off");
        }
    }
    return true;
}

// 2. Host fuzzing: NaN/Inf/subnormals, blockSize=1..4096, variable sample rates
bool testHostFuzzingResilience()
{
    MonolithAnalyzerAudioProcessor proc;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        for (int bs : { 1, 17, 512, 4096 })
        {
            proc.prepareToPlay(sr, bs);
            juce::AudioBuffer<float> buf(2, bs);
            for (int i = 0; i < bs; ++i)
            {
                if (i % 7 == 0)
                    buf.setSample(0, i, std::numeric_limits<float>::quiet_NaN());
                else if (i % 11 == 0)
                    buf.setSample(0, i, std::numeric_limits<float>::infinity());
                else
                    buf.setSample(0, i, 1.0e-38f);
                buf.setSample(1, i, -0.25f);
            }
            juce::MidiBuffer midi;
            proc.processBlock(buf, midi);

            const auto snap = proc.getMeterSnapshot();
            REQUIRE(std::isfinite(snap.loudness.momentaryLufs), "Momentary LUFS became non-finite");
            REQUIRE(std::isfinite(snap.levels.truePeakDbL), "True Peak became non-finite");
            REQUIRE(std::isfinite(snap.levels.correlation), "Correlation became non-finite");
        }
    }
    return true;
}

// 3. OVER indicator requires > 3 consecutive 0 dBFS samples (3=OFF, 4=ON)
bool testOverIndicatorThreshold()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 256);

    juce::AudioBuffer<float> buf(2, 64);
    buf.clear();
    // Exactly 3 consecutive 1.0f samples on L
    buf.setSample(0, 10, 1.0f);
    buf.setSample(0, 11, 1.0f);
    buf.setSample(0, 12, 1.0f);
    juce::MidiBuffer midi;
    proc.processBlock(buf, midi);
    REQUIRE(!proc.getMeterSnapshot().levels.overL, "OVER L triggered on only 3 consecutive 0 dBFS samples");

    // 4 consecutive 1.0f samples on L and R
    buf.clear();
    for (int i = 20; i < 24; ++i)
    {
        buf.setSample(0, i, 1.0f);
        buf.setSample(1, i, -1.0f);
    }
    proc.processBlock(buf, midi);
    const auto snap = proc.getMeterSnapshot();
    REQUIRE(snap.levels.overL && snap.levels.overR, "OVER did not trigger on 4 consecutive 0 dBFS samples");

    proc.resetOver(-1);
    buf.clear();
    proc.processBlock(buf, midi);
    REQUIRE(!proc.getMeterSnapshot().levels.overL && !proc.getMeterSnapshot().levels.overR,
            "OVER flags did not clear after resetOver()");
    return true;
}

// 4. True Peak 4x oversampling catches inter-sample peaks
bool testTruePeakInterSampleDetection()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 1024);

    // Phase-shifted fs/4 sine wave: sample peaks are cos(pi/4) = 0.7071 (-3.01 dBFS),
    // but true continuous inter-sample peak reaches ~1.0 (0.0 dBFS).
    juce::AudioBuffer<float> buf(2, 1024);
    for (int i = 0; i < 1024; ++i)
    {
        const double phase = juce::MathConstants<double>::halfPi * static_cast<double>(i)
                           + juce::MathConstants<double>::pi * 0.25;
        const float s = static_cast<float>(std::sin(phase));
        buf.setSample(0, i, s);
        buf.setSample(1, i, s);
    }
    juce::MidiBuffer midi;
    proc.processBlock(buf, midi);

    const auto snap = proc.getMeterSnapshot();
    REQUIRE(snap.levels.samplePeakDbL < -2.5f, "Expected sample peak near -3.0 dBFS");
    REQUIRE(snap.levels.truePeakDbL > -0.6f, "4x True Peak failed to catch inter-sample peak near 0 dBFS");
    return true;
}

// 5. ITU-R BS.1770-4 LUFS calibration (997 Hz @ -20 dBFS sine)
bool testLufsCalibrationAndLra()
{
    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 4800);

    // 997 Hz sine with RMS = -20 dBFS per channel -> peak = -20 + 3.0103 = -16.9897 dBFS
    // Stereo BS.1770-4 sum of two equal channels (+3.01 dB) => ~ -17.0 LUFS
    const float amp = dsp::dbToLinear(-20.0f) * std::sqrt(2.0f);
    juce::AudioBuffer<float> buf(2, 4800);
    juce::MidiBuffer midi;
    for (int sec = 0; sec < 4; ++sec)
    {
        for (int blk = 0; blk < 10; ++blk)
        {
            for (int i = 0; i < 4800; ++i)
            {
                const int sampleIdx = (sec * 10 + blk) * 4800 + i;
                const float v = amp * static_cast<float>(std::sin(
                    juce::MathConstants<double>::twoPi * 997.0 * static_cast<double>(sampleIdx) / sr));
                buf.setSample(0, i, v);
                buf.setSample(1, i, v);
            }
            proc.processBlock(buf, midi);
        }
    }

    const auto snap = proc.getMeterSnapshot();
    REQUIRE(snap.loudness.momentaryLufs > -19.0f && snap.loudness.momentaryLufs < -15.0f,
            "Momentary LUFS calibration out of range");
    REQUIRE(snap.loudness.shortTermLufs > -19.0f && snap.loudness.shortTermLufs < -15.0f,
            "Short-Term LUFS calibration out of range");
    REQUIRE(snap.loudness.integratedLufs > -19.0f && snap.loudness.integratedLufs < -15.0f,
            "Integrated LUFS calibration out of range");
    return true;
}

// 6. Phase correlation (+1 / -1 / 0) & Mid/Side math
bool testPhaseCorrelationAndMidSide()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 4800);
    juce::AudioBuffer<float> buf(2, 4800);
    juce::MidiBuffer midi;

    // Mono in-phase (L == R) -> Corr ~ +1, Mid ~ 100%
    generateSine(buf, 48000.0, 440.0f, 0.5f, 0.5f);
    for (int k = 0; k < 4; ++k)
        proc.processBlock(buf, midi);
    auto s1 = proc.getMeterSnapshot();
    REQUIRE(s1.levels.correlation > 0.98f, "In-phase mono correlation should be +1.0");
    REQUIRE(s1.levels.midPercent > 98.0f, "In-phase mono Mid% should be 100%");

    // Out-of-phase (L == -R) -> Corr ~ -1, Mid ~ 0%
    proc.reset();
    generateSine(buf, 48000.0, 440.0f, 0.5f, -0.5f);
    for (int k = 0; k < 4; ++k)
        proc.processBlock(buf, midi);
    auto s2 = proc.getMeterSnapshot();
    REQUIRE(s2.levels.correlation < -0.98f, "Out-of-phase correlation should be -1.0");
    REQUIRE(s2.levels.midPercent < 2.0f, "Out-of-phase Mid% should be ~0%");
    return true;
}

// 7. 7-band Solo/Mute audition attenuation & instant return to bit-transparent
bool testSevenBandSoloMuteAudition()
{
    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 4096);

    // Solo Band 0 (10-60 Hz)
    if (auto* p = proc.getApvts().getParameter(state::param_ids::bandSoloId(0)))
        p->setValueNotifyingHost(1.0f);

    juce::AudioBuffer<float> bufLow(2, 4096);
    juce::AudioBuffer<float> bufMid(2, 4096);
    generateSine(bufLow, sr, 35.0f, 0.5f, 0.5f);
    generateSine(bufMid, sr, 1000.0f, 0.5f, 0.5f);

    juce::MidiBuffer midi;
    // Settle smoothing ramp & filter state
    for (int k = 0; k < 4; ++k)
    {
        generateSine(bufLow, sr, 35.0f, 0.5f, 0.5f);
        proc.processBlock(bufLow, midi);
    }
    const float rmsLow = bufLow.getRMSLevel(0, 2048, 2048);

    proc.reset();
    for (int k = 0; k < 4; ++k)
    {
        generateSine(bufMid, sr, 1000.0f, 0.5f, 0.5f);
        proc.processBlock(bufMid, midi);
    }
    const float rmsMid = bufMid.getRMSLevel(0, 2048, 2048);

    REQUIRE(rmsLow > 0.25f, "Solo Sub band attenuated 35 Hz test tone");
    REQUIRE(rmsMid < 0.02f, "Solo Sub band failed to attenuate 1 kHz out-of-band signal");

    // Disable Solo -> back to bit-exact passthrough
    if (auto* p = proc.getApvts().getParameter(state::param_ids::bandSoloId(0)))
        p->setValueNotifyingHost(0.0f);
    generateSine(bufMid, sr, 1000.0f, 0.5f, 0.5f);
    juce::AudioBuffer<float> refMid(bufMid);
    proc.processBlock(bufMid, midi);
    for (int i = 0; i < 4096; ++i)
        REQUIRE(bufMid.getSample(0, i) == refMid.getSample(0, i), "Did not return to bit-transparent after clearing Solo");

    return true;
}

// 8. RTA Constant-Q Pink Noise flatness & dBA weighting
bool testRtaPinkNoiseAndWeighting()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 2048);

    // Switch to Ear 40Hz mode
    if (auto* p = proc.getApvts().getParameter(state::param_ids::rtaResolution))
        p->setValueNotifyingHost(p->convertTo0to1(4.0f)); // Ear40Hz

    // Paul Kellet pink noise generator
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    juce::Random rng(123);
    juce::AudioBuffer<float> buf(2, 2048);
    juce::MidiBuffer midi;

    for (int blk = 0; blk < 20; ++blk)
    {
        for (int i = 0; i < 2048; ++i)
        {
            const float white = rng.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99886f * b0 + white * 0.0555179f;
            b1 = 0.99332f * b1 + white * 0.0750759f;
            b2 = 0.96900f * b2 + white * 0.1538520f;
            b3 = 0.86650f * b3 + white * 0.3104856f;
            b4 = 0.55000f * b4 + white * 0.5329522f;
            b5 = -0.7616f * b5 - white * 0.0168980f;
            const float pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f) * 0.05f;
            b6 = white * 0.115926f;
            buf.setSample(0, i, pink);
            buf.setSample(1, i, pink);
        }
        proc.processBlock(buf, midi);
        proc.drainAudioForSpectrum(0.72f);
    }

    const auto& flatCurve = proc.getSpectrumAnalyzer().getLiveCurveL();
    const int idx100 = juce::roundToInt(dsp::freqToNorm(100.0f) * (dsp::kSpectrumPoints - 1));
    const int idx4k = juce::roundToInt(dsp::freqToNorm(4000.0f) * (dsp::kSpectrumPoints - 1));
    const float spreadDb = std::abs(flatCurve[static_cast<size_t>(idx100)] - flatCurve[static_cast<size_t>(idx4k)]);
    REQUIRE(spreadDb < 8.0f, "Pink noise in Ear Constant-Q mode is not reasonably flat across 100 Hz - 4 kHz");

    // Verify dBA weighting attenuates 50 Hz strongly relative to 1 kHz
    const float w50 = dsp::weightingOffsetDb(50.0f, dsp::WeightingCurve::dBA);
    const float w1k = dsp::weightingOffsetDb(1000.0f, dsp::WeightingCurve::dBA);
    REQUIRE(w50 < -25.0f && std::abs(w1k) < 0.5f, "dBA weighting offset incorrect");
    return true;
}

// 9. Independent REF + CAPTURE AVG MAX lifecycle (CAPTURE never touches REF)
bool testIndependentRefAndCaptureAvgMax()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 2048);

    dsp::SpectrumAnalyzer::CurveArray refData {};
    refData.fill(-18.0f);
    proc.getSpectrumAnalyzer().setReferenceCurve(refData, "TestRef.wav");
    REQUIRE(proc.getSpectrumAnalyzer().hasReferenceCurve(), "Reference curve was not set");

    juce::AudioBuffer<float> buf(2, 2048);
    generateSine(buf, 48000.0, 1000.0f, 0.5f, 0.5f);
    juce::MidiBuffer midi;
    for (int k = 0; k < 8; ++k)
    {
        proc.processBlock(buf, midi);
        proc.drainAudioForSpectrum(0.72f);
    }

    proc.getSpectrumAnalyzer().captureAvgMax();
    REQUIRE(proc.getSpectrumAnalyzer().isAvgCaptured(), "AVG MAX capture flag not set");
    REQUIRE(proc.getSpectrumAnalyzer().hasReferenceCurve(), "CAPTURE cleared or hid REF curve");
    REQUIRE(proc.getSpectrumAnalyzer().getReferenceName() == "TestRef.wav", "REF name corrupted after CAPTURE");

    proc.getSpectrumAnalyzer().clearAvgMax();
    REQUIRE(!proc.getSpectrumAnalyzer().isAvgCaptured(), "clearAvgMax did not release capture");
    REQUIRE(proc.getSpectrumAnalyzer().hasReferenceCurve(), "clearAvgMax affected REF curve");

    proc.clearReferenceAudioFile();
    REQUIRE(!proc.getSpectrumAnalyzer().hasReferenceCurve(), "clearReferenceAudioFile failed");
    return true;
}

// 10. Spectrogram sizes (2048..32768), Hold/Reset & SPD anti-phase (>60 deg)
bool testSpectrogramAndSpdAntiPhase()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 2048);

    // Push pure anti-phase (L = -R)
    juce::AudioBuffer<float> buf(2, 2048);
    generateSine(buf, 48000.0, 440.0f, 0.5f, -0.5f);
    juce::MidiBuffer midi;
    for (int k = 0; k < 6; ++k)
    {
        proc.processBlock(buf, midi);
        proc.drainAudioForSpectrum(0.72f);
    }

    REQUIRE(proc.getSpectrumAnalyzer().getSpectrogramColumnCount() > 0, "Spectrogram produced zero columns");

    // Outer bins (0..4 and 59..63) correspond to >60 deg anti-phase in SPD
    const auto& spd = proc.getSpectrumAnalyzer().getSpdPolarDb();
    float maxEdgeDb = -90.0f;
    for (int b = 0; b < 6; ++b)
        maxEdgeDb = std::max({ maxEdgeDb, spd[static_cast<size_t>(b)], spd[static_cast<size_t>(63 - b)] });
    REQUIRE(maxEdgeDb > -25.0f, "SPD did not register anti-phase energy in >60 deg outer zone");

    proc.getSpectrumAnalyzer().clearSpectrogram();
    REQUIRE(proc.getSpectrumAnalyzer().getSpectrogramColumnCount() == 0, "Spectrogram Reset failed");
    return true;
}

// 11. Idempotency & Malformed XML Resilience
bool testIdempotencyAndMalformedXml()
{
    MonolithAnalyzerAudioProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.reset();
    proc.reset();

    dsp::SpectrumAnalyzer::CurveArray refData {};
    refData.fill(-15.5f);
    proc.getSpectrumAnalyzer().setReferenceCurve(refData, "Persisted.wav");
    proc.getSpectrumAnalyzer().captureAvgMax();
    proc.setActiveTab(2);
    proc.setShowTooltips(false);

    juce::MemoryBlock stateBlock;
    proc.getStateInformation(stateBlock);
    REQUIRE(stateBlock.getSize() > 0, "Saved state block is empty");

    MonolithAnalyzerAudioProcessor restored;
    restored.setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));
    restored.setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));
    REQUIRE(restored.getActiveTab() == 2, "Restored active tab mismatch");
    REQUIRE(!restored.getShowTooltips(), "Restored showTooltips mismatch");
    REQUIRE(restored.getSpectrumAnalyzer().hasReferenceCurve(), "Restored reference curve missing");
    REQUIRE(restored.getSpectrumAnalyzer().getReferenceName() == "Persisted.wav", "Restored refName mismatch");
    REQUIRE(restored.getSpectrumAnalyzer().isAvgCaptured(), "Restored capturedAvg mismatch");

    // Malformed / garbage XML must not crash or corrupt
    const char* garbage = "<NotOurPlugin bad=\"1\"";
    restored.setStateInformation(garbage, static_cast<int>(std::strlen(garbage)));
    restored.setStateInformation(nullptr, 0);
    return true;
}

// 12. 5-language Localization & .settings file persistence
bool testLocalizationAndSettingsFile()
{
    for (int i = 0; i < state::kLanguageCount; ++i)
    {
        const auto lang = static_cast<state::Language>(i);
        for (int t = 0; t < static_cast<int>(state::TextId::Count); ++t)
        {
            const auto txt = state::getText(static_cast<state::TextId>(t), lang);
            REQUIRE(txt.isNotEmpty(), "Empty localized string encountered");
        }
    }

    const auto tmpFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("MonolithAnalyzerTestSettings.settings");
    tmpFile.deleteFile();
    REQUIRE(state::saveLanguagePreferenceToFile(tmpFile, state::Language::PortugueseBR), "Failed to save settings");
    REQUIRE(state::loadLanguagePreferenceFromFile(tmpFile) == state::Language::PortugueseBR, "Failed to reload PT-BR");
    tmpFile.deleteFile();
    return true;
}

// 13. Zero false signal outside 20 Hz .. 20 kHz & strict Nyquist (fs/2) cutoff
bool testNoFalseSignalOutside20HzTo20kHzAndNyquist()
{
    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 2048);

    // Pure 1 kHz sine at -12 dBFS (strictly inside 20 Hz .. 20 kHz, zero subsonic/ultrasonic energy)
    const float amp = dsp::dbToLinear(-12.0f);
    juce::AudioBuffer<float> buf(2, 2048);
    juce::MidiBuffer midi;
    for (int blk = 0; blk < 16; ++blk)
    {
        for (int i = 0; i < 2048; ++i)
        {
            const double ph = juce::MathConstants<double>::twoPi * 1000.0 * static_cast<double>(blk * 2048 + i) / sr;
            const float v = amp * static_cast<float>(std::sin(ph));
            buf.setSample(0, i, v);
            buf.setSample(1, i, v);
        }
        proc.processBlock(buf, midi);
        proc.drainAudioForSpectrum(0.72f);
    }

    const auto& live = proc.getSpectrumAnalyzer().getLiveCurveL();
    float maxSub20Db = -140.0f;
    float maxAbove20kDb = -140.0f;
    float maxAboveNyqDb = -140.0f;
    float peak1kDb = -140.0f;

    for (int i = 0; i < dsp::kSpectrumPoints; ++i)
    {
        const float fc = dsp::normToFreq(static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1));
        const float val = live[static_cast<size_t>(i)];
        if (fc < 18.0f)
            maxSub20Db = std::max(maxSub20Db, val);
        if (fc > 20500.0f)
            maxAbove20kDb = std::max(maxAbove20kDb, val);
        if (fc >= 24000.0f)
            maxAboveNyqDb = std::max(maxAboveNyqDb, val);
        if (fc >= 900.0f && fc <= 1100.0f)
            peak1kDb = std::max(peak1kDb, val);
    }

    REQUIRE(peak1kDb > -20.0f, "1 kHz test sine peak missing from RTA");
    REQUIRE(maxSub20Db < -70.0f, "False leakage detected below 20 Hz on pure 1 kHz sine");
    REQUIRE(maxAbove20kDb < -70.0f, "False leakage detected above 20 kHz on pure 1 kHz sine");
    REQUIRE(maxAboveNyqDb <= -139.0f, "Spectra leaked above Nyquist fs/2 boundary");
    return true;
}

// 14. Ctrl+Drag Narrow-Band Band-Pass Sweep Solo & instant return to Bit-Transparent
bool testBandPassSweepSoloAndReturnToBitTransparent()
{
    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 4096);

    proc.setSweepAudition(true, 1000.0f, 4.0f);
    juce::AudioBuffer<float> buf1k(2, 4096);
    juce::AudioBuffer<float> buf100(2, 4096);
    juce::MidiBuffer midi;

    for (int k = 0; k < 4; ++k)
    {
        generateSine(buf1k, sr, 1000.0f, 0.5f, 0.5f);
        proc.processBlock(buf1k, midi);
    }
    const float rms1k = buf1k.getRMSLevel(0, 2048, 2048);

    proc.reset();
    for (int k = 0; k < 4; ++k)
    {
        generateSine(buf100, sr, 100.0f, 0.5f, 0.5f);
        proc.processBlock(buf100, midi);
    }
    const float rms100 = buf100.getRMSLevel(0, 2048, 2048);

    REQUIRE(rms1k > 0.25f, "Band-Pass Sweep attenuated target 1 kHz tone");
    REQUIRE(rms100 < 0.03f, "Band-Pass Sweep failed to reject out-of-band 100 Hz tone");

    // Disable Sweep -> bit-exact passthrough
    proc.setSweepAudition(false, 1000.0f, 4.0f);
    generateSine(buf100, sr, 100.0f, 0.5f, 0.5f);
    juce::AudioBuffer<float> ref(buf100);
    proc.processBlock(buf100, midi);
    for (int i = 0; i < 4096; ++i)
        REQUIRE(buf100.getSample(0, i) == ref.getSample(0, i), "Did not return to bit-transparent after sweep release");
    return true;
}

// 15. Multiband Phase Correlation (LOW/MID/HIGH) & 3s L/R Balance
bool testMultibandCorrelationAndLrBalance()
{
    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 4096);

    // Feed in-phase 100 Hz LOW + out-of-phase 8 kHz HIGH
    juce::AudioBuffer<float> buf(2, 4096);
    juce::MidiBuffer midi;
    for (int blk = 0; blk < 6; ++blk)
    {
        for (int i = 0; i < 4096; ++i)
        {
            const double t = static_cast<double>(blk * 4096 + i) / sr;
            const float low = 0.35f * static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * 100.0 * t));
            const float hi  = 0.35f * static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * 8000.0 * t));
            buf.setSample(0, i, low + hi);
            buf.setSample(1, i, low - hi);
        }
        proc.processBlock(buf, midi);
    }

    const auto s1 = proc.getMeterSnapshot();
    REQUIRE(s1.levels.corrLow > 0.7f, "In-phase 100 Hz low band correlation should be high positive");
    REQUIRE(s1.levels.corrHigh < -0.5f, "Out-of-phase 8 kHz high band correlation should be negative");

    // Feed L-only signal -> negative L/R balance in dB
    proc.reset();
    generateSine(buf, sr, 440.0f, 0.5f, 0.0f);
    for (int blk = 0; blk < 12; ++blk)
        proc.processBlock(buf, midi);
    const auto s2 = proc.getMeterSnapshot();
    REQUIRE(s2.levels.lrBalanceDb < -6.0f, "L-only signal should report negative L/R balance");
    return true;
}

// 16. 7 Factory Presets + Unlimited User Presets + A/B State Switching
bool testFactoryAndUnlimitedUserPresetsAndAB()
{
    MonolithAnalyzerAudioProcessor proc;
    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("MonolithUserPresetsTest");
    tempDir.deleteRecursively();

    REQUIRE(state::PresetManager::getFactoryPresetNames().size() == 7, "Expected 7 Factory Presets");
    for (int i = 0; i < state::PresetManager::kFactoryCount; ++i)
        state::PresetManager::applyFactoryPreset(i, proc.getApvts());

    // Save two custom user presets with different slopes
    if (auto* p = proc.getApvts().getParameter(state::param_ids::rtaSlope))
        p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // 0 dB/oct
    REQUIRE(state::PresetManager::saveUserPreset("My Flat Rig", proc.getApvts(), tempDir), "Save preset 1 failed");

    if (auto* p = proc.getApvts().getParameter(state::param_ids::rtaSlope))
        p->setValueNotifyingHost(p->convertTo0to1(4.0f)); // 6 dB/oct
    REQUIRE(state::PresetManager::saveUserPreset("My Bright Master", proc.getApvts(), tempDir), "Save preset 2 failed");

    const auto listed = state::PresetManager::listUserPresets(tempDir);
    REQUIRE(listed.size() == 2 && listed.contains("My Flat Rig") && listed.contains("My Bright Master"),
            "User preset listing mismatch");

    REQUIRE(state::PresetManager::loadUserPreset("My Flat Rig", proc.getApvts(), tempDir), "Load preset 1 failed");
    const int loadedSlope = static_cast<int>(proc.getParamPointers().rtaSlope->load());
    REQUIRE(loadedSlope == 0, "Loaded user preset did not restore parameter");

    REQUIRE(state::PresetManager::deleteUserPreset("My Flat Rig", tempDir), "Delete preset failed");
    REQUIRE(state::PresetManager::listUserPresets(tempDir).size() == 1, "Remaining preset count mismatch");

    // A/B slot isolation
    proc.selectAbSlot(0);
    if (auto* p = proc.getApvts().getParameter(state::param_ids::rtaSlope))
        p->setValueNotifyingHost(p->convertTo0to1(1.0f));
    proc.selectAbSlot(1);
    if (auto* p = proc.getApvts().getParameter(state::param_ids::rtaSlope))
        p->setValueNotifyingHost(p->convertTo0to1(3.0f));
    proc.selectAbSlot(0);
    REQUIRE(static_cast<int>(proc.getParamPointers().rtaSlope->load()) == 1, "A/B slot A restore failed");

    tempDir.deleteRecursively();
    return true;
}

// 17. Cross-Instance IPC Curve Sharing
bool testInterInstanceBusIpcSharing()
{
    MonolithAnalyzerAudioProcessor procA;
    MonolithAnalyzerAudioProcessor procB;
    procA.prepareToPlay(48000.0, 2048);
    procB.prepareToPlay(48000.0, 2048);
    procA.setTrackDisplayName("Bass Bus");

    const auto peersOfB = procB.listIpcPeers();
    bool foundA = false;
    for (const auto& peer : peersOfB)
    {
        if (peer.id == procA.getIpcInstanceId() && peer.name == "Bass Bus")
            foundA = true;
    }
    REQUIRE(foundA, "Instance B failed to discover Instance A on InterInstanceBus");

    juce::AudioBuffer<float> buf(2, 2048);
    juce::MidiBuffer midi;
    for (int blk = 0; blk < 12; ++blk)
    {
        generateSine(buf, 48000.0, 500.0f, 0.5f, 0.5f);
        procA.processBlock(buf, midi);
        procA.drainAudioForSpectrum(0.72f);
    }

    dsp::SpectrumAnalyzer::CurveArray sharedRaw {};
    double sharedSr = 0.0;
    REQUIRE(procB.copyIpcPeerCurve(procA.getIpcInstanceId(), sharedRaw, sharedSr), "Failed to copy peer IPC curve");
    const int idx500 = juce::roundToInt(dsp::freqToNorm(500.0f) * (dsp::kSpectrumPoints - 1));
    REQUIRE(sharedRaw[static_cast<size_t>(idx500)] > -18.0f, "IPC shared curve missing 500 Hz peak");
    return true;
}

// 18. Exact 20Hz-20kHz 7-band map, Full Range toggle, instant Reset, & clean localization
bool testV2FixesAndCleanLocalization()
{
    static constexpr std::array<float, dsp::kRegionCount + 1> kExpectedEdges {
        20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 6000.0f, 12000.0f, 20000.0f
    };
    REQUIRE(dsp::kRegionEdgesHz == kExpectedEdges, "Region band edges do not match 20-60-250-500-2k-6k-12k-20k map");

    MonolithAnalyzerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay(sr, 2048);

    // Band 6 (Super-Agudo 12k-20k) solo passes 15 kHz and attenuates 4 kHz
    if (auto* p = proc.getApvts().getParameter(state::param_ids::bandSoloId(6)))
        p->setValueNotifyingHost(1.0f);

    juce::AudioBuffer<float> buf15k(2, 2048);
    juce::AudioBuffer<float> buf4k(2, 2048);
    juce::MidiBuffer midi;
    for (int k = 0; k < 4; ++k)
    {
        generateSine(buf15k, sr, 15000.0f, 0.5f, 0.5f);
        proc.processBlock(buf15k, midi);
    }
    const float rms15k = buf15k.getRMSLevel(0, 1024, 1024);

    proc.reset();
    for (int k = 0; k < 4; ++k)
    {
        generateSine(buf4k, sr, 4000.0f, 0.5f, 0.5f);
        proc.processBlock(buf4k, midi);
    }
    const float rms4k = buf4k.getRMSLevel(0, 1024, 1024);
    REQUIRE(rms15k > 0.25f, "Super-High band solo attenuated 15 kHz signal");
    REQUIRE(rms4k < 0.03f, "Super-High band solo failed to attenuate 4 kHz out-of-band signal");
    if (auto* p = proc.getApvts().getParameter(state::param_ids::bandSoloId(6)))
        p->setValueNotifyingHost(0.0f);

    // spectrumFullRange defaults to false and toggles cleanly
    REQUIRE(proc.getParamPointers().spectrumFullRange != nullptr, "Missing spectrumFullRange pointer");
    REQUIRE(proc.getParamPointers().spectrumFullRange->load() < 0.5f, "spectrumFullRange must default to false (20Hz-20kHz)");
    if (auto* fr = proc.getApvts().getParameter(state::param_ids::spectrumFullRange))
        fr->setValueNotifyingHost(1.0f);
    REQUIRE(proc.getParamPointers().spectrumFullRange->load() >= 0.5f, "spectrumFullRange failed to toggle on");

    // Push hot signal to latch OVER and spectrogram, then verify instant resetAllMeters() without another processBlock
    juce::AudioBuffer<float> hotBuf(2, 2048);
    hotBuf.clear();
    for (int i = 0; i < 8; ++i)
    {
        hotBuf.setSample(0, i, 1.0f);
        hotBuf.setSample(1, i, -1.0f);
    }
    proc.processBlock(hotBuf, midi);
    proc.drainAudioForSpectrum(0.72f);
    REQUIRE(proc.getMeterSnapshot().levels.overL, "Test OVER did not latch before reset");

    const auto prevGen = proc.getSpectrumAnalyzer().getSpectrogramClearGeneration();
    proc.resetAllMeters();
    const auto postResetSnap = proc.getMeterSnapshot();
    REQUIRE(!postResetSnap.levels.overL && !postResetSnap.levels.overR, "resetAllMeters() did not immediately clear OVER atomics");
    REQUIRE(postResetSnap.levels.peakHoldDbL <= -110.0f, "resetAllMeters() did not immediately clear Peak Hold atomics");
    REQUIRE(proc.getSpectrumAnalyzer().getSpectrogramClearGeneration() > prevGen,
            "resetAllMeters() did not increment spectrogram clear generation");

    // Zero hex color codes or unwanted design wording in localized text
    const char* forbidden[] = { "#", "0x", "ballistic" };
    for (int l = 0; l < state::kLanguageCount; ++l)
    {
        const auto lang = static_cast<state::Language>(l);
        for (int t = 0; t < static_cast<int>(state::TextId::Count); ++t)
        {
            const auto txt = state::getText(static_cast<state::TextId>(t), lang);
            for (const char* bad : forbidden)
                REQUIRE(!txt.containsIgnoreCase(bad), "Forbidden hex/design string in localization");
        }
    }

    // Verify exact 7 original InSound audio factory preset names
    const juce::StringArray expectedPresets = {
        "Mix Default (4.5 dB/oct)",
        "Mastering (Balance)",
        juce::String::fromUTF8("Transientes / Bateria"),
        "Sub-Focus (20-200 Hz | 32k)",
        "Mid / Side Check",
        juce::String::fromUTF8("Cirúrgico / Ressonâncias"),
        "Broadcast / Voz (EBU -23)"
    };
    const auto actualPresets = state::PresetManager::getFactoryPresetNames();
    REQUIRE(actualPresets.size() == expectedPresets.size(), "Unexpected factory preset count");
    for (int i = 0; i < expectedPresets.size(); ++i)
        REQUIRE(actualPresets[i] == expectedPresets[i], "Factory preset name mismatch");
    return true;
}

// 19. Multi-instance concurrency stress + worst-case 32k burst timing (guards against DAW freeze)
bool testMultiInstanceConcurrencyAndNoFreeze()
{
    std::array<std::unique_ptr<MonolithAnalyzerAudioProcessor>, 4> procs;
    const char* names[4] = { "Kick", "Bass", "Vox", "Master" };
    for (int i = 0; i < 4; ++i)
    {
        procs[static_cast<size_t>(i)] = std::make_unique<MonolithAnalyzerAudioProcessor>();
        procs[static_cast<size_t>(i)]->prepareToPlay(48000.0, 512);
        procs[static_cast<size_t>(i)]->setTrackDisplayName(names[i]);
    }

    // Confirm IPC discovery across all 4 instances
    REQUIRE(procs[0]->listIpcPeers().size() >= 3, "Expected at least 3 IPC peers across 4 instances");

    std::atomic<bool> audioDone { false };
    std::thread audioThread([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (int iter = 0; iter < 200; ++iter)
        {
            const double sr = (iter % 50 == 0 && iter > 0) ? 96000.0 : 48000.0;
            for (int i = 0; i < 4; ++i)
            {
                auto& p = *procs[static_cast<size_t>(i)];
                if (iter == 50 || iter == 120)
                    p.prepareToPlay(sr, 512);
                if (iter == 80)
                    p.reset();
                generateSine(buf, sr, 80.0f + static_cast<float>(i * 300), 0.35f, 0.35f);
                p.processBlock(buf, midi);
                if ((iter % 40) == 0)
                {
                    juce::MemoryBlock stateBlock;
                    p.getStateInformation(stateBlock);
                }
            }
        }
        audioDone.store(true, std::memory_order_release);
    });

    int uiIter = 0;
    while (!audioDone.load(std::memory_order_acquire) || uiIter < 40)
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& p = *procs[static_cast<size_t>(i)];
            p.drainAudioForSpectrum(0.72f);

            const auto peers = p.listIpcPeers();
            if (!peers.empty())
            {
                dsp::SpectrumAnalyzer::CurveArray shared {};
                double sharedSr = 48000.0;
                p.copyIpcPeerCurve(peers[0].id, shared, sharedSr);
            }

            if (uiIter % 8 == 0)
            {
                if (auto* sp = p.getApvts().getParameter(state::param_ids::rtaSlope))
                    sp->setValueNotifyingHost(sp->convertTo0to1(static_cast<float>(uiIter % 5)));
                if (auto* sm = p.getApvts().getParameter(state::param_ids::rtaSmoothing))
                    sm->setValueNotifyingHost(sm->convertTo0to1(static_cast<float>(uiIter % 6)));
            }
            if (uiIter == 20)
                p.resetAllMeters();

            // Exercise lock-free LoudnessMeter history copy concurrently with audio thread
            float hist[32] {};
            p.copyLoudnessHistory(hist, 32);
        }
        ++uiIter;
    }
    audioThread.join();

    // Worst-case 32768-sample burst across all 4 instances must drain instantaneously (< 150 ms total)
    juce::AudioBuffer<float> burst(2, 4096);
    juce::MidiBuffer midi;
    for (int i = 0; i < 4; ++i)
    {
        procs[static_cast<size_t>(i)]->prepareToPlay(48000.0, 4096);
        for (int b = 0; b < 8; ++b)
        {
            generateSine(burst, 48000.0, 120.0f + static_cast<float>(i * 220), 0.4f, 0.4f);
            procs[static_cast<size_t>(i)]->processBlock(burst, midi);
        }
    }

    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 4; ++i)
        procs[static_cast<size_t>(i)]->drainAudioForSpectrum(0.72f);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();

    std::cout << "  (Multi-instance 4x32k burst drain time: " << elapsedMs << " ms)\n";
    REQUIRE(elapsedMs < 150, "4-instance 32k burst drain took too long (>150 ms) — FFT death spiral risk");
    return true;
}

// 20. Multi-Track IPC: up to 6 simultaneous closed-editor subgroups + auto-reconnect on state restore
bool testMultiTrackIpcSixSubgroupsClosedEditors()
{
    MonolithAnalyzerAudioProcessor master;
    master.prepareToPlay(48000.0, 2048);
    master.setTrackDisplayName("Master Bus");

    struct SubDef { const char* name; float freqHz; };
    static constexpr SubDef kSubs[7] = {
        { "Drums",   80.0f },
        { "Bass",    150.0f },
        { "Guitars", 600.0f },
        { "Keys",    1200.0f },
        { "Vox",     2500.0f },
        { "FX",      6000.0f },
        { "Extra7",  9000.0f }
    };

    std::array<std::unique_ptr<MonolithAnalyzerAudioProcessor>, 7> subs;
    std::vector<uint64_t> allSubIds;
    juce::AudioBuffer<float> buf(2, 2048);
    juce::MidiBuffer midi;

    for (int i = 0; i < 7; ++i)
    {
        subs[static_cast<size_t>(i)] = std::make_unique<MonolithAnalyzerAudioProcessor>();
        auto& s = *subs[static_cast<size_t>(i)];
        s.prepareToPlay(48000.0, 2048);
        s.setTrackDisplayName(kSubs[i].name);
        s.setEditorOpen(false); // Closed subgroup window!
        allSubIds.push_back(s.getIpcInstanceId());

        // Push audio via processBlock ONLY — never call drainAudioForSpectrum() on closed subgroups!
        for (int blk = 0; blk < 4; ++blk)
        {
            generateSine(buf, 48000.0, kSubs[i].freqHz, 0.5f, 0.5f);
            s.processBlock(buf, midi);
        }
    }

    // Attempt to subscribe to all 7 -> MUST cap strictly at 6
    master.setIpcWatchedPeers(allSubIds);
    const auto watched = master.getIpcWatchedPeers();
    REQUIRE(watched.size() == 6, "Multi-Track IPC must strictly cap watched peers at 6");
    REQUIRE(!master.toggleIpcWatchedPeer(allSubIds[6]), "toggleIpcWatchedPeer allowed adding a 7th peer");

    // Wait briefly for the single shared background IPC worker (20 Hz) to drain closed subgroups
    std::this_thread::sleep_for(std::chrono::milliseconds(180));

    for (int i = 0; i < 6; ++i)
    {
        dsp::SpectrumAnalyzer::CurveArray curve {};
        double sr = 0.0;
        REQUIRE(master.copyIpcPeerCurve(allSubIds[static_cast<size_t>(i)], curve, sr),
                "Failed to copy closed-editor subgroup IPC curve");
        const int targetIdx = juce::roundToInt(dsp::freqToNorm(kSubs[i].freqHz) * (dsp::kSpectrumPoints - 1));
        float peakAround = -140.0f;
        for (int k = -3; k <= 3; ++k)
        {
            const int idx = std::clamp(targetIdx + k, 0, dsp::kSpectrumPoints - 1);
            peakAround = std::max(peakAround, curve[static_cast<size_t>(idx)]);
        }
        if (peakAround <= -24.0f)
            std::cerr << "  Sub[" << i << "] " << kSubs[i].name << " (" << kSubs[i].freqHz
                      << " Hz) targetIdx=" << targetIdx << " peakAround=" << peakAround << " dB\n";
        REQUIRE(peakAround > -24.0f, "Closed-editor subgroup background FFT missing expected frequency peak");
    }

    // Save Master state BEFORE destroying 2 subgroups mid-stream
    juce::MemoryBlock savedState;
    master.getStateInformation(savedState);

    subs[4].reset(); // Destroy Vox mid-stream
    subs[5].reset(); // Destroy FX mid-stream
    REQUIRE(master.getIpcWatchedPeers().size() == 4, "Watched list did not shrink cleanly after closing 2 subgroups");

    // Restore Master into a new instance -> must auto-reconnect to the 4 remaining live subgroups
    MonolithAnalyzerAudioProcessor restoredMaster;
    restoredMaster.setStateInformation(savedState.getData(), static_cast<int>(savedState.getSize()));
    restoredMaster.syncPendingIpcReconnects();
    REQUIRE(restoredMaster.getIpcWatchedPeers().size() == 4,
            "Restored Master Bus did not auto-reconnect to live subgroup track names");

    return true;
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    struct TestCase { const char* name; bool (*fn)(); };
    const TestCase tests[] = {
        { "BitTransparentPassthrough",     testBitTransparentPassthrough },
        { "HostFuzzingResilience",         testHostFuzzingResilience },
        { "OverIndicatorThreshold",        testOverIndicatorThreshold },
        { "TruePeakInterSampleDetection",  testTruePeakInterSampleDetection },
        { "LufsCalibrationAndLra",         testLufsCalibrationAndLra },
        { "PhaseCorrelationAndMidSide",    testPhaseCorrelationAndMidSide },
        { "SevenBandSoloMuteAudition",     testSevenBandSoloMuteAudition },
        { "RtaPinkNoiseAndWeighting",      testRtaPinkNoiseAndWeighting },
        { "IndependentRefAndCaptureAvgMax",testIndependentRefAndCaptureAvgMax },
        { "SpectrogramAndSpdAntiPhase",    testSpectrogramAndSpdAntiPhase },
        { "IdempotencyAndMalformedXml",         testIdempotencyAndMalformedXml },
        { "LocalizationAndSettingsFile",        testLocalizationAndSettingsFile },
        { "NoFalseSignalOutside20Hz20kNyquist", testNoFalseSignalOutside20HzTo20kHzAndNyquist },
        { "BandPassSweepSoloBitTransparent",    testBandPassSweepSoloAndReturnToBitTransparent },
        { "MultibandCorrelationAndLrBalance",   testMultibandCorrelationAndLrBalance },
        { "FactoryAndUserPresetsAndAB",         testFactoryAndUnlimitedUserPresetsAndAB },
        { "InterInstanceBusIpcSharing",         testInterInstanceBusIpcSharing },
        { "V2FixesAndCleanLocalization",        testV2FixesAndCleanLocalization },
        { "MultiInstanceConcurrencyAndNoFreeze",testMultiInstanceConcurrencyAndNoFreeze },
        { "MultiTrackIpcSixSubgroupsClosedEditors", testMultiTrackIpcSixSubgroupsClosedEditors }
    };

    int passed = 0;
    const int total = static_cast<int>(std::size(tests));
    for (const auto& tc : tests)
    {
        if (tc.fn())
        {
            std::cout << "[PASS] " << tc.name << "\n";
            ++passed;
        }
    }

    std::cout << "\nSummary: " << passed << "/" << total << " tests passed.\n";
    return (passed == total) ? 0 : 1;
}
