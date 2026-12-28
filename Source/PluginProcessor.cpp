#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

static const std::vector<std::vector<int>> SCALES = {
    {0,1,2,3,4,5,6,7,8,9,10,11}, // 0: Chromatic
    {0,2,4,5,7,9,11},            // 1: Major
    {0,2,3,5,7,8,10},            // 2: Natural Minor
    {0,2,3,5,7,9,10},            // 3: Dorian
    {0,1,3,5,7,8,10},            // 4: Phrygian
    {0,2,4,6,7,9,11},            // 5: Lydian
    {0,2,4,5,7,9,10},            // 6: Mixolydian
    {0,1,3,5,6,8,10},            // 7: Locrian
    {0,2,4,7,9},                 // 8: Major Pentatonic
    {0,3,5,7,10},                // 9: Minor Pentatonic
    {0,2,3,5,7,8,11}             // 10: Harmonic Minor
};

MultiGridAudioProcessor::MultiGridAudioProcessor()
    : AudioProcessor(BusesProperties())
{
    for (int t = 0; t < NUM_TRACKS; ++t) {
        tracks[t].baseNote = 36 + t;
        tracks[t].transposeEnable = (t >= 4);
    }
    for (int s = 0; s < NUM_SCENES; ++s) {
        saveScene(s);
    }
}

MultiGridAudioProcessor::~MultiGridAudioProcessor() {}

void MultiGridAudioProcessor::prepareToPlay(double, int) {
    pendingNoteOffs.clear();
    internalPpq = 0.0;
}

void MultiGridAudioProcessor::releaseResources() {}

double MultiGridAudioProcessor::getDivisionInPpq(int divIdx) const {
    switch (divIdx) {
        case 0: return 1.0;        // 1/4
        case 1: return 0.5;        // 1/8
        case 2: return 0.25;       // 1/16
        case 3: return 0.125;      // 1/32
        case 4: return 1.0 / 3.0;  // 1/8T
        case 5: return 1.0 / 6.0;  // 1/16T
        default: return 0.25;
    }
}

void MultiGridAudioProcessor::updateEuclidean(int trackIdx) {
    const juce::ScopedLock sl(lock);
    auto& trk = tracks[trackIdx];
    int n = std::clamp(trk.numSteps, 1, MAX_STEPS);
    int k = std::clamp(trk.euclidPulses, 0, n);
    int rot = trk.euclidRotate;

    for (int i = 0; i < MAX_STEPS; ++i)
        trk.steps[i].active = false;

    if (k == 0) return;

    for (int i = 0; i < n; ++i) {
        int val = ((i * k) % n);
        bool hit = (val < k);
        int targetIdx = (i + rot) % n;
        if (targetIdx < 0) targetIdx += n;
        trk.steps[targetIdx].active = hit;
    }
}

int MultiGridAudioProcessor::quantizeNoteToScale(int rawNote) const {
    if (scaleIdx <= 0 || scaleIdx >= (int)SCALES.size())
        return std::clamp(rawNote, 0, 127);

    const auto& scale = SCALES[scaleIdx];
    int noteInOctave = (rawNote - rootNote) % 12;
    if (noteInOctave < 0) noteInOctave += 12;
    int octaveBase = rawNote - noteInOctave;

    int bestInterval = scale[0];
    int minDiff = 99;
    for (int interval : scale) {
        int diff = std::abs(interval - noteInOctave);
        if (diff < minDiff) {
            minDiff = diff;
            bestInterval = interval;
        }
    }
    return std::clamp(octaveBase + bestInterval, 0, 127);
}

int MultiGridAudioProcessor::getNextStepIndex(TrackData& trk) {
    int n = std::clamp(trk.numSteps, 1, MAX_STEPS);
    if (trk.direction == Direction::Forward) {
        int idx = trk.currentStep % n;
        trk.currentStep = (idx + 1) % n;
        return idx;
    } else if (trk.direction == Direction::Backward) {
        int idx = trk.currentStep % n;
        trk.currentStep = (idx - 1 + n) % n;
        return idx;
    } else if (trk.direction == Direction::PingPong) {
        int idx = std::clamp(trk.currentStep, 0, n - 1);
        trk.currentStep += trk.pingPongDir;
        if (trk.currentStep >= n - 1) { trk.currentStep = n - 1; trk.pingPongDir = -1; }
        if (trk.currentStep <= 0)     { trk.currentStep = 0;     trk.pingPongDir = 1; }
        return idx;
    } else {
        std::uniform_int_distribution<int> dist(0, n - 1);
        return dist(rng);
    }
}

void MultiGridAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    buffer.clear();
    const juce::ScopedLock sl(lock);

    double bpm = internalBpm;
    double ppqStart = internalPpq;
    bool isPlaying = internalPlay;

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (pos->getBpm().hasValue()) bpm = *pos->getBpm();
            if (pos->getIsPlaying()) {
                isPlaying = true;
                if (pos->getPpqPosition().hasValue())
                    ppqStart = *pos->getPpqPosition();
            }
        }
    }

    int numSamples = buffer.getNumSamples();
    double sr = getSampleRate();
    if (sr <= 0.0) sr = 44100.0;
    double ppqPerSample = (bpm / 60.0) / sr;
    double ppqEnd = ppqStart + numSamples * ppqPerSample;

    if (liveRecordEnabled && isPlaying) {
        for (const auto metadata : midiMessages) {
            auto msg = metadata.getMessage();
            if (msg.isNoteOn()) {
                int stepIdx = tracks[selectedTrack].currentStep % tracks[selectedTrack].numSteps;
                tracks[selectedTrack].steps[stepIdx].active = true;
                tracks[selectedTrack].steps[stepIdx].velocity = msg.getVelocity();
                tracks[selectedTrack].baseNote = msg.getNoteNumber();
            }
        }
    }

    for (int i = (int)pendingNoteOffs.size() - 1; i >= 0; --i) {
        if (pendingNoteOffs[i].offPpq <= ppqEnd) {
            int sampleOffset = std::clamp((int)((pendingNoteOffs[i].offPpq - ppqStart) / ppqPerSample), 0, numSamples - 1);
            midiMessages.addEvent(juce::MidiMessage::noteOff(pendingNoteOffs[i].channel, pendingNoteOffs[i].noteNumber), sampleOffset);
            pendingNoteOffs.erase(pendingNoteOffs.begin() + i);
        }
    }

    if (!isPlaying) {
        for (auto& t : tracks) {
            t.currentStep = 0;
            t.lastStepIndex = -1.0;
        }
        return;
    }

    bool anySolo = false;
    for (const auto& t : tracks) if (t.solo) anySolo = true;

    std::uniform_int_distribution<int> probDist(1, 100);

    for (int t = 0; t < NUM_TRACKS; ++t) {
        auto& trk = tracks[t];
        if (trk.mute || (anySolo && !trk.solo)) continue;

        double stepLenPpq = getDivisionInPpq(trk.divisionIdx);
        double trackShiftPpq = (trk.trackShiftMs / 1000.0) * (bpm / 60.0);

        double startGrid = std::floor((ppqStart - trackShiftPpq) / stepLenPpq);
        double endGrid   = std::floor((ppqEnd - trackShiftPpq) / stepLenPpq);

        for (double g = startGrid + 1.0; g <= endGrid; g += 1.0) {
            int stepIdx = getNextStepIndex(trk);
            const auto& step = trk.steps[stepIdx];
            if (!step.active) continue;

            if (step.probability < 100 && probDist(rng) > step.probability)
                continue;

            double swingPpq = (stepIdx % 2 == 1) ? (swingAmount * stepLenPpq * 0.5) : 0.0;
            double stepShiftPpq = step.shift * stepLenPpq;
            double baseTriggerPpq = g * stepLenPpq + trackShiftPpq + swingPpq + stepShiftPpq;

            int rawNote = trk.baseNote + (trk.transposeEnable ? globalTranspose : 0);
            int finalNote = trk.transposeEnable ? quantizeNoteToScale(rawNote) : std::clamp(rawNote, 0, 127);
            int finalVel = std::clamp(step.velocity + trk.velOffset, 1, 127);

            int reps = std::clamp(step.repeats, 1, 8);
            double subIntervalPpq = (stepLenPpq * step.repInterval);

            for (int r = 0; r < reps; ++r) {
                double curveFactor = 1.0 + step.repCurve * ((double)r / (double)reps);
                double trigPpq = baseTriggerPpq + (r * subIntervalPpq * curveFactor);
                int sampleOffset = std::clamp((int)((trigPpq - ppqStart) / ppqPerSample), 0, numSamples - 1);

                midiMessages.addEvent(juce::MidiMessage::noteOn(trk.midiChannel, finalNote, (juce::uint8)finalVel), sampleOffset);

                double noteDurPpq = (stepLenPpq * step.length) / (double)reps;
                pendingNoteOffs.push_back({ trk.midiChannel, finalNote, trigPpq + noteDurPpq });
            }
        }
    }

    internalPpq = ppqEnd;
}

void MultiGridAudioProcessor::saveScene(int sceneIdx) {
    const juce::ScopedLock sl(lock);
    if (sceneIdx >= 0 && sceneIdx < NUM_SCENES) {
        scenes[sceneIdx].tracks = tracks;
        scenes[sceneIdx].swing = swingAmount;
        scenes[sceneIdx].rootNote = rootNote;
        scenes[sceneIdx].scaleIdx = scaleIdx;
        scenes[sceneIdx].globalTranspose = globalTranspose;
    }
}

void MultiGridAudioProcessor::loadScene(int sceneIdx) {
    const juce::ScopedLock sl(lock);
    if (sceneIdx >= 0 && sceneIdx < NUM_SCENES) {
        activeScene = sceneIdx;
        tracks = scenes[sceneIdx].tracks;
        swingAmount = scenes[sceneIdx].swing;
        rootNote = scenes[sceneIdx].rootNote;
        scaleIdx = scenes[sceneIdx].scaleIdx;
        globalTranspose = scenes[sceneIdx].globalTranspose;
    }
}

void MultiGridAudioProcessor::randomizeGraph(int trackIdx, GraphParam param) {
    const juce::ScopedLock sl(lock);
    auto& trk = tracks[trackIdx];
    std::uniform_real_distribution<float> uni01(0.0f, 1.0f);

    for (int i = 0; i < trk.numSteps; ++i) {
        auto& s = trk.steps[i];
        switch (param) {
            case GraphParam::Velocity:    s.velocity = 40 + (int)(uni01(rng) * 87); break;
            case GraphParam::Length:      s.length = 0.2f + uni01(rng) * 1.5f; break;
            case GraphParam::Shift:       s.shift = (uni01(rng) - 0.5f) * 0.4f; break;
            case GraphParam::Probability: s.probability = 20 + (int)(uni01(rng) * 80); break;
            case GraphParam::Repeats:     s.repeats = (uni01(rng) > 0.7f) ? (2 + (int)(uni01(rng) * 4)) : 1; break;
            case GraphParam::RepInterval: s.repInterval = 0.1f + uni01(rng) * 0.4f; break;
            case GraphParam::RepCurve:    s.repCurve = (uni01(rng) - 0.5f) * 1.6f; break;
        }
    }
}

juce::File MultiGridAudioProcessor::exportMidiToTempFile() {
    const juce::ScopedLock sl(lock);
    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote(960);
    juce::MidiMessageSequence seq;

