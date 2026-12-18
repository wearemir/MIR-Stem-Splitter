#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class MIRStemSplitterAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MIRStemSplitterAudioProcessorEditor (MIRStemSplitterAudioProcessor&);
    ~MIRStemSplitterAudioProcessorEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MIRStemSplitterAudioProcessor& audioProcessor;
    juce::TextButton loadButton { "LOAD AUDIO" };
    juce::TextButton separateButton { "SEPARATE" };
    juce::TextButton exportButton { "EXPORT STEMS" };
    juce::ComboBox qualityBox;
    juce::Label inputLabel, statusLabel;
    juce::FileChooser chooser { "Choose audio file", {}, "*.wav;*.aif;*.aiff;*.flac;*.mp3" };
    juce::String statusText { "READY  |  VST3 SHELL - AI ENGINE NOT YET CONNECTED" };

    void chooseAudio();
    void startSeparation();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MIRStemSplitterAudioProcessorEditor)
};
