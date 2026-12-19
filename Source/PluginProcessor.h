#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class MIRStemSplitterAudioProcessor final : public juce::AudioProcessor
{
public:
    MIRStemSplitterAudioProcessor();
    ~MIRStemSplitterAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool loadSourcePreview (const juce::File& file);
    void playSourcePreview();
    void pauseSourcePreview();
    void stopAllPreviews();
    void setSourcePosition (double seconds);
    double getSourcePosition() const;
    double getSourceLength() const;
    bool isSourcePlaying() const;

    bool loadStemPreview (int stemIndex, const juce::File& file);
    void clearStemPreview (int stemIndex);
    void playStemPreviews();
    bool isStemPreviewPlaying() const;
    void setStemMuted (int stemIndex, bool shouldMute);
    void setStemSolo (int stemIndex, bool shouldSolo);
    bool isStemLoaded (int stemIndex) const;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    juce::AudioFormatManager audioFormatManager;
    juce::TimeSliceThread readAheadThread { "MIR Preview Read Ahead" };
    // Reader sources must outlive the transports that reference them.
    std::unique_ptr<juce::AudioFormatReaderSource> sourceReader;
    std::array<std::unique_ptr<juce::AudioFormatReaderSource>, 4> stemReaders;
    juce::AudioTransportSource sourceTransport;
    std::array<juce::AudioTransportSource, 4> stemTransports;
    std::array<std::atomic<bool>, 4> stemMuted {};
    std::array<std::atomic<bool>, 4> stemSolo {};
    std::array<std::atomic<bool>, 4> stemLoaded {};
    std::atomic<bool> sourcePreviewEnabled { false };
    std::atomic<bool> stemPreviewEnabled { false };
    juce::AudioBuffer<float> previewScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MIRStemSplitterAudioProcessor)
};
