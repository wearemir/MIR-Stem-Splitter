#include "PluginEditor.h"
#include "BinaryData.h"
#include <array>
#include <cmath>

namespace
{
    // EXODUS: soot-black surfaces, ember orange accents and blood-red highlights.
    const juce::Colour bg       { 0xff080503 };
    const juce::Colour panel    { 0xff130c08 };
    const juce::Colour surface  { 0xff21110b };
    const juce::Colour border   { 0xff63301b };
    const juce::Colour white    { 0xffffeadc };
    const juce::Colour muted    { 0xffbc8c6c };
    const juce::Colour accent   { 0xffff4b1f };

    const juce::Colour trackColours[]
    {
        juce::Colour (0xffff4b1f),
        juce::Colour (0xffff8b24),
        juce::Colour (0xffe5aa42),
        juce::Colour (0xffc63d26)
    };

    void drawWave (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int seed)
    {
        if (r.getWidth() <= 0.0f || r.getHeight() <= 2.0f)
            return;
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
        g.strokePath (p, juce::PathStrokeType (1.25f));
    }

    struct EditorLayout
    {
        juce::Rectangle<int> header, fileBar, sourceWaveform, controlsPanel;
        juce::Rectangle<int> loadButton, playSourceButton, rangeButton;
        juce::Rectangle<int> inputLabel, analysisLabel, qualityBox;
        juce::Rectangle<int> playStemsButton, separateButton, exportButton, statusLabel;
        std::array<juce::Rectangle<int>, 4> stemRows;
        std::array<juce::Rectangle<int>, 4> stemExportButtons;
        std::array<juce::Rectangle<int>, 4> stemMuteButtons;
        std::array<juce::Rectangle<int>, 4> stemSoloButtons;
    };

    EditorLayout makeEditorLayout (juce::Rectangle<int> bounds)
    {
        EditorLayout layout;
        const int width = bounds.getWidth();
        const int height = bounds.getHeight();
        const int margin = juce::jmax (12, juce::roundToInt (width * 0.02f));

        const int headerHeight = juce::jlimit (82, 136, juce::roundToInt (height * 0.18f));
        const int controlsHeight = juce::jlimit (100, 130, juce::roundToInt (height * 0.20f));
        const int panelY = juce::jmax (headerHeight + 196, height - controlsHeight - 10);

        layout.header = { 0, 0, width, headerHeight };
        layout.fileBar = { margin, headerHeight + 8, width - 2 * margin, 36 };
        layout.controlsPanel = { margin, panelY, width - 2 * margin, height - panelY - 10 };

        const int loadWidth = juce::jmin (118, juce::jmax (92, width / 9));
        const int playWidth = juce::jmin (112, juce::jmax (84, width / 10));
        const int rangeWidth = juce::jmin (126, juce::jmax (94, width / 9));
        const int qualityWidth = juce::jmin (190, juce::jmax (140, width / 5));
        int x = margin + 2;
        layout.loadButton = { x, layout.fileBar.getY(), loadWidth, 36 }; x += loadWidth + 7;
        layout.playSourceButton = { x, layout.fileBar.getY(), playWidth, 36 }; x += playWidth + 7;
        layout.rangeButton = { x, layout.fileBar.getY(), rangeWidth, 36 }; x += rangeWidth + 10;
        const int qualityX = width - margin - qualityWidth - 2;
        const int analysisWidth = juce::jmin (146, juce::jmax (110, width / 8));
        layout.qualityBox = { qualityX, layout.fileBar.getY(), qualityWidth, 36 };
        layout.analysisLabel = { juce::jmax (x, qualityX - analysisWidth - 8),
                                 layout.fileBar.getY(), analysisWidth, 36 };
        layout.inputLabel = { x, layout.fileBar.getY(),
                              juce::jmax (30, layout.analysisLabel.getX() - x - 8), 36 };

        const int waveformY = layout.fileBar.getBottom() + 9;
        const int waveformHeight = juce::jlimit (40, 66, juce::roundToInt (height * 0.09f));
        layout.sourceWaveform = { margin + 2, waveformY, width - 2 * margin - 4, waveformHeight };

        const int stemTop = layout.sourceWaveform.getBottom() + 8;
        const int stemBottom = layout.controlsPanel.getY() - 8;
        const int stemGap = juce::jlimit (3, 5, juce::roundToInt (height * 0.007f));
        const int rowHeight = juce::jmax (17, (stemBottom - stemTop - 3 * stemGap) / 4);
        const int outWidth = 38, muteWidth = 48, soloWidth = 44, controlGap = 4;
        const int controlsWidth = outWidth + muteWidth + soloWidth + 2 * controlGap;
        for (int i = 0; i < 4; ++i)
        {
            auto row = juce::Rectangle<int> (margin + 2, stemTop + i * (rowHeight + stemGap),
                                             width - 2 * margin - 4, rowHeight);
            layout.stemRows[(size_t) i] = row;
            const int buttonsX = row.getRight() - controlsWidth - 6;
            layout.stemExportButtons[(size_t) i] = { buttonsX, row.getY() + 2, outWidth, juce::jmax (16, row.getHeight() - 4) };
            layout.stemMuteButtons[(size_t) i] = { buttonsX + outWidth + controlGap, row.getY() + 2, muteWidth, juce::jmax (16, row.getHeight() - 4) };
            layout.stemSoloButtons[(size_t) i] = { buttonsX + outWidth + controlGap + muteWidth + controlGap, row.getY() + 2, soloWidth, juce::jmax (16, row.getHeight() - 4) };
        }

        const auto controlPanel = layout.controlsPanel;
        const int buttonHeight = juce::jlimit (34, 44, controlPanel.getHeight() / 3);
        const int buttonY = controlPanel.getY() + 30;
        const int playStemsWidth = juce::jmin (150, juce::jmax (110, width / 7));
        const int separateWidth = juce::jmin (210, juce::jmax (150, width / 5));
        const int exportWidth = juce::jmin (190, juce::jmax (140, width / 6));
        layout.playStemsButton = { controlPanel.getX() + 18, buttonY, playStemsWidth, buttonHeight };
        layout.separateButton = { (width - separateWidth) / 2, buttonY, separateWidth, buttonHeight };
        layout.exportButton = { controlPanel.getRight() - exportWidth - 18, buttonY, exportWidth, buttonHeight };
        layout.statusLabel = { controlPanel.getX() + 18, controlPanel.getBottom() - 24,
                               controlPanel.getWidth() - 36, 17 };
        return layout;
    }

