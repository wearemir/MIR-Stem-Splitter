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
        const auto maxAmplitude = juce::jmax (2.0f, r.getHeight() * 0.40f);
        p.startNewSubPath (r.getX(), mid);
        for (int x = 0; x < (int) r.getWidth(); x += 3)
        {
            const auto sample = (float) ((x * (seed + 3) + seed * 17) % 100) / 100.0f;
            const auto a = 1.5f + sample * maxAmplitude;
            p.lineTo (r.getX() + (float) x, mid - a);
            p.lineTo (r.getX() + (float) x + 1.0f, mid + a);
        }
        g.setColour (c.withAlpha (0.88f));
        g.strokePath (p, juce::PathStrokeType (1.35f));
    }
    struct EditorLayout
    {
        juce::Rectangle<int> header, fileBar, sourceWaveform, controlsPanel;
        juce::Rectangle<int> loadButton, inputLabel, qualityBox;
        juce::Rectangle<int> separateButton, exportButton, statusLabel;
        std::array<juce::Rectangle<int>, 4> stemRows;
    };

    EditorLayout makeEditorLayout (juce::Rectangle<int> bounds)
    {
        EditorLayout layout;
        const int width = bounds.getWidth();
        const int height = bounds.getHeight();
        const int margin = juce::jmax (14, juce::roundToInt (width * 0.02f));

        const int headerHeight = juce::jlimit (96, 148, juce::roundToInt (height * 0.20f));
        const int controlsHeight = juce::jlimit (108, 136, juce::roundToInt (height * 0.23f));
        const int panelY = juce::jmax (headerHeight + 210, height - controlsHeight - 12);

        layout.header = { 0, 0, width, headerHeight };
        layout.fileBar = { margin, headerHeight + 10, width - 2 * margin, 36 };
        layout.controlsPanel = { margin, panelY, width - 2 * margin, height - panelY - 12 };

        const int loadWidth = juce::jmin (145, juce::jmax (104, width / 6));
        const int qualityWidth = juce::jmin (240, juce::jmax (150, width / 4));
        const int loadX = margin + 2;
        const int qualityX = width - margin - qualityWidth - 2;
        layout.loadButton = { loadX, layout.fileBar.getY(), loadWidth, 36 };
        layout.qualityBox = { qualityX, layout.fileBar.getY(), qualityWidth, 36 };
        const int labelX = layout.loadButton.getRight() + 12;
        layout.inputLabel = { labelX, layout.fileBar.getY(),
                              juce::jmax (40, qualityX - labelX - 12), 36 };

        const int waveformY = layout.fileBar.getBottom() + 10;
        const int waveformHeight = juce::jlimit (42, 68, juce::roundToInt (height * 0.10f));
        layout.sourceWaveform = { margin + 2, waveformY, width - 2 * margin - 4, waveformHeight };

        const int stemTop = layout.sourceWaveform.getBottom() + 9;
        const int stemBottom = layout.controlsPanel.getY() - 10;
        const int stemGap = juce::jlimit (3, 5, juce::roundToInt (height * 0.008f));
        const int rowHeight = juce::jmax (18, (stemBottom - stemTop - 3 * stemGap) / 4);
        for (int i = 0; i < 4; ++i)
            layout.stemRows[(size_t) i] = { margin + 2, stemTop + i * (rowHeight + stemGap),
                                            width - 2 * margin - 4, rowHeight };

        const auto panel = layout.controlsPanel;
        const int buttonHeight = juce::jlimit (36, 46, panel.getHeight() / 3);
        const int buttonY = panel.getY() + 30;
        const int buttonWidth = juce::jmin (220, juce::jmax (150, width / 5));
        const int exportWidth = juce::jmin (205, juce::jmax (150, width / 5));
        layout.separateButton = { (width - buttonWidth) / 2, buttonY, buttonWidth, buttonHeight };
        layout.exportButton = { width - margin - exportWidth - 8, buttonY, exportWidth, buttonHeight };
        layout.statusLabel = { panel.getX() + 18, panel.getBottom() - 26,
                               panel.getWidth() - 36, 18 };
        return layout;
    }

}

