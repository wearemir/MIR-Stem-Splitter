#include "PluginEditor.h"
#include "BinaryData.h"
#include <array>

namespace
{
    const juce::Colour bg       { 0xff070707 };
    const juce::Colour panel    { 0xff121212 };
    const juce::Colour surface  { 0xff1b1b1b };
    const juce::Colour border   { 0xff4a4a4a };
    const juce::Colour white    { 0xfff4f4f4 };
    const juce::Colour muted    { 0xffa5a5a5 };

    const juce::Colour trackColours[]
    {
        juce::Colour (0xfff4f4f4),
        juce::Colour (0xffc9c9c9),
        juce::Colour (0xff999999),
        juce::Colour (0xff6c6c6c)
    };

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
        g.setColour (c.withAlpha (0.88f));
        g.strokePath (p, juce::PathStrokeType (1.35f));
    }
}

MIRStemSplitterAudioProcessorEditor::MIRStemSplitterAudioProcessorEditor
    (MIRStemSplitterAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1040, 680);

    const auto logoSvg = juce::String::fromUTF8 (BinaryData::mir_logo_svg, BinaryData::mir_logo_svgSize);
    if (auto xml = juce::XmlDocument::parse (logoSvg))
        logoDrawable = juce::Drawable::createFromSVG (*xml);

    auto styleButton = [] (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, surface);
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff393939));
        b.setColour (juce::TextButton::textColourOffId, white);
        b.setColour (juce::TextButton::textColourOnId, white);
    };

    styleButton (loadButton);
    styleButton (separateButton);
    styleButton (exportButton);

    addAndMakeVisible (loadButton);
    addAndMakeVisible (separateButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (qualityBox);
    addAndMakeVisible (inputLabel);
    addAndMakeVisible (statusLabel);

    qualityBox.addItem ("FAST / LOW MEMORY", 1);
    qualityBox.addItem ("BALANCED", 2);
    qualityBox.addItem ("MAXIMUM QUALITY", 3);
    qualityBox.setSelectedId (2);
    qualityBox.setColour (juce::ComboBox::backgroundColourId, surface);
    qualityBox.setColour (juce::ComboBox::textColourId, white);
    qualityBox.setColour (juce::ComboBox::outlineColourId, border);
    qualityBox.setColour (juce::ComboBox::arrowColourId, white);

    inputLabel.setText ("No audio selected", juce::dontSendNotification);
    inputLabel.setColour (juce::Label::textColourId, white);
    inputLabel.setFont (juce::Font (14.0f));

    statusLabel.setText ("READY  |  OFFLINE AI STEM SEPARATION", juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, muted);
    statusLabel.setFont (juce::Font (11.5f));

    loadButton.onClick = [this] { chooseAudio(); };
    separateButton.onClick = [this] { startSeparation(); };
    exportButton.onClick = [this]
    {
        if (outputFolder.isDirectory())
            outputFolder.startAsProcess();
        else
            statusLabel.setText ("SEPARATE A TRACK FIRST TO CREATE THE STEM FOLDER",
                                 juce::dontSendNotification);
    };
}

MIRStemSplitterAudioProcessorEditor::~MIRStemSplitterAudioProcessorEditor()
{
    stopTimer();
    // Do not leave a detached AI worker running if the plugin window is closed.
    if (workerProcess.isRunning())
        workerProcess.kill();
}

juce::File MIRStemSplitterAudioProcessorEditor::findWorkerExecutable() const
{
    // First check the standard MIR installation location.
    const auto programFiles = juce::SystemStats::getEnvironmentVariable (
        "ProgramW6432", "C:\\Program Files");
    const auto standardWorker = juce::File (programFiles)
        .getChildFile ("MIR")
        .getChildFile ("Stem Splitter")
        .getChildFile ("Worker")
        .getChildFile ("MIRStemWorker.exe");

    if (standardWorker.existsAsFile())
        return standardWorker;

    // Also support the FL Studio portable/custom installation layout:
    // <FL Studio folder>\\Plugins\\Fruity\\Generators\\Stem Splitter\\Worker
    const auto hostApplication = juce::File::getSpecialLocation (
        juce::File::currentApplicationFile);
    const auto flStudioWorker = hostApplication.getParentDirectory()
        .getChildFile ("Plugins")
        .getChildFile ("Fruity")
        .getChildFile ("Generators")
        .getChildFile ("Stem Splitter")
        .getChildFile ("Worker")
        .getChildFile ("MIRStemWorker.exe");

    return flStudioWorker;
}