    juce::String sanitiseKeyForFilename (juce::String key)
    {
        key = key.replace (" ", "-");
        key = key.replace ("#", "sharp");
        key = key.replace ("b", "flat");
        return key.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_");
    }
}

MIRStemSplitterAudioProcessorEditor::MIRStemSplitterAudioProcessorEditor
    (MIRStemSplitterAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1120, 760);
    audioFormatManager.registerBasicFormats();
    audioThumbnail.addChangeListener (this);
    for (int i = 0; i < 4; ++i)
    {
        stemThumbnails[(size_t) i] = std::make_unique<juce::AudioThumbnail> (512, audioFormatManager, thumbnailCache);
        stemThumbnails[(size_t) i]->addChangeListener (this);

        stemExportButtons[(size_t) i].setButtonText ("OUT");
        stemExportButtons[(size_t) i].setClickingTogglesState (true);
        stemExportButtons[(size_t) i].setToggleState (true, juce::dontSendNotification);
        stemMuteButtons[(size_t) i].setButtonText ("MUTE");
        stemMuteButtons[(size_t) i].setClickingTogglesState (true);
        stemSoloButtons[(size_t) i].setButtonText ("SOLO");
        stemSoloButtons[(size_t) i].setClickingTogglesState (true);

        addAndMakeVisible (stemExportButtons[(size_t) i]);
        addAndMakeVisible (stemMuteButtons[(size_t) i]);
        addAndMakeVisible (stemSoloButtons[(size_t) i]);
        stemMuteButtons[(size_t) i].setEnabled (false);
        stemSoloButtons[(size_t) i].setEnabled (false);

        stemMuteButtons[(size_t) i].onClick = [this, i]
        {
            audioProcessor.setStemMuted (i, stemMuteButtons[(size_t) i].getToggleState());
        };
        stemSoloButtons[(size_t) i].onClick = [this, i]
        {
            audioProcessor.setStemSolo (i, stemSoloButtons[(size_t) i].getToggleState());
        };
    }

    logoImage = juce::ImageFileFormat::loadFrom (
        BinaryData::exodus_logo_png, (size_t) BinaryData::exodus_logo_pngSize);

    auto styleButton = [] (juce::TextButton& button, juce::Colour onColour = accent)
    {
        button.setColour (juce::TextButton::buttonColourId, surface);
        button.setColour (juce::TextButton::buttonOnColourId, onColour.withAlpha (0.75f));
        button.setColour (juce::TextButton::textColourOffId, white);
        button.setColour (juce::TextButton::textColourOnId, white);
    };
    styleButton (loadButton);
    styleButton (playSourceButton, accent);
    styleButton (rangeButton, accent);
    styleButton (playStemsButton, accent);
    styleButton (separateButton, accent);
    styleButton (exportButton);

    rangeButton.setClickingTogglesState (true);
    playStemsButton.setClickingTogglesState (true);
    playStemsButton.setEnabled (false);

    addAndMakeVisible (loadButton);
    addAndMakeVisible (playSourceButton);
    addAndMakeVisible (rangeButton);
    addAndMakeVisible (playStemsButton);
    addAndMakeVisible (separateButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (qualityBox);
    addAndMakeVisible (inputLabel);
    addAndMakeVisible (analysisLabel);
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
    inputLabel.setFont (juce::Font (13.0f));
    analysisLabel.setText ("BPM --  |  KEY --", juce::dontSendNotification);
    analysisLabel.setColour (juce::Label::textColourId, muted);
    analysisLabel.setFont (juce::Font (11.0f));
    statusLabel.setText ("READY  |  OFFLINE AI STEM SEPARATION", juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, muted);
    statusLabel.setFont (juce::Font (11.0f));

    loadButton.onClick = [this] { chooseAudio(); };
    playSourceButton.onClick = [this]
    {
        if (audioProcessor.isSourcePlaying())
        {
            audioProcessor.pauseSourcePreview();
            playSourceButton.setButtonText ("PLAY SOURCE");
        }
        else
        {
            playStemsButton.setToggleState (false, juce::dontSendNotification);
            audioProcessor.playSourcePreview();
            playSourceButton.setButtonText ("PAUSE SOURCE");
            startTimer (100);
        }
    };
    rangeButton.onClick = [this]
    {
        if (rangeButton.getToggleState())
        {
            statusLabel.setText ("RANGE MODE  |  DRAG ACROSS THE SOURCE WAVEFORM",
                                 juce::dontSendNotification);
        }
        else
        {
            rangeSelected = false;
            rangeStartSeconds = 0.0;
            rangeEndSeconds = 0.0;
            statusLabel.setText ("FULL TRACK SELECTED", juce::dontSendNotification);
            repaint();
        }
    };
    playStemsButton.onClick = [this]
    {
        if (playStemsButton.getToggleState())
        {
            playSourceButton.setButtonText ("PLAY SOURCE");
            audioProcessor.playStemPreviews();
            startTimer (100);
        }
        else
        {
            audioProcessor.stopAllPreviews();
        }
    };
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
    for (auto& thumbnail : stemThumbnails)
        if (thumbnail != nullptr)
            thumbnail->removeChangeListener (this);
    audioProcessor.stopAllPreviews();
    if (workerProcess.isRunning())
        workerProcess.kill();
    if (analysisProcess.isRunning())
        analysisProcess.kill();
}

