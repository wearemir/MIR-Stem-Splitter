#include "PluginProcessor.h"
#include "PluginEditor.h"

MIRStemSplitterAudioProcessor::MIRStemSplitterAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    readAheadThread.startThread();
    audioFormatManager.registerBasicFormats();
    for (auto& value : stemMuted) value.store (false);
    for (auto& value : stemSolo) value.store (false);
    for (auto& value : stemLoaded) value.store (false);
}

MIRStemSplitterAudioProcessor::~MIRStemSplitterAudioProcessor()
{
    stopAllPreviews();
    sourceTransport.setSource (nullptr);
    for (auto& transport : stemTransports)
        transport.setSource (nullptr);
    readAheadThread.stopThread (2000);
    sourceReader.reset();
    for (auto& reader : stemReaders)
        reader.reset();
}

void MIRStemSplitterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    previewScratch.setSize (2, juce::jmax (1, samplesPerBlock), false, true, true);
    sourceTransport.prepareToPlay (samplesPerBlock, sampleRate);
    for (auto& transport : stemTransports)
        transport.prepareToPlay (samplesPerBlock, sampleRate);
}

void MIRStemSplitterAudioProcessor::releaseResources()
{
    sourceTransport.releaseResources();
    for (auto& transport : stemTransports)
        transport.releaseResources();
}

bool MIRStemSplitterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getChannelSet (true, 0);
    const auto mainOut = layouts.getChannelSet (false, 0);
    return mainIn == mainOut && (mainIn == juce::AudioChannelSet::mono()
                              || mainIn == juce::AudioChannelSet::stereo());
}

bool MIRStemSplitterAudioProcessor::loadSourcePreview (const juce::File& file)
{
    auto* reader = audioFormatManager.createReaderFor (file);
    if (reader == nullptr)
        return false;

    pauseSourcePreview();
    sourceTransport.setSource (nullptr);
    sourceReader.reset();
    sourceReader = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
    sourceTransport.setSource (sourceReader.get(), 32768, &readAheadThread, reader->sampleRate);
    sourceTransport.setPosition (0.0);
    return true;
}

void MIRStemSplitterAudioProcessor::playSourcePreview()
{
    stemPreviewEnabled.store (false);
    for (auto& transport : stemTransports)
        transport.stop();
    if (sourceTransport.getLengthInSeconds() > 0.0
        && sourceTransport.getCurrentPosition() >= sourceTransport.getLengthInSeconds() - 0.05)
        sourceTransport.setPosition (0.0);
    sourcePreviewEnabled.store (true);
    sourceTransport.start();
}

void MIRStemSplitterAudioProcessor::pauseSourcePreview()
{
    sourceTransport.stop();
    sourcePreviewEnabled.store (false);
}

void MIRStemSplitterAudioProcessor::stopAllPreviews()
{
    pauseSourcePreview();
    stemPreviewEnabled.store (false);
    for (auto& transport : stemTransports)
        transport.stop();
}

void MIRStemSplitterAudioProcessor::setSourcePosition (double seconds)
{
    sourceTransport.setPosition (juce::jmax (0.0, seconds));
}

double MIRStemSplitterAudioProcessor::getSourcePosition() const
{
    return sourceTransport.getCurrentPosition();
}

double MIRStemSplitterAudioProcessor::getSourceLength() const
{
    return sourceTransport.getLengthInSeconds();
}

bool MIRStemSplitterAudioProcessor::isSourcePlaying() const
{
    return sourceTransport.isPlaying();
}

bool MIRStemSplitterAudioProcessor::loadStemPreview (int stemIndex, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (stemIndex, 4))
        return false;
    auto* reader = audioFormatManager.createReaderFor (file);
    if (reader == nullptr)
        return false;

    auto& transport = stemTransports[(size_t) stemIndex];
    transport.stop();
    transport.setSource (nullptr);
    stemReaders[(size_t) stemIndex].reset();
    stemReaders[(size_t) stemIndex] =
        std::make_unique<juce::AudioFormatReaderSource> (reader, true);
    transport.setSource (stemReaders[(size_t) stemIndex].get(), 32768, &readAheadThread, reader->sampleRate);
    transport.setPosition (0.0);
    stemLoaded[(size_t) stemIndex].store (true);
    stemMuted[(size_t) stemIndex].store (false);
    stemSolo[(size_t) stemIndex].store (false);
    return true;
}