bool MIRStemSplitterAudioProcessorEditor::allStemsExist() const
{
    const juce::String names[] { "Vocals.wav", "Drums.wav", "Bass.wav", "Other.wav" };
    for (const auto& name : names)
        if (! outputFolder.getChildFile (name).existsAsFile())
            return false;
    return true;
}

void MIRStemSplitterAudioProcessorEditor::chooseAudio()
{
    chooser.launchAsync (juce::FileBrowserComponent::openMode
                       | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile())
            {
                selectedAudioFile = file;
                inputLabel.setText (file.getFileName(), juce::dontSendNotification);
                outputFolder = file.getParentDirectory().getChildFile (
                    file.getFileNameWithoutExtension() + "_MIR_Stems");
                statusLabel.setText ("READY TO SEPARATE  |  OUTPUT: " + outputFolder.getFullPathName(),
                                     juce::dontSendNotification);
            }
        });
}

void MIRStemSplitterAudioProcessorEditor::startSeparation()
{
    if (workerProcess.isRunning())
    {
        statusLabel.setText ("SEPARATION IS ALREADY RUNNING", juce::dontSendNotification);
        return;
    }

    if (! selectedAudioFile.existsAsFile())
    {
        statusLabel.setText ("LOAD AN AUDIO FILE FIRST", juce::dontSendNotification);
        return;
    }

    const auto worker = findWorkerExecutable();
    if (! worker.existsAsFile())
    {
        statusLabel.setText ("AI WORKER NOT INSTALLED  |  INSTALL THE MIR SETUP PACKAGE",
                             juce::dontSendNotification);
        return;
    }

    const auto folderResult = outputFolder.createDirectory();
    if (folderResult.failed())
    {
        statusLabel.setText ("CANNOT CREATE OUTPUT FOLDER: " + folderResult.getErrorMessage(),
                             juce::dontSendNotification);
        return;
    }

    const auto quality = qualityBox.getSelectedId() == 1 ? "fast"
                       : qualityBox.getSelectedId() == 3 ? "maximum" : "balanced";

    juce::StringArray arguments;
    arguments.add (worker.getFullPathName());
    arguments.add ("--input");
    arguments.add (selectedAudioFile.getFullPathName());
    arguments.add ("--output");
    arguments.add (outputFolder.getFullPathName());
    arguments.add ("--quality");
    arguments.add (quality);

    workerOutput.clear();
    if (! workerProcess.start (arguments, juce::ChildProcess::wantStdOut
                                         | juce::ChildProcess::wantStdErr))
    {
        statusLabel.setText ("COULD NOT START THE MIR AI WORKER", juce::dontSendNotification);
        return;
    }

    loadButton.setEnabled (false);
    separateButton.setEnabled (false);
    exportButton.setEnabled (false);
    statusLabel.setText ("PROCESSING  |  AI STEM SEPARATION STARTED — THIS MAY TAKE A WHILE",
                         juce::dontSendNotification);
    startTimer (500);
}