juce::File MIRStemSplitterAudioProcessorEditor::findWorkerExecutable() const
{
    const auto programFiles = juce::SystemStats::getEnvironmentVariable (
        "ProgramW6432", "C:\\Program Files");
    const juce::File programFilesRoot (programFiles);
    const juce::File workerCandidates[]
    {
        programFilesRoot.getChildFile ("EXODUS").getChildFile ("Stem Splitter")
            .getChildFile ("Worker").getChildFile ("EXODUSStemWorker.exe"),
        // Existing MIR installs keep their previous application folder during an upgrade.
        programFilesRoot.getChildFile ("MIR").getChildFile ("Stem Splitter")
            .getChildFile ("Worker").getChildFile ("EXODUSStemWorker.exe"),
        // Backwards-compatible fallback for an older pre-rebrand package.
        programFilesRoot.getChildFile ("MIR").getChildFile ("Stem Splitter")
            .getChildFile ("Worker").getChildFile ("MIRStemWorker.exe")
    };
    for (const auto& candidate : workerCandidates)
        if (candidate.existsAsFile())
            return candidate;

    const auto hostWorkerFolder = juce::File::getSpecialLocation (juce::File::currentApplicationFile)
        .getParentDirectory().getChildFile ("Plugins").getChildFile ("Fruity")
        .getChildFile ("Generators").getChildFile ("Stem Splitter").getChildFile ("Worker");
    const auto newHostWorker = hostWorkerFolder.getChildFile ("EXODUSStemWorker.exe");
    if (newHostWorker.existsAsFile())
        return newHostWorker;
    return hostWorkerFolder.getChildFile ("MIRStemWorker.exe");
}

juce::String MIRStemSplitterAudioProcessorEditor::stemName (int index) const
{
    const juce::String names[] { "Vocals", "Drums", "Bass", "Other" };
    return juce::isPositiveAndBelow (index, 4) ? names[index] : "Stem";
}

juce::String MIRStemSplitterAudioProcessorEditor::stemOutputName (int index) const
{
    const auto bpmText = detectedBpm > 0.0 ? juce::String ((int) std::round (detectedBpm)) : "Unknown";
    const auto keyText = sanitiseKeyForFilename (detectedKey.isNotEmpty() ? detectedKey : "Unknown");
    return stemName (index) + "_" + keyText + "_" + bpmText + "BPM.wav";
}

