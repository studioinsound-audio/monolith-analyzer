#include "PluginState.h"
#include "ParameterIds.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::state
{
namespace
{
juce::String encodeCurveCsv(const dsp::SpectrumAnalyzer::CurveArray& curve)
{
    juce::StringArray tokens;
    tokens.ensureStorageAllocated(static_cast<int>(curve.size()));
    for (float v : curve)
        tokens.add(juce::String(v, 2));
    return tokens.joinIntoString(",");
}

bool decodeCurveCsv(const juce::String& csv, dsp::SpectrumAnalyzer::CurveArray& out)
{
    if (csv.isEmpty())
        return false;

    juce::StringArray tokens;
    tokens.addTokens(csv, ",", "");
    const int nTok = tokens.size();
    if (nTok < 32)
        return false;

    if (nTok == static_cast<int>(out.size()))
    {
        for (int i = 0; i < nTok; ++i)
        {
            const float val = tokens[i].getFloatValue();
            if (!std::isfinite(val))
                return false;
            out[static_cast<size_t>(i)] = std::clamp(val, -140.0f, 24.0f);
        }
        return true;
    }

    // Resample legacy 128-point CSV smoothly to 384-point CurveArray
    std::vector<float> src(static_cast<size_t>(nTok));
    for (int i = 0; i < nTok; ++i)
    {
        const float val = tokens[i].getFloatValue();
        if (!std::isfinite(val))
            return false;
        src[static_cast<size_t>(i)] = std::clamp(val, -140.0f, 24.0f);
    }

    const int dstCount = static_cast<int>(out.size());
    for (int i = 0; i < dstCount; ++i)
    {
        const float fIdx = static_cast<float>(i) * static_cast<float>(nTok - 1) / static_cast<float>(dstCount - 1);
        const int i0 = std::clamp(static_cast<int>(std::floor(fIdx)), 0, nTok - 1);
        const int i1 = std::min(nTok - 1, i0 + 1);
        const float frac = fIdx - static_cast<float>(i0);
        out[static_cast<size_t>(i)] = src[static_cast<size_t>(i0)] * (1.0f - frac)
                                     + src[static_cast<size_t>(i1)] * frac;
    }
    return true;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout PluginState::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto addChoice = [&](const char* id, const char* name, juce::StringArray choices, int defIdx, bool automatable = true)
    {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID(id, 1), name, std::move(choices), defIdx,
            juce::AudioParameterChoiceAttributes().withAutomatable(automatable)));
    };

    auto addBool = [&](const char* id, const char* name, bool defVal, bool automatable = true)
    {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID(id, 1), name, defVal,
            juce::AudioParameterBoolAttributes().withAutomatable(automatable)));
    };

    addChoice(param_ids::peakScale, "Peak Scale",
              { "-90..0 dB", "-50..+5 dB", "-60..0Z dB", "-50..0 dB", "K-20", "K-14", "K-12", "dBFS+3" }, 2);
    addBool(param_ids::truePeakOn, "True Peak 4x", true);
    addChoice(param_ids::sumMode, "Sum Mode", { "RMS", "Peak" }, 0);
    addChoice(param_ids::lufsStandard, "LUFS Standard",
              { "EBU R128 (-23)", "ATSC A/85 (-24)", "OP-59 (-24)", "TR-B32 (-24)",
                "Apple (-16)", "Streaming (-14)", "Custom" }, 5);

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(param_ids::lufsCustomTarget, 1),
        "LUFS Custom Target",
        juce::NormalisableRange<float>(-36.0f, -6.0f, 0.5f),
        -14.0f));

    addChoice(param_ids::lufsBarMode, "LUFS Bar Mode",
              { "Momentary", "Short-Term", "Integrated", "Max Momentary", "Max Short-Term" }, 1);
    addChoice(param_ids::lufsNumMode, "LUFS Numeric Mode",
              { "Momentary", "Short-Term", "Integrated", "Max Momentary", "Max Short-Term" }, 1);
    addChoice(param_ids::vuRef, "VU/PPM Reference", { "-20 dBFS", "-18 dBFS", "-14 dBFS", "-12 dBFS" }, 1);
    addChoice(param_ids::meterIntegration, "Meter Integration Time", { "IEC (300 ms)", "K-System (600 ms)", "Fast (150 ms)" }, 0);

    addChoice(param_ids::spectrumMode, "Spectrum View", { "RTA", "Spectrogram" }, 0);
    addChoice(param_ids::rtaResolution, "RTA Resolution",
              { "FFT 1 Oct", "FFT 1/3 Oct", "FFT 1/6 Oct", "FFT 1/9 Oct", "Ear 40Hz", "Ear 20Hz", "Ear 10Hz" }, 1);
    addChoice(param_ids::rtaDetector, "RTA Detector", { "RMS", "Peak" }, 0);
    addChoice(param_ids::rtaWeighting, "RTA Weighting", { "Flat", "dBA", "dBB", "dBC" }, 0);
    addChoice(param_ids::rtaChannel, "RTA Channel", { "L+R Energy", "L/R Dual", "L Only", "R Only", "Mid/Side" }, 0);
    addChoice(param_ids::rtaRange, "RTA Range", { "-90..0 dB", "-60..0 dB", "-120..+6 dB" }, 0);
    addChoice(param_ids::rtaRelease, "RTA Release", { "250 ms", "500 ms", "1 s" }, 1);

    // Spectrum Mode Editor parameters
    addChoice(param_ids::rtaSlope, "RTA Slope", { "0.0 dB/oct", "1.5 dB/oct", "3.0 dB/oct (Pink)", "4.5 dB/oct (Mix)", "6.0 dB/oct" }, 3);
    addChoice(param_ids::rtaFftMode, "RTA FFT Engine", { "Multi-Rate", "2048", "4096", "8192", "16384", "32768" }, 0);
    addChoice(param_ids::rtaSmoothing, "RTA Smoothing", { "Off", "1/24 Oct", "1/12 Oct", "1/6 Oct", "1/3 Oct", "1/2 Oct" }, 2);
    addChoice(param_ids::rtaWindow, "RTA Window", { "Blackman-Harris", "Nuttall (Hi-Res)", "Hann", "Flat Top" }, 0);
    addChoice(param_ids::rtaOverlap, "RTA Overlap", { "50%", "75%", "87.5%", "93.75%" }, 1);
    addChoice(param_ids::rtaReadType, "RTA Read Type", { "RT Avg", "RT Max", "Avg Cumul", "Max Inf", "RT Sigma" }, 0);
    addBool(param_ids::rtaFilled, "Spectrum Filled", true);
    addBool(param_ids::rtaAlign0, "Align 0 dB", false);
    addBool(param_ids::showBandCrest, "Show Band Crest", true);
    addBool(param_ids::spectrumFullRange, "Spectrum Full Range 10Hz-40kHz", false);

    addChoice(param_ids::sgSize, "Spectrogram FFT Size", { "2048", "4096", "8192", "16384", "32768" }, 1);
    addChoice(param_ids::sgOverlap, "Spectrogram Overlap", { "2x", "4x", "8x", "16x" }, 1);
    addChoice(param_ids::sgWindow, "Spectrogram Window",
              { "Hann", "Hamming", "Blackman-Harris", "Flat Top", "Rectangular (None)" }, 2);
    addChoice(param_ids::sgChannel, "Spectrogram Channel", { "L+R", "L", "R" }, 0);
    addBool(param_ids::sgHold, "Spectrogram Hold", false);
    addChoice(param_ids::sgPalette, "Spectrogram Palette", { "Monolith Amber", "Thermal", "Mono Studio" }, 0);

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(param_ids::sgFloorDb, 1), "Spectrogram Floor dB",
        juce::NormalisableRange<float>(-110.0f, -50.0f, 1.0f), -86.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(param_ids::sgCeilDb, 1), "Spectrogram Ceil dB",
        juce::NormalisableRange<float>(-24.0f, 0.0f, 1.0f), -6.0f));

    addChoice(param_ids::stereoOverviewMode, "Stereo View Mode", { "SPD", "Phase Scope" }, 0);
    addChoice(param_ids::vuOverviewMode, "VU/PPM View Mode", { "VU", "PPM" }, 0);
    addBool(param_ids::scopeLines, "Scope Lines", true);
    addBool(param_ids::scopeNormalize, "Scope Normalize", true);
    addChoice(param_ids::scopePersistence, "Scope Persistence", { "Low", "Medium", "High" }, 1);
    addChoice(param_ids::scopeResolution, "Scope Resolution", { "Low", "Medium", "High" }, 1);

    addBool(param_ids::liveCurveOn, "Show Live Curve", true);
    addBool(param_ids::refCurveOn, "Show Reference Curve", true);
    addBool(param_ids::avgMaxCurveOn, "Show Avg Max Curve", true);
    addBool(param_ids::refAutoMatch, "Auto Match Reference", true);
    addBool(param_ids::freezeDisplay, "Freeze Display", false, false);
    addBool(param_ids::dockVisible, "Right Dock Visible", true, false);

    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID(param_ids::bandSoloId(i), 1),
            "Band Solo " + juce::String(i + 1), false));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID(param_ids::bandMuteId(i), 1),
            "Band Mute " + juce::String(i + 1), false));
    }

    return { params.begin(), params.end() };
}

