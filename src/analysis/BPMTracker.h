#pragma once

#include "common/Constants.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace LuminaMix {

/**
 * BPMTracker
 *
 * Tracks the tempo (BPM) of audio using autocorrelation of the onset
 * detection function. Also tracks beat phase within the beat cycle.
 */
class BPMTracker
{
public:
    BPMTracker() = default;

    /**
     * Prepare the tracker for processing.
     * @param sampleRate Audio sample rate in Hz
     * @param hopSize FFT hop size in samples
     */
    void prepare(double sampleRate, int hopSize = DSPConstants::HOP_SIZE)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        this->hopSize = hopSize;

        // Calculate frame rate
        frameRate = static_cast<float>(sampleRate) / hopSize;

        // Calculate lag ranges for BPM detection
        // lag = 60 * frameRate / BPM
        lagMin = static_cast<int>(60.0f * frameRate / DSPConstants::BPM_MAX);
        lagMax = static_cast<int>(60.0f * frameRate / DSPConstants::BPM_MIN);

        reset();
    }

    /**
     * Reset the tracker state.
     */
    void reset()
    {
        std::fill(odfHistory.begin(), odfHistory.end(), 0.0f);
        std::fill(bpmHistory.begin(), bpmHistory.end(), 120.0f);
        odfIndex = 0;
        bpmHistoryIndex = 0;
        currentBpm = 120.0f;
        smoothedBpm = 120.0f;
        beatPhase = 0.0f;
        barPhase = 0.0f;
        beatConfidence = 0.0f;
        beatDetected = false;
        downbeatDetected = false;
        beatCounter = 0;
        frameCounter = 0;
    }

    /**
     * Process a new onset detection function value.
     * @param odfValue The ODF value (e.g., spectral flux or transient strength)
     */
    void process(float odfValue)
    {
        // Update ODF history
        odfHistory[odfIndex] = odfValue;
        odfIndex = (odfIndex + 1) % ODF_HISTORY_SIZE;

        // Periodically recalculate BPM (every ~500ms)
        frameCounter++;
        if (frameCounter >= static_cast<int>(frameRate * 0.5f)) {
            frameCounter = 0;
            calculateBpm();
        }

        // Update beat phase
        updateBeatPhase();
    }

    /**
     * Get the current estimated BPM.
     */
    float getBpm() const { return smoothedBpm; }

    /**
     * Get the confidence in the BPM estimate (0-1).
     */
    float getConfidence() const { return beatConfidence; }

    /**
     * Get the current phase within the beat cycle (0-1).
     * 0.0 = beat onset, 0.5 = offbeat
     */
    float getBeatPhase() const { return beatPhase; }

    /**
     * Get the current phase within the bar (0-1, assuming 4/4 time).
     */
    float getBarPhase() const { return barPhase; }

    /**
     * Check if a beat was detected in the last frame.
     */
    bool isBeatDetected() const { return beatDetected; }

    /**
     * Check if a downbeat (bar start) was detected.
     */
    bool isDownbeatDetected() const { return downbeatDetected; }

    /**
     * Get the BPM stability (0-1, based on variance of recent estimates).
     */
    float getStability() const
    {
        // Calculate mean
        float sum = std::accumulate(bpmHistory.begin(), bpmHistory.end(), 0.0f);
        float mean = sum / static_cast<float>(BPM_HISTORY_SIZE);

        // Calculate standard deviation
        float variance = 0.0f;
        for (float bpm : bpmHistory) {
            float diff = bpm - mean;
            variance += diff * diff;
        }
        variance /= static_cast<float>(BPM_HISTORY_SIZE);
        float stdDev = std::sqrt(variance);

        // Stability = 1 - (coefficient of variation), clamped
        float cv = stdDev / (mean + DSPConstants::EPSILON);
        return std::clamp(1.0f - cv * 10.0f, 0.0f, 1.0f);
    }

    /**
     * Manually set BPM (useful for sync with DAW transport).
     */
    void setBpm(float bpm)
    {
        currentBpm = std::clamp(bpm, DSPConstants::BPM_MIN, DSPConstants::BPM_MAX);
        smoothedBpm = currentBpm;
        std::fill(bpmHistory.begin(), bpmHistory.end(), currentBpm);
    }