bool MIRStemSplitterAudioProcessorEditor::allRequestedStemsExist() const
{
    for (int i = 0; i < 4; ++i)
        if (stemExportButtons[(size_t) i].getToggleState()
            && ! outputFolder.getChildFile (stemOutputName (i)).existsAsFile())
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
            if (! file.existsAsFile())
                return;

            if (analysisProcess.isRunning())
                analysisProcess.kill();
            analysisPending = false;
            audioProcessor.stopAllPreviews();
            selectedAudioFile = file;
            audioProcessor.loadSourcePreview (file);
            audioThumbnail.setSource (new juce::FileInputSource (file));
            rangeSelected = false;
            rangeStartSeconds = 0.0;
            rangeEndSeconds = 0.0;
            rangeButton.setToggleState (false, juce::dontSendNotification);
            playSourceButton.setButtonText ("PLAY SOURCE");
            playStemsButton.setToggleState (false, juce::dontSendNotification);
            inputLabel.setText (file.getFileName(), juce::dontSendNotification);
            detectedBpm = 0.0;
            detectedKey = "Analysing...";
            analysisLabel.setText ("ANALYSING BPM / KEY...", juce::dontSendNotification);

            analysisFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                .getChildFile ("EXODUS_TrackAnalysis").getChildFile (file.getFileNameWithoutExtension());
            analysisFolder.createDirectory();
            outputFolder = file.getParentDirectory().getChildFile (
                file.getFileNameWithoutExtension() + "_EXODUS_Stems");
            beginTrackAnalysis();

            for (int i = 0; i < 4; ++i)
            {
                audioProcessor.clearStemPreview (i);
                stemThumbnails[(size_t) i]->clear();
                stemMuteButtons[(size_t) i].setEnabled (false);
                stemSoloButtons[(size_t) i].setEnabled (false);
                stemMuteButtons[(size_t) i].setToggleState (false, juce::dontSendNotification);
                stemSoloButtons[(size_t) i].setToggleState (false, juce::dontSendNotification);
                stemExportButtons[(size_t) i].setToggleState (true, juce::dontSendNotification);
            }
            statusLabel.setText ("TRACK LOADED  |  ANALYSING BPM AND KEY", juce::dontSendNotification);
            repaint();
        });
}

void MIRStemSplitterAudioProcessorEditor::beginTrackAnalysis()
{
    const auto worker = findWorkerExecutable();
    if (! worker.existsAsFile())
    {
        analysisLabel.setText ("BPM --  |  KEY --", juce::dontSendNotification);
        statusLabel.setText ("AI WORKER NOT FOUND FOR TRACK ANALYSIS", juce::dontSendNotification);
        return;
    }

    juce::StringArray arguments;
    arguments.add (worker.getFullPathName());
    arguments.add ("--input"); arguments.add (selectedAudioFile.getFullPathName());
    arguments.add ("--output"); arguments.add (analysisFolder.getFullPathName());
    arguments.add ("--analyse-only");
    const auto analysisLog = analysisFolder.getChildFile ("EXODUS-analysis.log");
    arguments.add ("--log-file");
    arguments.add (analysisLog.getFullPathName());
    analysisOutput.clear();
    analysisPending = analysisProcess.start (arguments);
    if (! analysisPending)
        statusLabel.setText ("COULD NOT START BPM / KEY ANALYSIS", juce::dontSendNotification);
    else
        startTimer (150);
}