AnalyzerParamPointers PluginState::bindPointers(juce::AudioProcessorValueTreeState& apvts) noexcept
{
    AnalyzerParamPointers p;
    p.peakScale          = apvts.getRawParameterValue(param_ids::peakScale);
    p.truePeakOn         = apvts.getRawParameterValue(param_ids::truePeakOn);
    p.sumMode            = apvts.getRawParameterValue(param_ids::sumMode);
    p.lufsStandard       = apvts.getRawParameterValue(param_ids::lufsStandard);
    p.lufsCustomTarget   = apvts.getRawParameterValue(param_ids::lufsCustomTarget);
    p.lufsBarMode        = apvts.getRawParameterValue(param_ids::lufsBarMode);
    p.lufsNumMode        = apvts.getRawParameterValue(param_ids::lufsNumMode);
    p.vuRef              = apvts.getRawParameterValue(param_ids::vuRef);
    p.meterIntegration   = apvts.getRawParameterValue(param_ids::meterIntegration);

    p.spectrumMode       = apvts.getRawParameterValue(param_ids::spectrumMode);
    p.rtaResolution      = apvts.getRawParameterValue(param_ids::rtaResolution);
    p.rtaDetector        = apvts.getRawParameterValue(param_ids::rtaDetector);
    p.rtaWeighting       = apvts.getRawParameterValue(param_ids::rtaWeighting);
    p.rtaChannel         = apvts.getRawParameterValue(param_ids::rtaChannel);
    p.rtaRange           = apvts.getRawParameterValue(param_ids::rtaRange);
    p.rtaRelease         = apvts.getRawParameterValue(param_ids::rtaRelease);

    p.rtaSlope           = apvts.getRawParameterValue(param_ids::rtaSlope);
    p.rtaFftMode         = apvts.getRawParameterValue(param_ids::rtaFftMode);
    p.rtaSmoothing       = apvts.getRawParameterValue(param_ids::rtaSmoothing);
    p.rtaWindow          = apvts.getRawParameterValue(param_ids::rtaWindow);
    p.rtaOverlap         = apvts.getRawParameterValue(param_ids::rtaOverlap);
    p.rtaReadType        = apvts.getRawParameterValue(param_ids::rtaReadType);
    p.rtaFilled          = apvts.getRawParameterValue(param_ids::rtaFilled);
    p.rtaAlign0          = apvts.getRawParameterValue(param_ids::rtaAlign0);
    p.showBandCrest      = apvts.getRawParameterValue(param_ids::showBandCrest);
    p.spectrumFullRange  = apvts.getRawParameterValue(param_ids::spectrumFullRange);

    p.sgSize             = apvts.getRawParameterValue(param_ids::sgSize);
    p.sgOverlap          = apvts.getRawParameterValue(param_ids::sgOverlap);
    p.sgWindow           = apvts.getRawParameterValue(param_ids::sgWindow);
    p.sgChannel          = apvts.getRawParameterValue(param_ids::sgChannel);
    p.sgHold             = apvts.getRawParameterValue(param_ids::sgHold);
    p.sgPalette          = apvts.getRawParameterValue(param_ids::sgPalette);
    p.sgFloorDb          = apvts.getRawParameterValue(param_ids::sgFloorDb);
    p.sgCeilDb           = apvts.getRawParameterValue(param_ids::sgCeilDb);

    p.stereoOverviewMode = apvts.getRawParameterValue(param_ids::stereoOverviewMode);
    p.vuOverviewMode     = apvts.getRawParameterValue(param_ids::vuOverviewMode);
    p.scopeLines         = apvts.getRawParameterValue(param_ids::scopeLines);
    p.scopeNormalize     = apvts.getRawParameterValue(param_ids::scopeNormalize);
    p.scopePersistence   = apvts.getRawParameterValue(param_ids::scopePersistence);
    p.scopeResolution    = apvts.getRawParameterValue(param_ids::scopeResolution);

    p.liveCurveOn        = apvts.getRawParameterValue(param_ids::liveCurveOn);
    p.refCurveOn         = apvts.getRawParameterValue(param_ids::refCurveOn);
    p.avgMaxCurveOn      = apvts.getRawParameterValue(param_ids::avgMaxCurveOn);
    p.refAutoMatch       = apvts.getRawParameterValue(param_ids::refAutoMatch);
    p.freezeDisplay      = apvts.getRawParameterValue(param_ids::freezeDisplay);
    p.dockVisible        = apvts.getRawParameterValue(param_ids::dockVisible);

    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        p.bandSolo[static_cast<size_t>(i)] = apvts.getRawParameterValue(param_ids::bandSoloId(i));
        p.bandMute[static_cast<size_t>(i)] = apvts.getRawParameterValue(param_ids::bandMuteId(i));
    }
    return p;
}

