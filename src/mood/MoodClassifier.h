#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include "mood/ArousalValenceModel.h"
#include "mood/MoodStateMachine.h"
#include "mood/EventDetector.h"
#include "mood/LightingMapper.h"

namespace LuminaMix {

/**
 * MoodClassifier
 *
 * Main mood classification engine that combines all mood analysis
 * components to produce MoodState and LightingParams from FeatureVector.
 */
class MoodClassifier
{
public:
    MoodClassifier()
    {
        reset();
    }

    /**
     * Prepare for processing.
     * @param frameRate Analysis frame rate (typically ~40 Hz)
     * @param beatsPerBar Beats per bar (typically 4 for 4/4 time)
     */
    void prepare(float frameRate, int beatsPerBar = 4)
    {
        this->frameRate = frameRate;
        this->beatsPerBar = beatsPerBar;
        eventDetector.prepare(frameRate);
    }

    /**
     * Reset all state.
     */
    void reset()
    {
        stateMachine.reset();
        eventDetector.reset();
        currentBpmStability = 0.5f;
        lastBpm = 120.0f;
    }

    /**
     * Process a feature vector and update mood state.
     *
     * @param features The audio feature vector
     * @return Updated mood state
     */
    MoodState classify(const FeatureVector& features)
    {
        // Update BPM stability tracking
        updateBpmStability(features.bpm, features.bpmConfidence);

        // Calculate arousal and valence
        float arousal = avModel.calculateArousal(features);
        float valence = avModel.calculateValence(features, currentBpmStability);
        float confidence = avModel.calculateConfidence(features, arousal, valence);

        // Calculate bars elapsed since last frame
        float barsElapsed = calculateBarsElapsed(features.bpm);

        // Update state machine
        stateMachine.update(arousal, valence, confidence, barsElapsed);

        // Process event detection
        float bassEnergy = (features.bandEnergy[0] + features.bandEnergy[1]) * 0.5f;
        float highEnergy = (features.bandEnergy[5] + features.bandEnergy[6] + features.bandEnergy[7]) / 3.0f;
        eventDetector.process(features.rmsNormalized, bassEnergy, highEnergy);

        // Get current mood state
        MoodState mood = stateMachine.getCurrentState();

        // Add event detection results
        eventDetector.updateMoodState(mood);

        return mood;
    }

    /**
     * Compute lighting parameters from mood state and features.
     *
     * @param mood Current mood state
     * @param features Current feature vector
     * @return Computed lighting parameters
     */
    LightingParams computeLighting(const MoodState& mood, const FeatureVector& features)
    {
        return lightingMapper.compute(mood, features);
    }

    /**
     * Process features and compute both mood and lighting in one call.
     *
     * @param features The audio feature vector
     * @param[out] mood Output mood state
     * @param[out] lighting Output lighting parameters
     */
    void process(const FeatureVector& features, MoodState& mood, LightingParams& lighting)
    {
        mood = classify(features);
        lighting = computeLighting(mood, features);
    }

    // Configuration access
    ArousalValenceModel& getAVModel() { return avModel; }
    MoodStateMachine& getStateMachine() { return stateMachine; }
    EventDetector& getEventDetector() { return eventDetector; }
    LightingMapper& getLightingMapper() { return lightingMapper; }

    const ArousalValenceModel& getAVModel() const { return avModel; }
    const MoodStateMachine& getStateMachine() const { return stateMachine; }
    const EventDetector& getEventDetector() const { return eventDetector; }
    const LightingMapper& getLightingMapper() const { return lightingMapper; }

private:
    void updateBpmStability(float bpm, float confidence)
    {
        // Track BPM stability over time
        float bpmChange = std::abs(bpm - lastBpm);
        float changeRatio = bpmChange / (lastBpm + DSPConstants::EPSILON);

        // Low change = high stability
        float instantStability = 1.0f - std::min(changeRatio * 10.0f, 1.0f);

        // Smooth stability with confidence weighting
        float updateRate = 0.1f + 0.2f * confidence;
        currentBpmStability = currentBpmStability * (1.0f - updateRate) +
                              instantStability * updateRate;

        lastBpm = bpm;
    }

    float calculateBarsElapsed(float bpm) const
    {
        // Frames per beat = frameRate * 60 / BPM
        // Frames per bar = frames per beat * beatsPerBar
        float framesPerBeat = frameRate * 60.0f / bpm;
        float framesPerBar = framesPerBeat * beatsPerBar;

        // 1 frame elapsed, convert to bars
        return 1.0f / framesPerBar;
    }

    // Components
    ArousalValenceModel avModel;
    MoodStateMachine stateMachine;
    EventDetector eventDetector;
    LightingMapper lightingMapper;

    // State
    float frameRate = 40.0f;
    int beatsPerBar = 4;
    float currentBpmStability = 0.5f;
    float lastBpm = 120.0f;
};

} // namespace LuminaMix
