#include "PluginProcessor.h"
#include "PluginEditor.h"

MultiGridAudioProcessorEditor::MultiGridAudioProcessorEditor(MultiGridAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1080, 720);

    // Top Bar
    addAndMakeVisible(playBtn);
    playBtn.setClickingTogglesState(true);
    playBtn.onClick = [this] { audioProcessor.internalPlay = playBtn.getToggleState(); };

    addAndMakeVisible(liveRecBtn);
    liveRecBtn.setClickingTogglesState(true);
    liveRecBtn.onClick = [this] { audioProcessor.liveRecordEnabled = liveRecBtn.getToggleState(); };

    addAndMakeVisible(dragMidiBtn);
    dragMidiBtn.onClick = [this] {
        auto file = audioProcessor.exportMidiToTempFile();
        if (file.existsAsFile())
            performExternalDragDropOfFiles({ file.getFullPathName() }, false);
    };

    addAndMakeVisible(swingSlider);
    swingSlider.setRange(0.0, 0.75, 0.01);
    swingSlider.setTextValueSuffix(" Swg");
    swingSlider.onValueChange = [this] { audioProcessor.swingAmount = (float)swingSlider.getValue(); };

    const char* noteNames[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    for (int i = 0; i < 12; ++i) rootBox.addItem(noteNames[i], i + 1);
    rootBox.setSelectedId(1);
    rootBox.onChange = [this] { audioProcessor.rootNote = rootBox.getSelectedId() - 1; };
    addAndMakeVisible(rootBox);

    const char* scaleNames[11] = {
        "Chromatic", "Major", "Minor", "Dorian", "Phrygian",
        "Lydian", "Mixolydian", "Locrian", "Pent Maj", "Pent Min", "Harm Min"
    };
    for (int i = 0; i < 11; ++i) scaleBox.addItem(scaleNames[i], i + 1);
    scaleBox.setSelectedId(1);
    scaleBox.onChange = [this] { audioProcessor.scaleIdx = scaleBox.getSelectedId() - 1; };
    addAndMakeVisible(scaleBox);

    addAndMakeVisible(transposeSlider);
    transposeSlider.setRange(-24, 24, 1);
    transposeSlider.setTextValueSuffix(" st");
    transposeSlider.onValueChange = [this] { audioProcessor.globalTranspose = (int)transposeSlider.getValue(); };

    for (int s = 0; s < NUM_SCENES; ++s) {
        sceneBtns[s].setButtonText("S" + juce::String(s + 1));
        sceneBtns[s].onClick = [this, s] {
            audioProcessor.loadScene(s);
            syncUiFromTrack();
            repaint();
        };
        addAndMakeVisible(sceneBtns[s]);
    }

    addAndMakeVisible(saveSceneBtn);
    saveSceneBtn.onClick = [this] { audioProcessor.saveScene(audioProcessor.activeScene); };

    // Track Controls
    addAndMakeVisible(noteSlider);
    noteSlider.setRange(0, 127, 1);
    noteSlider.setTextValueSuffix(" Note");
    noteSlider.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].baseNote = (int)noteSlider.getValue();
    };

    addAndMakeVisible(stepsSlider);
    stepsSlider.setRange(1, MAX_STEPS, 1);
    stepsSlider.setTextValueSuffix(" Stp");
    stepsSlider.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        trk.numSteps = (int)stepsSlider.getValue();
        euclidPulsesSlider.setRange(0, trk.numSteps, 1);
        repaint();
    };

    addAndMakeVisible(euclidPulsesSlider);
    euclidPulsesSlider.setRange(0, 16, 1);
    euclidPulsesSlider.setTextValueSuffix(" Pul");
    euclidPulsesSlider.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].euclidPulses = (int)euclidPulsesSlider.getValue();
        audioProcessor.updateEuclidean(audioProcessor.selectedTrack);
        repaint();
    };

    addAndMakeVisible(euclidRotSlider);
    euclidRotSlider.setRange(0, MAX_STEPS - 1, 1);
    euclidRotSlider.setTextValueSuffix(" Rot");
    euclidRotSlider.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].euclidRotate = (int)euclidRotSlider.getValue();
        audioProcessor.updateEuclidean(audioProcessor.selectedTrack);
        repaint();
    };

    divBox.addItemList({"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T"}, 1);
    divBox.setSelectedId(3);
    divBox.onChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].divisionIdx = divBox.getSelectedId() - 1;
    };
    addAndMakeVisible(divBox);

    dirBox.addItemList({"Forward", "Backward", "PingPong", "Random"}, 1);
    dirBox.setSelectedId(1);
    dirBox.onChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].direction = (Direction)(dirBox.getSelectedId() - 1);
    };
    addAndMakeVisible(dirBox);

    addAndMakeVisible(velOffsetSlider);
    velOffsetSlider.setRange(-64, 64, 1);
    velOffsetSlider.setTextValueSuffix(" Vel");
    velOffsetSlider.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].velOffset = (int)velOffsetSlider.getValue();
    };

    addAndMakeVisible(shiftMsSlider);
    shiftMsSlider.setRange(-64.0, 64.0, 0.5);
    shiftMsSlider.setTextValueSuffix(" ms");
    shiftMsSlider.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].trackShiftMs = (float)shiftMsSlider.getValue();
    };

    addAndMakeVisible(transposeToggle);
    transposeToggle.onClick = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].transposeEnable = transposeToggle.getToggleState();
    };

    // Graph Selectors
    const char* gNames[7] = {"VEL", "LEN", "SHIFT", "PROB", "REP", "INTV", "CURVE"};
    for (int g = 0; g < 7; ++g) {
        graphBtns[g].setButtonText(gNames[g]);
        graphBtns[g].onClick = [this, g] {
            audioProcessor.selectedGraph = (GraphParam)g;
            repaint();
        };
        addAndMakeVisible(graphBtns[g]);
    }

    addAndMakeVisible(randGraphBtn);
    randGraphBtn.onClick = [this] {
        audioProcessor.randomizeGraph(audioProcessor.selectedTrack, audioProcessor.selectedGraph);
        repaint();
    };

    syncUiFromTrack();
    startTimerHz(30);
}