dsp::AuditionState PluginState::readAuditionState(const AnalyzerParamPointers& ptrs) noexcept
{
    dsp::AuditionState s;
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        s.solo[idx] = (ptrs.bandSolo[idx] != nullptr) && (ptrs.bandSolo[idx]->load(std::memory_order_relaxed) >= 0.5f);
        s.mute[idx] = (ptrs.bandMute[idx] != nullptr) && (ptrs.bandMute[idx]->load(std::memory_order_relaxed) >= 0.5f);
    }
    return s;
}

dsp::RtaConfig PluginState::readRtaConfig(const AnalyzerParamPointers& ptrs) noexcept
{
    dsp::RtaConfig c;
    if (ptrs.rtaResolution != nullptr)
        c.resolution = static_cast<dsp::RtaResolution>(std::clamp(static_cast<int>(ptrs.rtaResolution->load()), 0, 6));
    if (ptrs.rtaDetector != nullptr)
        c.detector = static_cast<dsp::RtaDetector>(std::clamp(static_cast<int>(ptrs.rtaDetector->load()), 0, 1));
    if (ptrs.rtaWeighting != nullptr)
        c.weighting = static_cast<dsp::WeightingCurve>(std::clamp(static_cast<int>(ptrs.rtaWeighting->load()), 0, 3));
    if (ptrs.rtaChannel != nullptr)
        c.channelMode = static_cast<dsp::RtaChannelMode>(std::clamp(static_cast<int>(ptrs.rtaChannel->load()), 0, 4));
    if (ptrs.rtaRelease != nullptr)
        c.release = static_cast<dsp::RtaRelease>(std::clamp(static_cast<int>(ptrs.rtaRelease->load()), 0, 2));

    if (ptrs.rtaSlope != nullptr)
        c.slopeDbPerOct = getSlopeDbFromChoice(static_cast<int>(ptrs.rtaSlope->load()));
    if (ptrs.rtaFftMode != nullptr)
        c.fftMode = static_cast<dsp::RtaFftMode>(std::clamp(static_cast<int>(ptrs.rtaFftMode->load()), 0, 5));
    if (ptrs.rtaSmoothing != nullptr)
        c.smoothing = static_cast<dsp::RtaSmoothing>(std::clamp(static_cast<int>(ptrs.rtaSmoothing->load()), 0, 5));
    if (ptrs.rtaWindow != nullptr)
        c.window = static_cast<dsp::RtaWindow>(std::clamp(static_cast<int>(ptrs.rtaWindow->load()), 0, 3));
    if (ptrs.rtaOverlap != nullptr)
    {
        static constexpr float kOv[] = { 50.0f, 75.0f, 87.5f, 93.75f };
        c.overlapPct = kOv[std::clamp(static_cast<int>(ptrs.rtaOverlap->load()), 0, 3)];
    }
    if (ptrs.rtaReadType != nullptr)
        c.readType = static_cast<dsp::RtaReadType>(std::clamp(static_cast<int>(ptrs.rtaReadType->load()), 0, 4));
    if (ptrs.rtaAlign0 != nullptr)
        c.align0Db = (ptrs.rtaAlign0->load() >= 0.5f);
    return c;
}