void MIRStemSplitterAudioProcessorEditor::finishTrackAnalysis()
{
    analysisPending = false;
    const auto analysisFile = analysisFolder.getChildFile ("MIR-analysis.json");
    if (! analysisFile.existsAsFile())
    {
        detectedKey = "Unknown";
        detectedBpm = 0.0;
        analysisLabel.setText ("BPM --  |  KEY UNKNOWN", juce::dontSendNotification);
        auto log = analysisFolder.getChildFile ("EXODUS-analysis.log");
        const auto detail = log.existsAsFile()
            ? log.loadFileAsString().trim().substring (
                juce::jmax (0, (int) log.loadFileAsString().length() - 120))
            : juce::String ("No analysis log was produced.");
        statusLabel.setText ("TRACK LOADED  |  ANALYSIS FAILED: " + detail.replaceCharacters ("\r\n", " "),
                             juce::dontSendNotification);
        return;
    }

    const auto parsed = juce::JSON::parse (analysisFile.loadFileAsString());
    if (parsed.isVoid())
    {
        detectedKey = "Unknown";
        detectedBpm = 0.0;
    }
    else
    {
        detectedBpm = parsed.getProperty ("bpm", 0).toString().getDoubleValue();
        detectedKey = parsed.getProperty ("key", "Unknown").toString();
    }

    analysisLabel.setText ("BPM " + (detectedBpm > 0.0 ? juce::String ((int) std::round (detectedBpm)) : "--")
                           + "  |  KEY " + detectedKey, juce::dontSendNotification);

    const auto bpmText = detectedBpm > 0.0 ? juce::String ((int) std::round (detectedBpm)) : "Unknown";
    const auto folderSuffix = "_" + sanitiseKeyForFilename (detectedKey) + "_" + bpmText + "BPM_EXODUS_Stems";
    outputFolder = selectedAudioFile.getParentDirectory().getChildFile (
        selectedAudioFile.getFileNameWithoutExtension() + folderSuffix);
    outputFolder.createDirectory();
    analysisFile.copyFileTo (outputFolder.getChildFile ("MIR-analysis.json"));

    statusLabel.setText ("READY TO SEPARATE  |  " + detectedKey + "  /  "
                         + bpmText + " BPM", juce::dontSendNotification);
}

void MIRStemSplitterAudioProcessorEditor::startSeparation()
{
    if (workerProcess.isRunning() || analysisPending)
    {
        statusLabel.setText ("PLEASE WAIT FOR TRACK ANALYSIS / SEPARATION TO FINISH",
                             juce::dontSendNotification);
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
        statusLabel.setText ("AI WORKER NOT INSTALLED  |  INSTALL THE EXODUS SETUP PACKAGE",
                             juce::dontSendNotification);
        return;
    }

    juce::StringArray selectedStems;
    for (int i = 0; i < 4; ++i)
        if (stemExportButtons[(size_t) i].getToggleState())
            selectedStems.add (stemName (i).toLowerCase());
    if (selectedStems.isEmpty())
    {
        statusLabel.setText ("SELECT AT LEAST ONE STEM USING THE OUT BUTTONS",
                             juce::dontSendNotification);
        return;
    }

    outputFolder.createDirectory();
    juce::StringArray arguments;
    arguments.add (worker.getFullPathName());
    arguments.add ("--input"); arguments.add (selectedAudioFile.getFullPathName());
    arguments.add ("--output"); arguments.add (outputFolder.getFullPathName());
    arguments.add ("--quality");
    arguments.add (qualityBox.getSelectedId() == 1 ? "fast"
                 : qualityBox.getSelectedId() == 3 ? "maximum" : "balanced");
    arguments.add ("--stems"); arguments.add (selectedStems.joinIntoString (","));
    arguments.add ("--start"); arguments.add (juce::String (rangeSelected ? rangeStartSeconds : 0.0, 3));
    if (rangeSelected)
    {
        arguments.add ("--end");
        arguments.add (juce::String (rangeEndSeconds, 3));
    }
    if (detectedBpm > 0.0)
    {
        arguments.add ("--bpm"); arguments.add (juce::String (detectedBpm, 2));
    }
    if (detectedKey.isNotEmpty() && detectedKey != "Analysing...")
    {
        arguments.add ("--key"); arguments.add (detectedKey);
    }

    const auto workerLog = outputFolder.getChildFile ("EXODUS-worker.log");
    arguments.add ("--log-file");
    arguments.add (workerLog.getFullPathName());
    workerOutput.clear();
    separationPending = workerProcess.start (arguments);
    if (! separationPending)
    {
        statusLabel.setText ("COULD NOT START THE MIR AI WORKER", juce::dontSendNotification);
        return;
    }

    audioProcessor.stopAllPreviews();
    playSourceButton.setButtonText ("PLAY SOURCE");
    playStemsButton.setToggleState (false, juce::dontSendNotification);

    // Release old preview readers before the worker replaces WAV files. On
    // Windows an open reader can prevent the worker from replacing its output.
    for (int i = 0; i < 4; ++i)
    {
        audioProcessor.clearStemPreview (i);
        if (stemThumbnails[(size_t) i] != nullptr)
            stemThumbnails[(size_t) i]->clear();
        stemMuteButtons[(size_t) i].setEnabled (false);
        stemSoloButtons[(size_t) i].setEnabled (false);
    }
    playStemsButton.setEnabled (false);

    // Keep FL Studio's preview transports and UI controls idle while the
    // external AI process is using system resources.
    loadButton.setEnabled (false);
    separateButton.setEnabled (false);
    playSourceButton.setEnabled (false);
    rangeButton.setEnabled (false);
    qualityBox.setEnabled (false);
    for (auto& button : stemExportButtons)
        button.setEnabled (false);

    statusLabel.setText (rangeSelected
        ? "PROCESSING SELECTED SECTION  |  AI STEM SEPARATION RUNNING"
        : "PROCESSING FULL TRACK  |  AI STEM SEPARATION RUNNING",
        juce::dontSendNotification);
    startTimer (150);
}

