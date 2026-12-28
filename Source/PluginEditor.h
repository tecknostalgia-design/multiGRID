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

    MultiGridAudioProcessor& audioProcessor;

    // Top bar controls
    juce::TextButton playBtn{ "PLAY" };
    juce::TextButton liveRecBtn{ "REC" };
    juce::TextButton dragMidiBtn{ "DRAG MIDI" };
    juce::Slider swingSlider;
    juce::ComboBox rootBox, scaleBox;
    juce::Slider transposeSlider;
    juce::TextButton sceneBtns[NUM_SCENES];
    juce::TextButton saveSceneBtn{ "SAVE SCENE" };

    // Selected track controls
    juce::Slider noteSlider, stepsSlider, euclidPulsesSlider, euclidRotSlider;
    juce::Slider velOffsetSlider, shiftMsSlider;
    juce::ComboBox divBox, dirBox;
    juce::ToggleButton transposeToggle{ "Key Lock" };

    // Graph selector buttons & randomizer
    juce::TextButton graphBtns[7];
    juce::TextButton randGraphBtn{ "RAND GRAPH" };

    // Layout areas
    juce::Rectangle<int> gridArea;
    juce::Rectangle<int> graphArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MultiGridAudioProcessorEditor)
};