dsp::SpectrogramConfig PluginState::readSpectrogramConfig(const AnalyzerParamPointers& ptrs) noexcept
{
    dsp::SpectrogramConfig c;
    if (ptrs.sgSize != nullptr)
        c.size = static_cast<dsp::SpectrogramSize>(std::clamp(static_cast<int>(ptrs.sgSize->load()), 0, 4));
    if (ptrs.sgOverlap != nullptr)
        c.overlap = static_cast<dsp::SpectrogramOverlap>(std::clamp(static_cast<int>(ptrs.sgOverlap->load()), 0, 3));
    if (ptrs.sgWindow != nullptr)
        c.window = static_cast<dsp::SpectrogramWindow>(std::clamp(static_cast<int>(ptrs.sgWindow->load()), 0, 4));
    if (ptrs.sgChannel != nullptr)
        c.channel = static_cast<dsp::SpectrogramChannel>(std::clamp(static_cast<int>(ptrs.sgChannel->load()), 0, 2));
    if (ptrs.sgHold != nullptr)
        c.hold = ptrs.sgHold->load() >= 0.5f;
    return c;
}

void PluginState::saveToBinary(juce::AudioProcessorValueTreeState& apvts,
                               const StateSnapshot& extra,
                               juce::MemoryBlock& destData)
{
    auto stateTree = apvts.copyState();
    auto xml = stateTree.createXml();
    if (xml == nullptr)
        return;

    xml->setAttribute("schemaVersion", StateSnapshot::kSchemaVersion);
    xml->setAttribute("activeTab", std::clamp(extra.activeTab, 0, 2));
    xml->setAttribute("showTooltips", extra.showTooltips);
    xml->setAttribute("trackDisplayName", extra.trackDisplayName);
    if (extra.ipcColorIndex >= 0)
        xml->setAttribute("ipcColorIndex", extra.ipcColorIndex);
    if (!extra.ipcWatchedNames.isEmpty())
        xml->setAttribute("ipcWatchedNames", extra.ipcWatchedNames.joinIntoString("|"));

    if (extra.hasReference)
    {
        xml->setAttribute("refName", extra.refName);
        xml->setAttribute("refCurveCsv", encodeCurveCsv(extra.refCurve));
        xml->setAttribute("refP15Csv", encodeCurveCsv(extra.refP15Curve));
        xml->setAttribute("refP85Csv", encodeCurveCsv(extra.refP85Curve));
    }
    if (extra.hasCapturedAvg)
    {
        xml->setAttribute("capturedAvgCsv", encodeCurveCsv(extra.capturedAvgCurve));
    }

    juce::AudioProcessor::copyXmlToBinary(*xml, destData);
}