void MIRStemSplitterAudioProcessorEditor::loadSeparatedStems()
{
    bool anyLoaded = false;
    for (int i = 0; i < 4; ++i)
        audioProcessor.clearStemPreview (i);

    for (int i = 0; i < 4; ++i)
    {
        const auto stemFile = outputFolder.getChildFile (stemOutputName (i));
        if (stemFile.existsAsFile() && audioProcessor.loadStemPreview (i, stemFile))
        {
            stemThumbnails[(size_t) i]->setSource (new juce::FileInputSource (stemFile));
            stemMuteButtons[(size_t) i].setToggleState (false, juce::dontSendNotification);
            stemSoloButtons[(size_t) i].setToggleState (false, juce::dontSendNotification);
            stemMuteButtons[(size_t) i].setEnabled (true);
            stemSoloButtons[(size_t) i].setEnabled (true);
            anyLoaded = true;
        }
        else
        {
            stemThumbnails[(size_t) i]->clear();
            stemMuteButtons[(size_t) i].setEnabled (false);
            stemSoloButtons[(size_t) i].setEnabled (false);
        }
    }
    playStemsButton.setEnabled (anyLoaded);
    repaint();
}

void MIRStemSplitterAudioProcessorEditor::timerCallback()
{
    if (analysisPending && ! analysisProcess.isRunning())
        finishTrackAnalysis();

    if (separationPending)
    {
        if (! workerProcess.isRunning())
        {
            separationPending = false;
            loadButton.setEnabled (true);
            separateButton.setEnabled (true);
            playSourceButton.setEnabled (true);
            rangeButton.setEnabled (true);
            qualityBox.setEnabled (true);
            for (auto& button : stemExportButtons)
                button.setEnabled (true);

            if (workerProcess.getExitCode() == 0 && allRequestedStemsExist())
            {
                loadSeparatedStems();
                statusLabel.setText ("SEPARATION COMPLETE  |  STEMS LOADED — BPM "
                                     + juce::String ((int) std::round (detectedBpm))
                                     + "  /  " + detectedKey, juce::dontSendNotification);
            }
            else
            {
                auto error = outputFolder.getChildFile ("MIR-separation-error.txt");
                auto log = outputFolder.getChildFile ("EXODUS-worker.log");
                auto message = error.existsAsFile()
                    ? error.loadFileAsString().substring (0, 180)
                    : log.existsAsFile()
                        ? log.loadFileAsString().trim().substring (juce::jmax (0, log.loadFileAsString().length() - 180))
                        : "Worker stopped unexpectedly. Exit code "
                            + juce::String ((int) workerProcess.getExitCode());
                playStemsButton.setEnabled (false);
                statusLabel.setText ("SEPARATION FAILED  |  " + message.replaceCharacters ("\r\n", "  "),
                                     juce::dontSendNotification);
            }
        }
    }

    if (! analysisPending && ! separationPending
        && ! audioProcessor.isSourcePlaying() && ! audioProcessor.isStemPreviewPlaying())
        stopTimer();

    if (audioProcessor.isSourcePlaying())
        playSourceButton.setButtonText ("PAUSE SOURCE");
    else if (playSourceButton.getButtonText() == "PAUSE SOURCE")
        playSourceButton.setButtonText ("PLAY SOURCE");

    if (playStemsButton.getToggleState() && ! audioProcessor.isStemPreviewPlaying())
        playStemsButton.setToggleState (false, juce::dontSendNotification);

    repaint (makeEditorLayout (getLocalBounds()).sourceWaveform);
}

void MIRStemSplitterAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaint();
}

double MIRStemSplitterAudioProcessorEditor::sourceTimeAtX (int x) const
{
    const auto layout = makeEditorLayout (getLocalBounds());
    auto sourceArea = layout.sourceWaveform.reduced (12, 7).withTrimmedLeft (82);
    const auto length = audioThumbnail.getTotalLength();
    if (length <= 0.0 || sourceArea.getWidth() <= 0)
        return 0.0;
    const auto proportion = juce::jlimit (0.0, 1.0,
        (double) (x - sourceArea.getX()) / (double) sourceArea.getWidth());
    return proportion * length;
}

void MIRStemSplitterAudioProcessorEditor::updateRangeFromMouse (int x)
{
    const auto time = sourceTimeAtX (x);
    const auto originTime = sourceTimeAtX (rangeDragOrigin.x);
    rangeStartSeconds = juce::jmin (originTime, time);
    rangeEndSeconds = juce::jmax (originTime, time);
    rangeSelected = (rangeEndSeconds - rangeStartSeconds) >= 0.5;
    repaint();
}

