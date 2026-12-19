#pragma once
#include <JuceHeader.h>
#include <array>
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
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    MIRStemSplitterAudioProcessor& audioProcessor;
    juce::TextButton loadButton { "LOAD AUDIO" };
    juce::TextButton playSourceButton { "PLAY SOURCE" };
    juce::TextButton rangeButton { "SELECT RANGE" };
    juce::TextButton playStemsButton { "PLAY STEMS" };
    juce::TextButton separateButton { "SEPARATE" };
    juce::TextButton exportButton { "OPEN STEM FOLDER" };
    juce::ComboBox qualityBox;
    juce::Label inputLabel, statusLabel, analysisLabel;
    juce::FileChooser chooser { "Choose audio file", {}, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg" };

    juce::AudioFormatManager audioFormatManager;
    juce::AudioThumbnailCache thumbnailCache { 8 };
    juce::AudioThumbnail audioThumbnail { 512, audioFormatManager, thumbnailCache };
    std::array<std::unique_ptr<juce::AudioThumbnail>, 4> stemThumbnails;
    std::array<juce::TextButton, 4> stemExportButtons;
    std::array<juce::TextButton, 4> stemMuteButtons;
    std::array<juce::TextButton, 4> stemSoloButtons;

    juce::File selectedAudioFile;
    juce::File outputFolder;
    juce::File analysisFolder;
    juce::ChildProcess workerProcess;
    juce::ChildProcess analysisProcess;
    bool analysisPending = false;
    bool separationPending = false;
    juce::String workerOutput;
    juce::String analysisOutput;
    std::unique_ptr<juce::Drawable> logoDrawable;

    double detectedBpm = 0.0;
    juce::String detectedKey { "Analysing..." };
    double rangeStartSeconds = 0.0;
    double rangeEndSeconds = 0.0;
    bool rangeSelected = false;
    bool rangeDragActive = false;
    juce::Point<int> rangeDragOrigin;

    void chooseAudio();
    void beginTrackAnalysis();
    void finishTrackAnalysis();
    void startSeparation();
    void loadSeparatedStems();
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::File findWorkerExecutable() const;
    juce::String stemOutputName (int stemIndex) const;
    juce::String stemName (int stemIndex) const;
    bool allRequestedStemsExist() const;
    double sourceTimeAtX (int x) const;
    void updateRangeFromMouse (int x);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MIRStemSplitterAudioProcessorEditor)
};