MIRStemSplitterAudioProcessorEditor::MIRStemSplitterAudioProcessorEditor
    (MIRStemSplitterAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1040, 720);

    audioFormatManager.registerBasicFormats();
    audioThumbnail.addChangeListener (this);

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
    audioThumbnail.removeChangeListener (this);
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
                audioThumbnail.setSource (new juce::FileInputSource (file));
                repaint();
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


void MIRStemSplitterAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // AudioThumbnail loads and analyses the file in the background.
    // Its listener notifies the editor when more waveform data is ready.
    repaint();
}

void MIRStemSplitterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto layout = makeEditorLayout (getLocalBounds());

    // Monochrome header and centred MIR mark.
    g.setColour (juce::Colour (0xff090909));
    g.fillRect (layout.header);
    g.setColour (border);
    g.drawHorizontalLine (layout.header.getBottom() - 1, 18.0f, (float) getWidth() - 18.0f);

    if (logoDrawable != nullptr)
    {
        const auto logoArea = layout.header.reduced (layout.header.getWidth() / 2 - 76, 5);
        logoDrawable->drawWithin (g, logoArea.toFloat(),
            juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);
    }

    g.setColour (muted);
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText ("MIR  /  STEM SPLITTER", 22, 8, 230, 18, juce::Justification::left);
    g.drawText ("VST3  /  FOUR STEMS", getWidth() - 252, 8, 230, 18, juce::Justification::right);

    // Imported source-track waveform sits directly below the file controls.
    g.setColour (panel);
    g.fillRoundedRectangle (layout.sourceWaveform.toFloat(), 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (layout.sourceWaveform.toFloat(), 5.0f, 1.0f);
    auto sourceArea = layout.sourceWaveform.reduced (12, 7);
    auto sourceLabel = sourceArea.removeFromLeft (82);
    g.setColour (white);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("SOURCE", sourceLabel, juce::Justification::centredLeft);

    if (audioThumbnail.getNumChannels() > 0 && audioThumbnail.getTotalLength() > 0.0)
    {
        g.setColour (juce::Colour (0xffeeeeee));
        audioThumbnail.drawChannels (g, sourceArea, 0.0,
                                     audioThumbnail.getTotalLength(), 0.9f);
    }
    else
    {
        g.setColour (muted);
        g.setFont (juce::Font (11.0f));
        g.drawText ("IMPORT A TRACK TO DISPLAY ITS WAVEFORM",
                    sourceArea, juce::Justification::centredLeft);
    }

    g.setColour (border);
    g.drawRoundedRectangle (layout.controlsPanel.toFloat(), 8.0f, 1.1f);
    g.setColour (panel);
    g.fillRoundedRectangle (layout.controlsPanel.toFloat(), 8.0f);
    // Re-draw the outline above the panel fill.
    g.setColour (border);
    g.drawRoundedRectangle (layout.controlsPanel.toFloat(), 8.0f, 1.1f);

    g.setColour (white);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("AI STEM SEPARATION",
                layout.controlsPanel.getX() + 18, layout.controlsPanel.getY() + 8,
                260, 18, juce::Justification::left);

    const juce::String names[] { "VOCALS", "DRUMS", "BASS", "OTHER" };
    for (int i = 0; i < 4; ++i)
    {
        auto row = layout.stemRows[(size_t) i];
        g.setColour (panel);
        g.fillRoundedRectangle (row.toFloat(), 5.0f);
        g.setColour (trackColours[i]);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) row.getX(), (float) row.getY(),
                                                        4.0f, (float) row.getHeight()), 2.0f);
        g.setFont (juce::Font (juce::jlimit (12.0f, 16.0f, row.getHeight() * 0.28f),
                               juce::Font::bold));
        g.drawText (names[i], row.getX() + 18, row.getY(), 112, row.getHeight(),
                    juce::Justification::centredLeft);
        drawWave (g, row.toFloat().withTrimmedLeft (138).reduced (2.0f, 6.0f),
                  trackColours[i], i + 1);
    }
}

void MIRStemSplitterAudioProcessorEditor::resized()
{
    const auto layout = makeEditorLayout (getLocalBounds());
    loadButton.setBounds (layout.loadButton);
    inputLabel.setBounds (layout.inputLabel);
    qualityBox.setBounds (layout.qualityBox);
    separateButton.setBounds (layout.separateButton);
    exportButton.setBounds (layout.exportButton);
    statusLabel.setBounds (layout.statusLabel);
}