void MIRStemSplitterAudioProcessorEditor::mouseDown (const juce::MouseEvent& event)
{
    const auto layout = makeEditorLayout (getLocalBounds());
    if (! layout.sourceWaveform.contains (event.getPosition()))
        return;

    rangeDragOrigin = event.getPosition();
    rangeDragActive = rangeButton.getToggleState() && event.mods.isLeftButtonDown();
    if (rangeDragActive)
    {
        rangeStartSeconds = sourceTimeAtX (event.x);
        rangeEndSeconds = rangeStartSeconds;
        rangeSelected = false;
    }
    else
    {
        audioProcessor.setSourcePosition (sourceTimeAtX (event.x));
    }
}

void MIRStemSplitterAudioProcessorEditor::mouseDrag (const juce::MouseEvent& event)
{
    if (rangeDragActive)
    {
        updateRangeFromMouse (event.x);
        return;
    }
    const auto layout = makeEditorLayout (getLocalBounds());
    if (layout.sourceWaveform.contains (event.getPosition()) && ! rangeButton.getToggleState())
        audioProcessor.setSourcePosition (sourceTimeAtX (event.x));
}

void MIRStemSplitterAudioProcessorEditor::mouseUp (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);
    if (rangeDragActive)
    {
        rangeDragActive = false;
        if (rangeSelected)
            statusLabel.setText ("SELECTED RANGE  |  " + juce::String (rangeStartSeconds, 2)
                                 + "s – " + juce::String (rangeEndSeconds, 2) + "s",
                                 juce::dontSendNotification);
        else
        {
            rangeSelected = false;
            statusLabel.setText ("RANGE TOO SHORT  |  DRAG A LONGER SECTION",
                                 juce::dontSendNotification);
        }
        repaint();
    }
}

void MIRStemSplitterAudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent& event)
{
    const auto layout = makeEditorLayout (getLocalBounds());
    if (layout.sourceWaveform.contains (event.getPosition()))
    {
        rangeSelected = false;
        rangeStartSeconds = 0.0;
        rangeEndSeconds = 0.0;
        rangeButton.setToggleState (false, juce::dontSendNotification);
        statusLabel.setText ("FULL TRACK SELECTED", juce::dontSendNotification);
        repaint();
    }
}

void MIRStemSplitterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto layout = makeEditorLayout (getLocalBounds());

    // The real MIR SVG remains centred in the top header, without a badge or frame.
    g.setColour (bg);
    g.fillRect (layout.header);
    g.setColour (border);
    g.drawHorizontalLine (layout.header.getBottom() - 1, 18.0f, (float) getWidth() - 18.0f);
    if (logoImage.isValid())
    {
        const auto logoArea = juce::Rectangle<int> (getWidth() / 2 - 152,
                                                     layout.header.getY() + 8,
                                                     304, layout.header.getHeight() - 16);
        g.drawImageWithin (logoImage, logoArea,
            juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
    }
    g.setColour (accent);
    g.setFont (juce::Font ("Georgia", 10.5f, juce::Font::bold));
    g.drawText ("EXODUS  /  STEM SPLITTER", 20, 7, 250, 18, juce::Justification::left);
    g.drawText ("VST3  /  FOUR STEMS", getWidth() - 236, 7, 216, 18, juce::Justification::right);

    // Source waveform: the file's actual audio thumbnail, with an editable range and playhead.
    g.setColour (panel);
    g.fillRoundedRectangle (layout.sourceWaveform.toFloat(), 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (layout.sourceWaveform.toFloat(), 5.0f, 1.0f);
    auto sourceArea = layout.sourceWaveform.reduced (12, 6);
    auto sourceLabel = sourceArea.removeFromLeft (82);
    g.setColour (white);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("SOURCE", sourceLabel.removeFromTop (20), juce::Justification::centredLeft);
    sourceLabel.removeFromTop (2);
    g.setColour (muted);
    g.setFont (juce::Font (10.0f));
    g.drawText ("0:00", sourceLabel, juce::Justification::centredLeft);

    if (audioThumbnail.getNumChannels() > 0 && audioThumbnail.getTotalLength() > 0.0)
    {
        if (rangeSelected)
        {
            const auto total = audioThumbnail.getTotalLength();
            const auto x1 = sourceArea.getX() + (float) (rangeStartSeconds / total) * sourceArea.getWidth();
            const auto x2 = sourceArea.getX() + (float) (rangeEndSeconds / total) * sourceArea.getWidth();
            g.setColour (accent.withAlpha (0.20f));
            g.fillRect (juce::Rectangle<float> (x1, (float) layout.sourceWaveform.getY() + 2.0f,
                                                 juce::jmax (1.0f, x2 - x1),
                                                 (float) layout.sourceWaveform.getHeight() - 4.0f));
            g.setColour (accent);
            g.drawVerticalLine ((int) x1, (float) layout.sourceWaveform.getY() + 3.0f,
                                (float) layout.sourceWaveform.getBottom() - 3.0f);
            g.drawVerticalLine ((int) x2, (float) layout.sourceWaveform.getY() + 3.0f,
                                (float) layout.sourceWaveform.getBottom() - 3.0f);
        }

        g.setColour (white);
        audioThumbnail.drawChannels (g, sourceArea, 0.0, audioThumbnail.getTotalLength(), 0.88f);
        const auto position = audioProcessor.getSourcePosition();
        const auto x = sourceArea.getX() + (float) (position / audioThumbnail.getTotalLength()) * sourceArea.getWidth();
        g.setColour (accent);
        g.drawVerticalLine ((int) x, (float) layout.sourceWaveform.getY() + 3.0f,
                            (float) layout.sourceWaveform.getBottom() - 3.0f);
    }
    else
    {
        g.setColour (muted);
        g.setFont (juce::Font (10.5f));
        g.drawText ("LOAD AUDIO TO DISPLAY WAVEFORM  |  CLICK TO SEEK  |  SELECT RANGE THEN DRAG",
                    sourceArea, juce::Justification::centredLeft);
    }

    // Controls panel is isolated below the four lanes and never overlays them.
    g.setColour (panel);
    g.fillRoundedRectangle (layout.controlsPanel.toFloat(), 8.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (layout.controlsPanel.toFloat(), 8.0f, 1.2f);
    g.setColour (white);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("EXODUS STEM SEPARATION", layout.controlsPanel.getX() + 18,
                layout.controlsPanel.getY() + 7, 260, 18, juce::Justification::left);
    g.setColour (muted);
    g.setFont (juce::Font (10.5f));
    g.drawText ("OUT = EXPORT   |   MUTE / SOLO = STEM AUDITION",
                layout.controlsPanel.getX() + 18, layout.controlsPanel.getY() + 22,
                320, 16, juce::Justification::left);

    const juce::String names[] { "VOCALS", "DRUMS", "BASS", "OTHER" };
    for (int i = 0; i < 4; ++i)
    {
        const auto row = layout.stemRows[(size_t) i];
        g.setColour (panel);
        g.fillRoundedRectangle (row.toFloat(), 5.0f);
        g.setColour (trackColours[i]);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) row.getX(), (float) row.getY(),
                                                        4.0f, (float) row.getHeight()), 2.0f);
        g.setFont (juce::Font (juce::jlimit (10.0f, 15.0f, row.getHeight() * 0.29f),
                               juce::Font::bold));
        g.drawText (names[i], row.getX() + 14, row.getY(), 102, row.getHeight(),
                    juce::Justification::centredLeft);

        auto waveformArea = row.reduced (2, 5).withTrimmedLeft (120).withTrimmedRight (146);
        if (stemThumbnails[(size_t) i] != nullptr
            && stemThumbnails[(size_t) i]->getNumChannels() > 0)
        {
            g.setColour (trackColours[i]);
            stemThumbnails[(size_t) i]->drawChannels (g, waveformArea,
                0.0, stemThumbnails[(size_t) i]->getTotalLength(), 0.9f);
        }
        else
        {
            drawWave (g, waveformArea.toFloat(), trackColours[i], i + 1);
        }
    }
}

void MIRStemSplitterAudioProcessorEditor::resized()
{
    const auto layout = makeEditorLayout (getLocalBounds());
    loadButton.setBounds (layout.loadButton);
    playSourceButton.setBounds (layout.playSourceButton);
    rangeButton.setBounds (layout.rangeButton);
    inputLabel.setBounds (layout.inputLabel);
    analysisLabel.setBounds (layout.analysisLabel);
    qualityBox.setBounds (layout.qualityBox);
    playStemsButton.setBounds (layout.playStemsButton);
    separateButton.setBounds (layout.separateButton);
    exportButton.setBounds (layout.exportButton);
    statusLabel.setBounds (layout.statusLabel);
    for (int i = 0; i < 4; ++i)
    {
        stemExportButtons[(size_t) i].setBounds (layout.stemExportButtons[(size_t) i]);
        stemMuteButtons[(size_t) i].setBounds (layout.stemMuteButtons[(size_t) i]);
        stemSoloButtons[(size_t) i].setBounds (layout.stemSoloButtons[(size_t) i]);
    }
}