private:
    static constexpr int ODF_HISTORY_SIZE = 512;  // ~12 seconds at typical frame rate
    static constexpr int BPM_HISTORY_SIZE = DSPConstants::BPM_HISTORY_SIZE;
    static constexpr int AUTOCORR_SIZE = 256;

    void calculateBpm()
    {
        // Compute autocorrelation of ODF history
        std::array<float, AUTOCORR_SIZE> autocorr{};

        for (int lag = lagMin; lag < std::min(lagMax, AUTOCORR_SIZE); ++lag) {
            float sum = 0.0f;
            int count = 0;

            for (int i = 0; i < ODF_HISTORY_SIZE - lag; ++i) {
                int idx1 = (odfIndex + i) % ODF_HISTORY_SIZE;
                int idx2 = (odfIndex + i + lag) % ODF_HISTORY_SIZE;
                sum += odfHistory[idx1] * odfHistory[idx2];
                count++;
            }

            autocorr[lag] = (count > 0) ? sum / static_cast<float>(count) : 0.0f;
        }

        // Find the best lag (peak in autocorrelation)
        int bestLag = lagMin;
        float bestValue = 0.0f;

        for (int lag = lagMin; lag < std::min(lagMax, AUTOCORR_SIZE); ++lag) {
            // Check if this is a local maximum
            if (lag > lagMin && lag < lagMax - 1) {
                if (autocorr[lag] > autocorr[lag - 1] &&
                    autocorr[lag] > autocorr[lag + 1] &&
                    autocorr[lag] > bestValue)
                {
                    bestLag = lag;
                    bestValue = autocorr[lag];
                }
            }
        }

        // Convert lag to BPM
        if (bestLag > 0) {
            float newBpm = 60.0f * frameRate / static_cast<float>(bestLag);
            newBpm = std::clamp(newBpm, DSPConstants::BPM_MIN, DSPConstants::BPM_MAX);

            // Only accept if significantly correlated
            float maxCorr = *std::max_element(autocorr.begin(), autocorr.end());
            if (maxCorr > DSPConstants::EPSILON) {
                beatConfidence = bestValue / maxCorr;
            }

            // Update BPM history
            bpmHistory[bpmHistoryIndex] = newBpm;
            bpmHistoryIndex = (bpmHistoryIndex + 1) % BPM_HISTORY_SIZE;

            // Update current BPM with confidence-weighted smoothing
            float smoothingFactor = DSPConstants::BPM_SMOOTHING * (1.0f - beatConfidence * 0.5f);
            currentBpm = smoothingFactor * currentBpm + (1.0f - smoothingFactor) * newBpm;

            // Additional smoothing for output
            smoothedBpm = 0.9f * smoothedBpm + 0.1f * currentBpm;
        }
    }

    void updateBeatPhase()
    {
        // Calculate beat period in frames
        float beatPeriodFrames = 60.0f * frameRate / smoothedBpm;

        // Advance phase
        float phaseIncrement = 1.0f / beatPeriodFrames;
        beatPhase += phaseIncrement;

        // Detect beat crossing
        beatDetected = false;
        downbeatDetected = false;

        if (beatPhase >= 1.0f) {
            beatPhase -= 1.0f;
            beatDetected = true;
            beatCounter++;

            // Downbeat every 4 beats (assuming 4/4 time)
            if (beatCounter >= 4) {
                beatCounter = 0;
                downbeatDetected = true;
            }
        }

        // Update bar phase
        barPhase = (static_cast<float>(beatCounter) + beatPhase) / 4.0f;
    }

    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int hopSize = DSPConstants::HOP_SIZE;
    float frameRate = 43.0f;  // Typical for 44.1k/1024
    int lagMin = 10;
    int lagMax = 50;

    std::array<float, ODF_HISTORY_SIZE> odfHistory{};
    int odfIndex = 0;

    std::array<float, BPM_HISTORY_SIZE> bpmHistory{};
    int bpmHistoryIndex = 0;

    float currentBpm = 120.0f;
    float smoothedBpm = 120.0f;
    float beatPhase = 0.0f;
    float barPhase = 0.0f;
    float beatConfidence = 0.0f;

    bool beatDetected = false;
    bool downbeatDetected = false;
    int beatCounter = 0;
    int frameCounter = 0;
};

} // namespace LuminaMix
