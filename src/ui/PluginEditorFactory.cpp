#include "../PluginEditor.h"
#include "../PluginProcessor.h"

namespace obelisk::analyzer
{
juce::AudioProcessorEditor* MonolithAnalyzerAudioProcessor::createEditor()
{
    return new MonolithAnalyzerAudioProcessorEditor(*this);
}
} // namespace obelisk::analyzer

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new obelisk::analyzer::MonolithAnalyzerAudioProcessor();
}
