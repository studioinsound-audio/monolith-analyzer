#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

namespace obelisk::analyzer::state
{
/**
 * Manages 7 Factory Presets plus unlimited custom User Presets stored as XML
 * inside %APPDATA%/InSoundAudio/MonolithAnalyzer/Presets (or custom directory).
 */
class PresetManager
{
public:
    static constexpr int kFactoryCount = 7;

    static juce::StringArray getFactoryPresetNames();
    static void applyFactoryPreset(int index, juce::AudioProcessorValueTreeState& apvts);

    static juce::File getDefaultUserPresetDir();
    static juce::String sanitizePresetName(const juce::String& rawName);

    static juce::StringArray listUserPresets(const juce::File& dir = getDefaultUserPresetDir());
    static bool saveUserPreset(const juce::String& name,
                               juce::AudioProcessorValueTreeState& apvts,
                               const juce::File& dir = getDefaultUserPresetDir());
    static bool loadUserPreset(const juce::String& name,
                               juce::AudioProcessorValueTreeState& apvts,
                               const juce::File& dir = getDefaultUserPresetDir());
    static bool deleteUserPreset(const juce::String& name,
                                 const juce::File& dir = getDefaultUserPresetDir());
};
} // namespace obelisk::analyzer::state
