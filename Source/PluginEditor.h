#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class MIRStemSplitterAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                   private juce::Timer,
                                                   private juce::ChangeListener
{
public:
    explicit MIRStemSplitterAudioProcessorEditor (MIRStemSplitterAudioProcessor&);
    ~MIRStemSplitterAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MIRStemSplitterAudioProcessor& audioProcessor;
    juce::TextButton loadButton { "LOAD AUDIO" };
    juce::TextButton separateButton { "SEPARATE" };
    juce::TextButton exportButton { "OPEN STEM FOLDER" };
    juce::ComboBox qualityBox;
    juce::Label inputLabel, statusLabel;
    juce::FileChooser chooser { "Choose audio file", {}, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg" };

    juce::AudioFormatManager audioFormatManager;
    juce::AudioThumbnailCache thumbnailCache { 8 };
    juce::AudioThumbnail audioThumbnail { 512, audioFormatManager, thumbnailCache };

    juce::File selectedAudioFile;
    juce::File outputFolder;
    juce::ChildProcess workerProcess;
    juce::String workerOutput;
    std::unique_ptr<juce::Drawable> logoDrawable;

    void chooseAudio();
    void startSeparation();
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::File findWorkerExecutable() const;
    bool allStemsExist() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MIRStemSplitterAudioProcessorEditor)
};
