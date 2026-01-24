#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace LuminaMix {

/**
 * EventDetector
 *
 * Detects musical events like build-ups and drops that require
 * special lighting treatment. Uses energy trends and frequency
 * content changes to identify these moments.
 */
class EventDetector
{
public:
    /**
     * Detection configuration.
     */
    struct Config {
        float buildUpEnergyThreshold = 1.2f;     // Energy ratio for build-up
        float buildUpHighFreqThreshold = 0.6f;   // High freq ratio for build-up
        float dropBassRatio = 2.0f;              // Bass increase ratio for drop
        float dropEnergyRatio = 1.5f;            // Energy increase ratio for drop
        int buildUpWindowBars = 8;               // Window for build-up detection
        int dropCooldownFrames = 32;             // Cooldown after drop detection
    };

    EventDetector() = default;

    /**
     * Prepare the detector.
     * @param frameRate Frames per second (from FFT analysis rate)
     */
    void prepare(float frameRate)
    {
        this->frameRate = frameRate;
        reset();
    }

    /**
     * Reset detector state.
     */
    void reset()
    {
        std::fill(energyHistory.begin(), energyHistory.end(), 0.0f);
        std::fill(bassHistory.begin(), bassHistory.end(), 0.0f);
        std::fill(highFreqHistory.begin(), highFreqHistory.end(), 0.0f);
        historyIndex = 0;
        buildUpProgress = 0.0f;
        dropDetected = false;
        dropCooldown = 0;
    }

    /**
     * Set the detection configuration.
     */
    void setConfig(const Config& cfg) { config = cfg; }

    /**
     * Process a new frame of analysis data.
     *
     * @param energy Overall energy level (0-1)
     * @param bassEnergy Low frequency energy (0-1)
     * @param highFreqEnergy High frequency energy (0-1)
     */
    void process(float energy, float bassEnergy, float highFreqEnergy)
    {
        // Update histories
        energyHistory[historyIndex] = energy;
        bassHistory[historyIndex] = bassEnergy;
        highFreqHistory[historyIndex] = highFreqEnergy;
        historyIndex = (historyIndex + 1) % HISTORY_SIZE;

        // Update build-up detection
        detectBuildUp();

        // Update drop detection
        detectDrop(energy, bassEnergy);
    }

    /**
     * Check if a build-up is detected.
     */
    bool isBuildUpDetected() const { return buildUpProgress > 0.7f; }

    /**
     * Get the build-up progress (0-1).
     */
    float getBuildUpProgress() const { return buildUpProgress; }

    /**
     * Check if a drop was just detected.
     */
    bool isDropDetected() const { return dropDetected; }

    /**
     * Update mood state with detected events.
     */
    void updateMoodState(MoodState& mood) const
    {
        mood.buildUpDetected = isBuildUpDetected();
        mood.buildUpProgress = buildUpProgress;
        mood.dropDetected = dropDetected;
    }

private:
    static constexpr int HISTORY_SIZE = 64;  // About 1.5 seconds at 40fps

    void detectBuildUp()
    {
        // Build-up characteristics:
        // 1. Energy is gradually increasing
        // 2. High frequency content is increasing (risers, white noise sweeps)

        int halfWindow = HISTORY_SIZE / 2;

        // Calculate early and late averages
        float earlyEnergyAvg = 0.0f;
        float lateEnergyAvg = 0.0f;
        float earlyHighFreqAvg = 0.0f;
        float lateHighFreqAvg = 0.0f;

        for (int i = 0; i < halfWindow; ++i) {
            int earlyIdx = (historyIndex + i) % HISTORY_SIZE;
            int lateIdx = (historyIndex + halfWindow + i) % HISTORY_SIZE;

            earlyEnergyAvg += energyHistory[earlyIdx];
            lateEnergyAvg += energyHistory[lateIdx];
            earlyHighFreqAvg += highFreqHistory[earlyIdx];
            lateHighFreqAvg += highFreqHistory[lateIdx];
        }

        earlyEnergyAvg /= static_cast<float>(halfWindow);
        lateEnergyAvg /= static_cast<float>(halfWindow);
        earlyHighFreqAvg /= static_cast<float>(halfWindow);
        lateHighFreqAvg /= static_cast<float>(halfWindow);

        // Check for build-up conditions
        bool energyRising = (lateEnergyAvg > earlyEnergyAvg * config.buildUpEnergyThreshold);
        bool highFreqHigh = (lateHighFreqAvg > config.buildUpHighFreqThreshold);

        if (energyRising && highFreqHigh) {
            // Increase build-up progress
            buildUpProgress = std::min(1.0f, buildUpProgress + 0.05f);
        } else {
            // Decay build-up progress
            buildUpProgress = std::max(0.0f, buildUpProgress - 0.1f);
        }
    }

    void detectDrop(float currentEnergy, float currentBass)
    {
        dropDetected = false;

        // Cooldown handling
        if (dropCooldown > 0) {
            dropCooldown--;
            return;
        }

        // Get previous values
        int prevIdx = (historyIndex - 1 + HISTORY_SIZE) % HISTORY_SIZE;
        float prevEnergy = energyHistory[prevIdx];
        float prevBass = bassHistory[prevIdx];

        // Drop characteristics:
        // 1. Sudden bass increase
        // 2. Overall energy increase
        // 3. Often follows a build-up

        float energyRatio = currentEnergy / (prevEnergy + DSPConstants::EPSILON);
        float bassRatio = currentBass / (prevBass + DSPConstants::EPSILON);

        bool suddenBassIncrease = (bassRatio > config.dropBassRatio);
        bool suddenEnergyIncrease = (energyRatio > config.dropEnergyRatio);

        // More likely a drop if we were in a build-up
        float dropLikelihood = 0.0f;
        if (suddenBassIncrease) dropLikelihood += 0.4f;
        if (suddenEnergyIncrease) dropLikelihood += 0.3f;
        if (buildUpProgress > 0.5f) dropLikelihood += 0.3f;

        if (dropLikelihood > 0.7f) {
            dropDetected = true;
            dropCooldown = config.dropCooldownFrames;
            buildUpProgress = 0.0f;  // Reset build-up after drop
        }
    }

    Config config;
    float frameRate = 40.0f;

    std::array<float, HISTORY_SIZE> energyHistory{};
    std::array<float, HISTORY_SIZE> bassHistory{};
    std::array<float, HISTORY_SIZE> highFreqHistory{};
    int historyIndex = 0;

    float buildUpProgress = 0.0f;
    bool dropDetected = false;
    int dropCooldown = 0;
};

} // namespace LuminaMix