MultiGridAudioProcessorEditor::~MultiGridAudioProcessorEditor() {
    stopTimer();
}

void MultiGridAudioProcessorEditor::syncUiFromTrack() {
    const auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
    noteSlider.setValue(trk.baseNote, juce::dontSendNotification);
    stepsSlider.setValue(trk.numSteps, juce::dontSendNotification);
    euclidPulsesSlider.setRange(0, trk.numSteps, 1);
    euclidPulsesSlider.setValue(trk.euclidPulses, juce::dontSendNotification);
    euclidRotSlider.setValue(trk.euclidRotate, juce::dontSendNotification);
    divBox.setSelectedId(trk.divisionIdx + 1, juce::dontSendNotification);
    dirBox.setSelectedId((int)trk.direction + 1, juce::dontSendNotification);
    velOffsetSlider.setValue(trk.velOffset, juce::dontSendNotification);
    shiftMsSlider.setValue(trk.trackShiftMs, juce::dontSendNotification);
    transposeToggle.setToggleState(trk.transposeEnable, juce::dontSendNotification);
}

void MultiGridAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(8);

    // Top bar
    auto topBar = area.removeFromTop(34);
    playBtn.setBounds(topBar.removeFromLeft(55));
    topBar.removeFromLeft(4);
    liveRecBtn.setBounds(topBar.removeFromLeft(50));
    topBar.removeFromLeft(4);
    dragMidiBtn.setBounds(topBar.removeFromLeft(85));
    topBar.removeFromLeft(8);
    swingSlider.setBounds(topBar.removeFromLeft(110));
    topBar.removeFromLeft(6);
    rootBox.setBounds(topBar.removeFromLeft(60));
    topBar.removeFromLeft(4);
    scaleBox.setBounds(topBar.removeFromLeft(110));
    topBar.removeFromLeft(6);
    transposeSlider.setBounds(topBar.removeFromLeft(105));
    topBar.removeFromLeft(8);
    for (int s = 0; s < NUM_SCENES; ++s) {
        sceneBtns[s].setBounds(topBar.removeFromLeft(34));
        topBar.removeFromLeft(2);
    }
    saveSceneBtn.setBounds(topBar.removeFromLeft(90));

    area.removeFromTop(6);

    // Track bar
    auto trkBar = area.removeFromTop(32);
    noteSlider.setBounds(trkBar.removeFromLeft(115));
    trkBar.removeFromLeft(4);
    stepsSlider.setBounds(trkBar.removeFromLeft(115));
    trkBar.removeFromLeft(4);
    euclidPulsesSlider.setBounds(trkBar.removeFromLeft(115));
    trkBar.removeFromLeft(4);
    euclidRotSlider.setBounds(trkBar.removeFromLeft(115));
    trkBar.removeFromLeft(6);
    divBox.setBounds(trkBar.removeFromLeft(75));
    trkBar.removeFromLeft(4);
    dirBox.setBounds(trkBar.removeFromLeft(95));
    trkBar.removeFromLeft(4);
    velOffsetSlider.setBounds(trkBar.removeFromLeft(110));
    trkBar.removeFromLeft(4);
    shiftMsSlider.setBounds(trkBar.removeFromLeft(110));
    trkBar.removeFromLeft(6);
    transposeToggle.setBounds(trkBar.removeFromLeft(95));

    area.removeFromTop(8);

    // Bottom graph area
    auto bottomSection = area.removeFromBottom(175);
    auto graphHeader = bottomSection.removeFromTop(28);
    for (int g = 0; g < 7; ++g) {
        graphBtns[g].setBounds(graphHeader.removeFromLeft(72));
        graphHeader.removeFromLeft(4);
    }
    randGraphBtn.setBounds(graphHeader.removeFromRight(110));
    bottomSection.removeFromTop(4);
    graphArea = bottomSection;

    area.removeFromBottom(8);
    gridArea = area;
}

void MultiGridAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff14161a));

    // Draw 16 Tracks Grid
    int rowH = gridArea.getHeight() / NUM_TRACKS;
    int leftMargin = 110;
    int stepsW = gridArea.getWidth() - leftMargin;

    for (int t = 0; t < NUM_TRACKS; ++t) {
        const auto& trk = audioProcessor.tracks[t];
        int y = gridArea.getY() + t * rowH;

        // Track header
        juce::Rectangle<int> hdr(gridArea.getX(), y, leftMargin - 4, rowH - 2);
        g.setColour(t == audioProcessor.selectedTrack ? juce::Colour(0xff2d5af0) : juce::Colour(0xff22262e));
        g.fillRoundedRectangle(hdr.toFloat(), 3.0f);

        g.setColour(juce::Colours::white);
        g.setFont(12.0f);
        g.drawText("T" + juce::String(t + 1) + " (" + juce::MidiMessage::getMidiNoteName(trk.baseNote, true, true, 3) + ")",