void MIRStemSplitterAudioProcessorEditor::timerCallback()
{
    std::array<char, 4096> buffer {};
    for (;;)
    {
        const auto bytes = workerProcess.readProcessOutput (buffer.data(), (int) buffer.size());
        if (bytes <= 0)
            break;
        workerOutput += juce::String::fromUTF8 (buffer.data(), bytes);
        if (workerOutput.length() > 6000)
            workerOutput = workerOutput.substring (workerOutput.length() - 6000);
    }

    if (workerProcess.isRunning())
        return;

    stopTimer();
    loadButton.setEnabled (true);
    separateButton.setEnabled (true);
    exportButton.setEnabled (true);

    if (workerProcess.getExitCode() == 0 && allStemsExist())
    {
        statusLabel.setText ("SEPARATION COMPLETE  |  VOCALS / DRUMS / BASS / OTHER SAVED",
                             juce::dontSendNotification);
    }
    else
    {
        auto error = outputFolder.getChildFile ("MIR-separation-error.txt");
        auto message = error.existsAsFile()
            ? error.loadFileAsString().substring (0, 180)
            : "Exit code " + juce::String ((int) workerProcess.getExitCode());
        statusLabel.setText ("SEPARATION FAILED  |  " + message.replaceCharacters ("\\r\\n", "  "),
                             juce::dontSendNotification);
    }
}

void MIRStemSplitterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto area = getLocalBounds().toFloat();

    // Minimal monochrome header with the MIR mark as the centrepiece.
    auto header = area.removeFromTop (148.0f);
    g.setColour (juce::Colour (0xff090909));
    g.fillRect (header);
    g.setColour (border);
    g.drawHorizontalLine ((int) header.getBottom() - 1, 20.0f, getWidth() - 20.0f);

    if (logoDrawable != nullptr)
        logoDrawable->drawWithin (g,
            juce::Rectangle<float> (header.getCentreX() - 78.0f, header.getY() + 4.0f, 156.0f, 136.0f),
            juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);

    g.setColour (muted);
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText ("MIR  /  STEM SPLITTER", 26, 18, 230, 20, juce::Justification::left);
    g.drawText ("VST3  /  FOUR STEMS", getWidth() - 256, 18, 230, 20, juce::Justification::right);

    auto frame = getLocalBounds().reduced (20);
    frame.removeFromTop (148);
    g.setColour (border);
    g.drawRoundedRectangle (frame.toFloat(), 9.0f, 1.2f);

    // Four restrained grey waveforms on individual dark lanes.
    const juce::String names[] { "VOCALS", "DRUMS", "BASS", "OTHER" };
    for (int i = 0; i < 4; ++i)
    {
        auto row = juce::Rectangle<int> (26, 242 + i * 66, getWidth() - 52, 61).reduced (2, 2);
        g.setColour (panel);
        g.fillRoundedRectangle (row.toFloat(), 5.0f);
        g.setColour (trackColours[i]);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) row.getX(), (float) row.getY(), 4.0f,
                                                        (float) row.getHeight()), 2.0f);
        g.setFont (juce::Font (16.0f, juce::Font::bold));
        g.setColour (trackColours[i]);
        g.drawText (names[i], row.getX() + 22, row.getY(), 112, row.getHeight(),
                    juce::Justification::centredLeft);
        drawWave (g, row.toFloat().withTrimmedLeft (148).reduced (2.0f, 10.0f),
                  trackColours[i], i + 1);
    }

    // Dedicated controls panel.
    g.setColour (panel);
    g.fillRoundedRectangle (24.0f, 520.0f, (float) getWidth() - 48.0f, 136.0f, 8.0f);
    g.setColour (border);
    g.drawRoundedRectangle (24.0f, 520.0f, (float) getWidth() - 48.0f, 136.0f, 8.0f, 1.1f);
    g.setColour (white);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("AI STEM SEPARATION", 42, 529, 260, 22, juce::Justification::left);
}

void MIRStemSplitterAudioProcessorEditor::resized()
{
    loadButton.setBounds (36, 178, 145, 38);
    inputLabel.setBounds (194, 178, 510, 38);
    qualityBox.setBounds (760, 178, 240, 38);
    separateButton.setBounds (350, 562, 220, 46);
    exportButton.setBounds (778, 562, 205, 46);
    statusLabel.setBounds (42, 619, 700, 22);
}
