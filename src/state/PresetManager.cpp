#include "PresetManager.h"
#include "ParameterIds.h"
#include "PluginState.h"

namespace obelisk::analyzer::state
{
namespace
{
void setChoice(juce::AudioProcessorValueTreeState& apvts, const char* id, int choiceIdx)
{
    if (auto* p = apvts.getParameter(id))
        setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(choiceIdx)));
}

void setBool(juce::AudioProcessorValueTreeState& apvts, const char* id, bool val)
{
    setParamNormalizedWithGesture(apvts.getParameter(id), val ? 1.0f : 0.0f);
}
} // namespace

juce::StringArray PresetManager::getFactoryPresetNames()
{
    return {
        "Mix Default (4.5 dB/oct)",
        "Mastering (Balance)",
        juce::String::fromUTF8("Transientes / Bateria"),
        "Sub-Focus (20-200 Hz | 32k)",
        "Mid / Side Check",
        juce::String::fromUTF8("Cirúrgico / Ressonâncias"),
        "Broadcast / Voz (EBU -23)"
    };
}

void PresetManager::applyFactoryPreset(int index, juce::AudioProcessorValueTreeState& apvts)
{
    const int idx = std::clamp(index, 0, kFactoryCount - 1);

    // Baseline clean reset
    setChoice(apvts, param_ids::spectrumMode, 0); // RTA
    setChoice(apvts, param_ids::rtaResolution, 1);
    setChoice(apvts, param_ids::rtaDetector, 0); // RMS
    setChoice(apvts, param_ids::rtaWeighting, 0); // Flat
    setChoice(apvts, param_ids::rtaChannel, 0); // L+R Energy
    setChoice(apvts, param_ids::rtaRange, 0); // -90..0
    setChoice(apvts, param_ids::rtaRelease, 1); // 500 ms
    setChoice(apvts, param_ids::rtaSlope, 3); // 4.5 dB/oct
    setChoice(apvts, param_ids::rtaFftMode, 0); // Multi-Rate
    setChoice(apvts, param_ids::rtaSmoothing, 2); // 1/12 Oct
    setChoice(apvts, param_ids::rtaWindow, 0); // Blackman-Harris
    setChoice(apvts, param_ids::rtaOverlap, 1); // 75%
    setChoice(apvts, param_ids::rtaReadType, 0); // RT Avg
    setBool(apvts, param_ids::rtaFilled, true);
    setBool(apvts, param_ids::rtaAlign0, false);

    switch (idx)
    {
        case 0: // Mix Default (4.5 dB/oct)
            break;

        case 1: // Mastering (Balance)
            setChoice(apvts, param_ids::rtaSlope, 3);      // 4.5 dB/oct
            setChoice(apvts, param_ids::rtaFftMode, 4);    // 16384
            setChoice(apvts, param_ids::rtaSmoothing, 3);  // 1/6 Oct
            setChoice(apvts, param_ids::rtaRelease, 2);    // 1 s
            setChoice(apvts, param_ids::rtaRange, 1);      // -60..0 dB
            setChoice(apvts, param_ids::lufsStandard, 5);  // Streaming -14
            break;

        case 2: // Transientes / Bateria
            setChoice(apvts, param_ids::rtaSlope, 2);      // 3.0 dB/oct Pink
            setChoice(apvts, param_ids::rtaFftMode, 1);    // 2048 fast
            setChoice(apvts, param_ids::rtaOverlap, 2);    // 87.5%
            setChoice(apvts, param_ids::rtaRelease, 0);    // 250 ms
            setChoice(apvts, param_ids::rtaReadType, 1);   // RT Max
            setChoice(apvts, param_ids::rtaDetector, 1);   // Peak
            break;

        case 3: // Sub-Focus (20-200 Hz · 32k)
            setChoice(apvts, param_ids::rtaSlope, 2);      // 3.0 dB/oct
            setChoice(apvts, param_ids::rtaFftMode, 5);    // 32768
            setChoice(apvts, param_ids::rtaSmoothing, 0);  // Off
            setChoice(apvts, param_ids::rtaWindow, 0);     // Blackman-Harris
            setChoice(apvts, param_ids::rtaOverlap, 2);    // 87.5%
            break;

        case 4: // Mid / Side Check
            setChoice(apvts, param_ids::rtaChannel, 4);    // Mid/Side
            setChoice(apvts, param_ids::rtaSlope, 3);      // 4.5 dB/oct
            setChoice(apvts, param_ids::rtaFftMode, 0);    // Multi-Rate
            break;

        case 5: // Cirúrgico / Ressonâncias
            setChoice(apvts, param_ids::rtaSlope, 0);      // 0.0 dB/oct Flat
            setChoice(apvts, param_ids::rtaFftMode, 5);    // 32768
            setChoice(apvts, param_ids::rtaSmoothing, 0);  // Off
            setChoice(apvts, param_ids::rtaWindow, 1);     // Nuttall Hi-Res
            setChoice(apvts, param_ids::rtaOverlap, 2);    // 87.5%
            setBool(apvts, param_ids::rtaAlign0, true);
            break;

        case 6: // Broadcast / Voz (EBU -23)
            setChoice(apvts, param_ids::rtaSlope, 2);      // 3.0 dB/oct
            setChoice(apvts, param_ids::lufsStandard, 0);  // EBU R128 (-23)
            setChoice(apvts, param_ids::vuRef, 0);         // -20 dBFS
            setChoice(apvts, param_ids::meterIntegration, 0); // 300 ms
            break;
    }
}

juce::File PresetManager::getDefaultUserPresetDir()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("InSoundAudio")
        .getChildFile("MonolithAnalyzer")
        .getChildFile("Presets");
}

juce::String PresetManager::sanitizePresetName(const juce::String& rawName)
{
    juce::String clean = rawName.trim();
    clean = clean.replaceCharacters("\\/:*?\"<>|", "_________");
    if (clean.length() > 64)
        clean = clean.substring(0, 64).trim();
    return clean;
}

juce::StringArray PresetManager::listUserPresets(const juce::File& dir)
{
    juce::StringArray names;
    if (!dir.exists() || !dir.isDirectory())
        return names;

    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.xml");
    files.sort();
    for (const auto& f : files)
        names.add(f.getFileNameWithoutExtension());
    return names;
}

bool PresetManager::saveUserPreset(const juce::String& name,
                                   juce::AudioProcessorValueTreeState& apvts,
                                   const juce::File& dir)
{
    const auto clean = sanitizePresetName(name);
    if (clean.isEmpty())
        return false;

    if (!dir.exists())
        dir.createDirectory();
    if (!dir.isDirectory())
        return false;

    auto stateTree = apvts.copyState();
    auto xml = stateTree.createXml();
    if (xml == nullptr)
        return false;

    xml->setAttribute("presetName", clean);
    const auto target = dir.getChildFile(clean + ".xml");
    return xml->writeTo(target);
}

bool PresetManager::loadUserPreset(const juce::String& name,
                                   juce::AudioProcessorValueTreeState& apvts,
                                   const juce::File& dir)
{
    const auto clean = sanitizePresetName(name);
    if (clean.isEmpty())
        return false;

    const auto file = dir.getChildFile(clean + ".xml");
    if (!file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType()))
        return false;

    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    return true;
}

bool PresetManager::deleteUserPreset(const juce::String& name, const juce::File& dir)
{
    const auto clean = sanitizePresetName(name);
    if (clean.isEmpty())
        return false;

    const auto file = dir.getChildFile(clean + ".xml");
    if (!file.existsAsFile())
        return false;
    return file.deleteFile();
}
} // namespace obelisk::analyzer::state
