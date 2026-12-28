#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <random>

static constexpr int NUM_TRACKS = 16;
static constexpr int MAX_STEPS = 64;
static constexpr int NUM_SCENES = 8;

enum class Direction { Forward = 0, Backward, PingPong, Random };
enum class GraphParam { Velocity = 0, Length, Shift, Probability, Repeats, RepInterval, RepCurve };

struct StepData {
    bool active = false;
    int velocity = 100;       // 1..127
    float length = 0.8f;      // 0.1..4.0 (10%..400%)
    float shift = 0.0f;       // -0.5..+0.5 step
    int probability = 100;    // 0..100%
    int repeats = 1;          // 1..8
    float repInterval = 0.25f;// frazione step
    float repCurve = 0.0f;    // -1.0 (accel) .. +1.0 (decel)
};

struct TrackData {
    int baseNote = 36;        // MIDI note (C1 default)
    int midiChannel = 1;
    int numSteps = 16;        // 1..64
    int divisionIdx = 2;      // 0:1/4, 1:1/8, 2:1/16, 3:1/32, 4:1/8T, 5:1/16T
    Direction direction = Direction::Forward;
    bool mute = false;
    bool solo = false;
    bool transposeEnable = true;
    int velOffset = 0;        // -64..+64
    float trackShiftMs = 0.0f;// -64..+64 ms
    int euclidPulses = 0;     // 0..numSteps
    int euclidRotate = 0;     // 0..numSteps-1
    std::array<StepData, MAX_STEPS> steps;

    // Runtime state
    int currentStep = 0;
    int pingPongDir = 1;
    double lastStepIndex = -1.0;
};

struct SceneData {
    std::array<TrackData, NUM_TRACKS> tracks;
    float swing = 0.0f;
    int rootNote = 0;
    int scaleIdx = 0;
    int globalTranspose = 0;
};

class MultiGridAudioProcessor : public juce::AudioProcessor {
public:
    MultiGridAudioProcessor();
    ~MultiGridAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Sequencer controls
    void updateEuclidean(int trackIdx);
    int quantizeNoteToScale(int rawNote) const;
    void saveScene(int sceneIdx);
    void loadScene(int sceneIdx);
    void randomizeGraph(int trackIdx, GraphParam param);
    juce::File exportMidiToTempFile();

    std::array<TrackData, NUM_TRACKS> tracks;
    std::array<SceneData, NUM_SCENES> scenes;
    int activeScene = 0;
    int selectedTrack = 0;
    GraphParam selectedGraph = GraphParam::Velocity;

    // Global parameters
    float swingAmount = 0.0f;     // 0.0 .. 0.75
    int rootNote = 0;             // 0=C .. 11=B
    int scaleIdx = 0;             // 0=Chromatic, 1=Major, 2=Minor, etc.
    int globalTranspose = 0;      // -24 .. +24
    bool liveRecordEnabled = false;
    bool internalPlay = false;
    double internalBpm = 120.0;

    juce::CriticalSection lock;

private:
    struct ScheduledNoteOff {
        int channel;
        int noteNumber;
        double offPpq;
    };
    std::vector<ScheduledNoteOff> pendingNoteOffs;
    double internalPpq = 0.0;
    std::mt19937 rng{ std::random_device{}() };

    double getDivisionInPpq(int divIdx) const;
    int getNextStepIndex(TrackData& trk);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MultiGridAudioProcessor)
};
