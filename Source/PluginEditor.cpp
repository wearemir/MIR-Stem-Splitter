#include "PluginEditor.h"

namespace
{
    const juce::Colour bg   { 0xff090711 };
    const juce::Colour panel{ 0xff171322 };
    const juce::Colour pink { 0xffff168b };
    const juce::Colour orange{ 0xffff8b36 };
    const juce::Colour cyan { 0xff28d8ed };
    const juce::Colour purple{ 0xffb044ff };
    const juce::Colour white{ 0xfffff3f5 };

    void drawWave (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int seed)
    {
        juce::Path p;
        const auto mid = r.getCentreY();
        p.startNewSubPath (r.getX(), mid);
        for (int x = 0; x < (int) r.getWidth(); x += 3)
        {
            const auto a = 4.0f + (float) ((x * (seed + 3) + seed * 17) % 29);
            p.lineTo (r.getX() + (float) x, mid - a);
            p.lineTo (r.getX() + (float) x + 1.0f, mid + a);
        }
        g.setColour (c.withAlpha (0.9f));
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }
}

MIRStemSplitterAudioProcessorEditor::MIRStemSplitterAudioProcessorEditor
    (MIRStemSplitterAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1040, 650);
    auto styleButton = [] (juce::TextButton& b, juce::Colour colour)
    {
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, colour);
        b.setColour (juce::TextButton::textColourOffId, white);
        b.setColour (juce::TextButton::textColourOnId, white);
    };
    styleButton (loadButton, pink);
    styleButton (separateButton, orange);
    styleButton (exportButton, pink);

    addAndMakeVisible (loadButton);
    addAndMakeVisible (separateButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (qualityBox);
    addAndMakeVisible (inputLabel);
    addAndMakeVisible (statusLabel);

    qualityBox.addItem ("BALANCED", 1);
    qualityBox.addItem ("MAXIMUM QUALITY", 2);
    qualityBox.addItem ("FAST / LOW MEMORY", 3);
    qualityBox.setSelectedId (1);

    inputLabel.setText ("No audio selected", juce::dontSendNotification);
    inputLabel.setColour (juce::Label::textColourId, white);
    inputLabel.setFont (juce::Font (15.0f));
    statusLabel.setText (statusText, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffffb2d6));
    statusLabel.setFont (juce::Font (12.0f));

    loadButton.onClick = [this] { chooseAudio(); };
    separateButton.onClick = [this] { startSeparation(); };
    exportButton.onClick = [this]
    {
        statusLabel.setText ("EXPORT WILL BE AVAILABLE AFTER AI ENGINE INTEGRATION", juce::dontSendNotification);
    };
}

void MIRStemSplitterAudioProcessorEditor::chooseAudio()
{
    chooser.launchAsync (juce::FileBrowserComponent::openMode
                       | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile())
                inputLabel.setText (f.getFileName(), juce::dontSendNotification);
        });
}

void MIRStemSplitterAudioProcessorEditor::startSeparation()
{
    statusLabel.setText ("AI SEPARATION ENGINE IS NOT CONNECTED IN THIS BUILD", juce::dontSendNotification);
}

void MIRStemSplitterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto area = getLocalBounds().toFloat();

    // Sunset header
    auto header = area.removeFromTop (166.0f);
    juce::ColourGradient sky (juce::Colour (0xff4b145e), 0, header.getY(),
                              juce::Colour (0xffff4d55), 0, header.getBottom(), false);
    sky.addColour (0.53, juce::Colour (0xffdf167c));
    g.setGradientFill (sky);
    g.fillRect (header);

    g.setColour (juce::Colour (0xffffbd55));
    g.fillEllipse (header.getRight() - 270.0f, header.getY() + 23.0f, 170.0f, 125.0f);

    // Skyline silhouette
    g.setColour (juce::Colour (0xff25102f));
    juce::Random random (17);
    float x = 0.0f;
    while (x < header.getWidth())
    {
        const float w = 15.0f + random.nextFloat() * 27.0f;
        const float h = 18.0f + random.nextFloat() * 54.0f;
        g.fillRect (x, header.getBottom() - h, w, h);
        x += w + 3.0f;
    }

    g.setColour (white);
    g.setFont (juce::Font (62.0f, juce::Font::bold | juce::Font::italic));
    g.drawFittedText ("MIR", header.toNearestInt(), juce::Justification::centred, 1);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("STEM SPLITTER  /  VST3", 25, 12, 270, 24, juce::Justification::left);

    auto content = getLocalBounds().reduced (24);
    content.removeFromTop (166);
    g.setColour (pink.withAlpha (0.85f));
    g.drawRoundedRectangle (content.toFloat(), 9.0f, 1.4f);

    content.removeFromTop (205);
    auto lanes = content.removeFromTop (272);
    const juce::String names[] { "VOCALS", "DRUMS", "BASS", "OTHER" };
    const juce::Colour colours[] { pink, orange, cyan, purple };
    for (int i = 0; i < 4; ++i)
    {
        auto row = lanes.removeFromTop (68).reduced (5, 3);
        g.setColour (panel);
        g.fillRoundedRectangle (row.toFloat(), 6.0f);
        g.setColour (colours[i]);
        g.fillRoundedRectangle (row.removeFromLeft (5).toFloat(), 2.0f);
        g.setFont (juce::Font (19.0f, juce::Font::bold));
        g.drawText (names[i], (int) row.getX() + 22, (int) row.getY(), 110, (int) row.getHeight(),
                    juce::Justification::centredLeft);
        drawWave (g, row.withTrimmedLeft (150).toFloat().reduced (2.0f, 12.0f), colours[i], i + 1);
    }

    g.setColour (panel);
    g.fillRoundedRectangle (24.0f, 505.0f, 992.0f, 105.0f, 8.0f);
    g.setColour (pink);
    g.drawRoundedRectangle (24.0f, 505.0f, 992.0f, 105.0f, 8.0f, 1.2f);
    g.setColour (white);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("AI STEM SEPARATION", 42, 516, 220, 24, juce::Justification::left);
}

void MIRStemSplitterAudioProcessorEditor::resized()
{
    loadButton.setBounds (38, 188, 145, 38);
    inputLabel.setBounds (196, 188, 490, 38);
    qualityBox.setBounds (760, 188, 240, 38);
    separateButton.setBounds (360, 540, 220, 48);
    exportButton.setBounds (780, 540, 205, 48);
    statusLabel.setBounds (42, 580, 700, 22);
}
