#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <cmath>
#include <algorithm>

namespace LuminaMix {

/**
 * MoodStateMachine
 *
 * Manages mood state transitions with smooth crossfading between
 * quadrants. Prevents rapid flickering and ensures musically
 * appropriate transition timing.
 */
class MoodStateMachine
{
public:
    /**
     * Transition timing configuration.
     */
    struct TransitionConfig {
        float sameQuadrantBars = DSPConstants::MoodTransitions::SAME_QUADRANT_BARS;
        float adjacentQuadrantBars = DSPConstants::MoodTransitions::ADJACENT_QUADRANT_BARS;
        float oppositeQuadrantBars = DSPConstants::MoodTransitions::OPPOSITE_QUADRANT_BARS;
        float instantTransitionThreshold = 0.8f;  // Confidence threshold for instant changes
    };

    MoodStateMachine() = default;

    /**
     * Set the transition configuration.
     */
    void setConfig(const TransitionConfig& cfg) { config = cfg; }

    /**
     * Reset to default state.
     */
    void reset()
    {
        currentState = MoodState();
        targetState = MoodState();
        transitionProgress = 1.0f;
        isTransitioning = false;
    }

    /**
     * Update the mood state with new input values.
     *
     * @param newArousal Target arousal (0-1)
     * @param newValence Target valence (0-1)
     * @param confidence Confidence in the new values (0-1)
     * @param barsElapsed Time elapsed in bars (fractional)
     */
    void update(float newArousal, float newValence, float confidence, float barsElapsed)
    {
        // Update target
        targetState.arousal = newArousal;
        targetState.valence = newValence;
        targetState.confidence = confidence;

        MoodQuadrant newQuadrant = getQuadrant(newArousal, newValence);
        targetState.quadrant = newQuadrant;

        // Check if quadrant changed
        if (newQuadrant != currentState.quadrant && !isTransitioning) {
            // Start new transition
            startTransition(newQuadrant);
        }

        // Update transition progress
        if (isTransitioning) {
            float transitionDuration = getTransitionDuration(currentState.quadrant, targetState.quadrant);
            float transitionStep = barsElapsed / transitionDuration;

            // High confidence allows faster transitions
            transitionStep *= (1.0f + confidence);

            transitionProgress = std::min(1.0f, transitionProgress + transitionStep);

            if (transitionProgress >= 1.0f) {
                completeTransition();
            }
        }

        // Smooth interpolation of continuous values
        float smoothingFactor = isTransitioning
            ? transitionProgress * 0.3f
            : 0.15f;

        currentState.arousal = DSPConstants::lerp(currentState.arousal, newArousal, smoothingFactor);
        currentState.valence = DSPConstants::lerp(currentState.valence, newValence, smoothingFactor);
        currentState.confidence = DSPConstants::lerp(currentState.confidence, confidence, smoothingFactor);
        currentState.transitionProgress = transitionProgress;
    }

    /**
     * Get the current mood state.
     */
    const MoodState& getCurrentState() const { return currentState; }

    /**
     * Get the target mood state.
     */
    const MoodState& getTargetState() const { return targetState; }

    /**
     * Check if currently transitioning between quadrants.
     */
    bool isInTransition() const { return isTransitioning; }

    /**
     * Get transition progress (0-1).
     */
    float getTransitionProgress() const { return transitionProgress; }

    /**
     * Force an immediate mood change (e.g., for drop events).
     */
    void forceTransition(MoodQuadrant quadrant, float arousal, float valence)
    {
        currentState.quadrant = quadrant;
        currentState.arousal = arousal;
        currentState.valence = valence;
        targetState = currentState;
        transitionProgress = 1.0f;
        isTransitioning = false;
    }

private:
    MoodQuadrant getQuadrant(float arousal, float valence) const
    {
        if (arousal >= 0.5f && valence >= 0.5f) return MoodQuadrant::Euphoric;
        if (arousal >= 0.5f && valence < 0.5f) return MoodQuadrant::Aggressive;
        if (arousal < 0.5f && valence >= 0.5f) return MoodQuadrant::Chill;
        return MoodQuadrant::Melancholic;
    }

    void startTransition(MoodQuadrant newQuadrant)
    {
        isTransitioning = true;
        transitionProgress = 0.0f;
        previousQuadrant = currentState.quadrant;
    }

    void completeTransition()
    {
        currentState.quadrant = targetState.quadrant;
        isTransitioning = false;
        transitionProgress = 1.0f;
    }

    float getTransitionDuration(MoodQuadrant from, MoodQuadrant to) const
    {
        if (from == to) {
            return config.sameQuadrantBars;
        }

        // Check if adjacent or opposite
        bool isOpposite = (from == MoodQuadrant::Euphoric && to == MoodQuadrant::Melancholic) ||
                          (from == MoodQuadrant::Melancholic && to == MoodQuadrant::Euphoric) ||
                          (from == MoodQuadrant::Aggressive && to == MoodQuadrant::Chill) ||
                          (from == MoodQuadrant::Chill && to == MoodQuadrant::Aggressive);

        if (isOpposite) {
            return config.oppositeQuadrantBars;
        }

        return config.adjacentQuadrantBars;
    }

    TransitionConfig config;

    MoodState currentState;
    MoodState targetState;
    MoodQuadrant previousQuadrant = MoodQuadrant::Chill;

    bool isTransitioning = false;
    float transitionProgress = 1.0f;
};

} // namespace LuminaMix
