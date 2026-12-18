#include "PluginProcessor.h"
#include "PluginEditor.h"

MIRStemSplitterAudioProcessor::MIRStemSplitterAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void MIRStemSplitterAudioProcessor::prepareToPlay (double, int) {}
void MIRStemSplitterAudioProcessor::releaseResources() {}

bool MIRStemSplitterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getChannelSet (true, 0);
    const auto mainOut = layouts.getChannelSet (false, 0);
    return mainIn == mainOut && (mainIn == juce::AudioChannelSet::mono()
                              || mainIn == juce::AudioChannelSet::stereo());
}

void MIRStemSplitterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                   juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    // Initial VST3 shell: transparent pass-through until the separation engine is integrated.
    // The plugin is intentionally non-destructive in this development build.
    juce::ignoreUnused (buffer);
}

juce::AudioProcessorEditor* MIRStemSplitterAudioProcessor::createEditor()
{
    return new MIRStemSplitterAudioProcessorEditor (*this);
}

void MIRStemSplitterAudioProcessor::getStateInformation (juce::MemoryBlock&) {}
void MIRStemSplitterAudioProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MIRStemSplitterAudioProcessor();
}