bool PluginState::loadFromBinary(juce::AudioProcessorValueTreeState& apvts,
                                 const void* data, int sizeInBytes,
                                 StateSnapshot& outExtra)
{
    outExtra = StateSnapshot{};
    if (data == nullptr || sizeInBytes <= 0)
        return false;

    std::unique_ptr<juce::XmlElement> xml(juce::AudioProcessor::getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType()))
        return false;

    outExtra.activeTab = std::clamp(xml->getIntAttribute("activeTab", 0), 0, 2);
    outExtra.showTooltips = xml->getBoolAttribute("showTooltips", true);
    outExtra.trackDisplayName = xml->getStringAttribute("trackDisplayName", "Track");
    outExtra.ipcColorIndex = xml->getIntAttribute("ipcColorIndex", -1);

    const auto watchedCsv = xml->getStringAttribute("ipcWatchedNames");
    if (watchedCsv.isNotEmpty())
    {
        juce::StringArray tokens;
        tokens.addTokens(watchedCsv, "|", "");
        for (const auto& t : tokens)
        {
            const auto trimmed = t.trim();
            if (trimmed.isNotEmpty() && !outExtra.ipcWatchedNames.contains(trimmed))
                outExtra.ipcWatchedNames.add(trimmed);
            if (outExtra.ipcWatchedNames.size() >= 6)
                break;
        }
    }

    if (xml->hasAttribute("refCurveCsv"))
    {
        dsp::SpectrumAnalyzer::CurveArray decoded {};
        if (decodeCurveCsv(xml->getStringAttribute("refCurveCsv"), decoded))
        {
            outExtra.hasReference = true;
            outExtra.refName = xml->getStringAttribute("refName", "Reference");
            outExtra.refCurve = decoded;

            if (!decodeCurveCsv(xml->getStringAttribute("refP15Csv"), outExtra.refP15Curve)
                || !decodeCurveCsv(xml->getStringAttribute("refP85Csv"), outExtra.refP85Curve))
            {
                for (size_t i = 0; i < dsp::kSpectrumPoints; ++i)
                {
                    outExtra.refP15Curve[i] = decoded[i] - 2.2f;
                    outExtra.refP85Curve[i] = decoded[i] + 2.2f;
                }
            }
        }
    }

    if (xml->hasAttribute("capturedAvgCsv"))
    {
        dsp::SpectrumAnalyzer::CurveArray decoded {};
        if (decodeCurveCsv(xml->getStringAttribute("capturedAvgCsv"), decoded))
        {
            outExtra.hasCapturedAvg = true;
            outExtra.capturedAvgCurve = decoded;
        }
    }

    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    return true;
}
} // namespace obelisk::analyzer::state
