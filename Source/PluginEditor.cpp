#include "PluginProcessor.h"
#include "PluginEditor.h"

MultiGridAudioProcessorEditor::MultiGridAudioProcessorEditor(MultiGridAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1120, 740);

    auto lime = juce::Colour(0xff9be024);
    getLookAndFeel().setColour(juce::Slider::rotarySliderFillColourId, lime);
    getLookAndFeel().setColour(juce::Slider::thumbColourId, lime);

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
    swingSlider.setTextValueSuffix(" Shf");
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
        sceneBtns[s].setButtonText(juce::String::charToString('A' + s));
        sceneBtns[s].onClick = [this, s] {
            audioProcessor.loadScene(s);
            syncUiFromTrack();
            repaint();
        };
        addAndMakeVisible(sceneBtns[s]);
    }

    addAndMakeVisible(saveSceneBtn);
    saveSceneBtn.onClick = [this] { audioProcessor.saveScene(audioProcessor.activeScene); };

    // Track Bar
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

    addAndMakeVisible(transposeToggle);
    transposeToggle.onClick = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].transposeEnable = transposeToggle.getToggleState();
    };

    // Rotary Knobs setup
    juce::Slider* knobs[8] = { &velKnob, &lenKnob, &shiftKnob, &probKnob, &repKnob, &intvKnob, &curveKnob, &gainKnob };
    const char* kNames[8] = { "Velocity", "Length", "Shift", "Prob", "Reps", "Interval", "Curve", "Gain" };
    for (int k = 0; k < 8; ++k) {
        knobs[k]->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knobs[k]->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(knobs[k]);

        knobLabels[k].setText(kNames[k], juce::dontSendNotification);
        knobLabels[k].setJustificationType(juce::Justification::centred);
        knobLabels[k].setFont(11.0f);
        addAndMakeVisible(knobLabels[k]);
    }

    velKnob.setRange(1, 127, 1);
    velKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].velocity = (int)velKnob.getValue();
        repaint();
    };
    lenKnob.setRange(0.1, 4.0, 0.05);
    lenKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].length = (float)lenKnob.getValue();
        repaint();
    };
    shiftKnob.setRange(-0.5, 0.5, 0.01);
    shiftKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].shift = (float)shiftKnob.getValue();
        repaint();
    };
    probKnob.setRange(0, 100, 1);
    probKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].probability = (int)probKnob.getValue();
        repaint();
    };
    repKnob.setRange(1, 8, 1);
    repKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].repeats = (int)repKnob.getValue();
        repaint();
    };
    intvKnob.setRange(0.05, 1.0, 0.01);
    intvKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].repInterval = (float)intvKnob.getValue();
        repaint();
    };
    curveKnob.setRange(-1.0, 1.0, 0.05);
    curveKnob.onValueChange = [this] {
        auto& trk = audioProcessor.tracks[audioProcessor.selectedTrack];
        for (int i = 0; i < trk.numSteps; ++i) trk.steps[i].repCurve = (float)curveKnob.getValue();
        repaint();
    };
    gainKnob.setRange(-64, 64, 1);
    gainKnob.onValueChange = [this] {
        audioProcessor.tracks[audioProcessor.selectedTrack].velOffset = (int)gainKnob.getValue();
    };

    // Graph Selectors
    const char* gNames[7] = {"Velocity", "Length", "Shift", "Prob", "Repeats", "Interval", "Curve"};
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
    transposeToggle.setToggleState(trk.transposeEnable, juce::dontSendNotification);
    gainKnob.setValue(trk.velOffset, juce::dontSendNotification);
}

void MultiGridAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(8);

    // Top bar
    auto topBar = area.removeFromTop(32);
    playBtn.setBounds(topBar.removeFromLeft(52));
    topBar.removeFromLeft(4);
    liveRecBtn.setBounds(topBar.removeFromLeft(46));
    topBar.removeFromLeft(4);
    dragMidiBtn.setBounds(topBar.removeFromLeft(85));
    topBar.removeFromLeft(6);
    for (int s = 0; s < NUM_SCENES; ++s) {
        sceneBtns[s].setBounds(topBar.removeFromLeft(28));
        topBar.removeFromLeft(2);
    }
    saveSceneBtn.setBounds(topBar.removeFromLeft(50));
    topBar.removeFromLeft(8);
    swingSlider.setBounds(topBar.removeFromLeft(110));
    topBar.removeFromLeft(6);
    rootBox.setBounds(topBar.removeFromLeft(58));
    topBar.removeFromLeft(4);
    scaleBox.setBounds(topBar.removeFromLeft(105));