void MIRStemSplitterAudioProcessor::clearStemPreview (int stemIndex)
{
    if (! juce::isPositiveAndBelow (stemIndex, 4))
        return;
    auto& transport = stemTransports[(size_t) stemIndex];
    transport.stop();
    transport.setSource (nullptr);
    stemReaders[(size_t) stemIndex].reset();
    stemLoaded[(size_t) stemIndex].store (false);
    stemMuted[(size_t) stemIndex].store (false);
    stemSolo[(size_t) stemIndex].store (false);
}

void MIRStemSplitterAudioProcessor::playStemPreviews()
{
    pauseSourcePreview();
    sourceTransport.stop();
    for (auto& transport : stemTransports)
        transport.setPosition (0.0);
    stemPreviewEnabled.store (true);
    for (auto& transport : stemTransports)
        transport.start();
}

bool MIRStemSplitterAudioProcessor::isStemPreviewPlaying() const
{
    if (! stemPreviewEnabled.load())
        return false;
    for (int i = 0; i < 4; ++i)
        if (stemLoaded[(size_t) i].load() && stemTransports[(size_t) i].isPlaying())
            return true;
    return false;
}

void MIRStemSplitterAudioProcessor::setStemMuted (int stemIndex, bool shouldMute)
{
    if (juce::isPositiveAndBelow (stemIndex, 4))
        stemMuted[(size_t) stemIndex].store (shouldMute);
}

void MIRStemSplitterAudioProcessor::setStemSolo (int stemIndex, bool shouldSolo)
{
    if (juce::isPositiveAndBelow (stemIndex, 4))
        stemSolo[(size_t) stemIndex].store (shouldSolo);
}

bool MIRStemSplitterAudioProcessor::isStemLoaded (int stemIndex) const
{
    return juce::isPositiveAndBelow (stemIndex, 4)
        && stemLoaded[(size_t) stemIndex].load();
}

void MIRStemSplitterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                   juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    const int channels = juce::jmin (buffer.getNumChannels(), previewScratch.getNumChannels());
    const int samples = juce::jmin (buffer.getNumSamples(), previewScratch.getNumSamples());

    const bool sourceRequested = sourcePreviewEnabled.load();
    const bool sourcePlaying = sourceRequested && sourceTransport.isPlaying();
    if (sourceRequested && ! sourcePlaying)
        sourcePreviewEnabled.store (false);

    bool stemsPlaying = false;
    if (stemPreviewEnabled.load())
    {
        for (int i = 0; i < 4; ++i)
            stemsPlaying = stemsPlaying
                || (stemLoaded[(size_t) i].load() && stemTransports[(size_t) i].isPlaying());
        if (! stemsPlaying)
            stemPreviewEnabled.store (false);
    }

    const bool previewActive = sourcePlaying || stemsPlaying;

    // When the plugin is auditioning a preview, replace the host input rather
    // than layering the preview on top of whatever happens to be on the mixer.
    if (previewActive)
        buffer.clear();

    if (samples <= 0)
        return;

    if (sourcePlaying)
    {
        previewScratch.clear (0, samples);
        sourceTransport.getNextAudioBlock ({ &previewScratch, 0, samples });
        for (int ch = 0; ch < channels; ++ch)
            buffer.addFrom (ch, 0, previewScratch, ch, 0, samples);
    }

    if (stemPreviewEnabled.load())
    {
        bool anySolo = false;
        for (int i = 0; i < 4; ++i)
            anySolo = anySolo || (stemLoaded[(size_t) i].load() && stemSolo[(size_t) i].load());

        for (int i = 0; i < 4; ++i)
        {
            const bool loaded = stemLoaded[(size_t) i].load();
            const bool solo = stemSolo[(size_t) i].load();
            const bool muted = stemMuted[(size_t) i].load();
            if (! loaded || muted || (anySolo && ! solo))
                continue;

            previewScratch.clear (0, samples);
            stemTransports[(size_t) i].getNextAudioBlock ({ &previewScratch, 0, samples });
            for (int ch = 0; ch < channels; ++ch)
                buffer.addFrom (ch, 0, previewScratch, ch, 0, samples);
        }
    }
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
