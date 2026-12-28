#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class MultiGridAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer,
                                      public juce::DragAndDropContainer {
public:
    explicit MultiGridAudioProcessorEditor(MultiGridAudioProcessor&);
    ~MultiGridAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void syncUiFromTrack();
    void handleGridInteraction(const juce::MouseEvent& e, bool isClick);
    void handleGraphInteraction(const juce::MouseEvent& e);
    void handlePadInteraction(const juce::MouseEvent& e);

    MultiGridAudioProcessor& audioProcessor;

    // Top bar
    juce::TextButton playBtn{ "PLAY" };
    juce::TextButton liveRecBtn{ "REC" };
    juce::TextButton dragMidiBtn{ "Export MIDI" };
    juce::Slider swingSlider;
    juce::ComboBox rootBox, scaleBox;
    juce::Slider transposeSlider;
    juce::TextButton sceneBtns[NUM_SCENES];
    juce::TextButton saveSceneBtn{ "SAVE" };

    // Track bar
    juce::Slider noteSlider, stepsSlider, euclidPulsesSlider, euclidRotSlider;
    juce::ComboBox divBox, dirBox;
    juce::ToggleButton transposeToggle{ "Key Lock" };

    // Rotary Knobs (stile omniGRID)
    juce::Slider velKnob, lenKnob, shiftKnob, probKnob, repKnob, intvKnob, curveKnob, gainKnob;
    juce::Label knobLabels[8];

    // Graph selector & randomizer
    juce::TextButton graphBtns[7];
    juce::TextButton randGraphBtn{ "RAND" };

    // Layout areas
    juce::Rectangle<int> gridArea;
    juce::Rectangle<int> padsArea;
    juce::Rectangle<int> graphArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MultiGridAudioProcessorEditor)
};
