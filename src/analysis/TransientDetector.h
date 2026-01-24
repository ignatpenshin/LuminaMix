#pragma once

#include "common/Constants.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace LuminaMix {

/**
 * TransientDetector
 *
 * Detects transients (onsets) in audio using spectral flux with adaptive
 * thresholding. Provides both general transient detection and specific
 * drum hit detection.
 */
class TransientDetector
{
public:
    TransientDetector() = default;

    /**
     * Prepare the detector for processing.
     * @param sampleRate The audio sample rate in Hz
     * @param hopSize FFT hop size in samples
     */
    void prepare(double sampleRate, int hopSize = DSPConstants::HOP_SIZE)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        this->hopSize = hopSize;

        // Calculate minimum interval in frames
        float frameRate = static_cast<float>(sampleRate) / hopSize;
        minIntervalFrames = static_cast<int>(
            DSPConstants::ONSET_MIN_INTERVAL_MS * frameRate / 1000.0f);

        reset();
    }

    /**
     * Reset the detector state.
     */
    void reset()
    {
        std::fill(fluxHistory.begin(), fluxHistory.end(), 0.0f);
        historyIndex = 0;
        framesSinceLastOnset = minIntervalFrames;
        transientDetected = false;
        transientStrength = 0.0f;
        kickDetected = false;
        snareDetected = false;
    }

    /**
     * Set the detection sensitivity.
     * @param sensitivity Multiplier for threshold (default 2.0, higher = less sensitive)
     */
    void setSensitivity(float sensitivity)
    {
        thresholdMultiplier = sensitivity;
    }

    /**
     * Process a new spectral flux value.
     * @param spectralFlux The spectral flux from FFT analysis
     * @param lowBandEnergy Energy in sub-bass/bass bands (for kick detection)
     * @param midBandEnergy Energy in mid bands (for snare detection)
     * @param highBandEnergy Energy in high bands (for snare attack)
     */
    void process(float spectralFlux, float lowBandEnergy = 0.0f,
                 float midBandEnergy = 0.0f, float highBandEnergy = 0.0f)
    {
        // Update history
        fluxHistory[historyIndex] = spectralFlux;
        historyIndex = (historyIndex + 1) % HISTORY_SIZE;

        // Calculate adaptive threshold
        float median = calculateMedian();
        float mad = calculateMAD(median);
        float threshold = median + thresholdMultiplier * mad;

        // Peak picking with minimum interval
        framesSinceLastOnset++;
        transientDetected = false;
        kickDetected = false;
        snareDetected = false;

        if (spectralFlux > threshold &&
            spectralFlux > prevFlux &&
            framesSinceLastOnset >= minIntervalFrames)
        {
            transientDetected = true;
            transientStrength = std::min((spectralFlux - threshold) / threshold, 1.0f);
            framesSinceLastOnset = 0;

            // Drum-specific detection based on frequency content
            detectDrumType(lowBandEnergy, midBandEnergy, highBandEnergy);
        }

        prevFlux = spectralFlux;
    }

    /**
     * Check if a transient was detected in the last frame.
     */
    bool isTransientDetected() const { return transientDetected; }

    /**
     * Get the strength of the detected transient (0-1).
     */
    float getTransientStrength() const { return transientStrength; }

    /**
     * Check if a kick drum was detected.
     */
    bool isKickDetected() const { return kickDetected; }

    /**
     * Check if a snare drum was detected.
     */
    bool isSnareDetected() const { return snareDetected; }

    /**
     * Get the current adaptive threshold.
     */
    float getCurrentThreshold() const
    {
        float median = calculateMedian();
        float mad = calculateMAD(median);
        return median + thresholdMultiplier * mad;
    }

private:
    static constexpr int HISTORY_SIZE = DSPConstants::ONSET_MEDIAN_WINDOW;

    float calculateMedian() const
    {
        std::array<float, HISTORY_SIZE> sorted = fluxHistory;
        std::sort(sorted.begin(), sorted.end());
        return sorted[HISTORY_SIZE / 2];
    }

    float calculateMAD(float median) const
    {
        std::array<float, HISTORY_SIZE> deviations;
        for (int i = 0; i < HISTORY_SIZE; ++i) {
            deviations[i] = std::abs(fluxHistory[i] - median);
        }
        std::sort(deviations.begin(), deviations.end());
        return deviations[HISTORY_SIZE / 2];
    }

    void detectDrumType(float lowEnergy, float midEnergy, float highEnergy)
    {
        // Normalize energies relative to each other
        float total = lowEnergy + midEnergy + highEnergy + DSPConstants::EPSILON;
        float lowRatio = lowEnergy / total;
        float midRatio = midEnergy / total;
        float highRatio = highEnergy / total;

        // Kick: dominated by low frequencies
        if (lowRatio > 0.5f && lowEnergy > 0.2f) {
            kickDetected = true;
            snareDetected = false;
        }
        // Snare: significant mid/high content with transient attack
        else if ((midRatio > 0.3f || highRatio > 0.25f) && highEnergy > 0.15f) {
            snareDetected = true;
            kickDetected = false;
        }
    }

    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int hopSize = DSPConstants::HOP_SIZE;
    float thresholdMultiplier = DSPConstants::ONSET_THRESHOLD_MULTIPLIER;
    int minIntervalFrames = 2;

    std::array<float, HISTORY_SIZE> fluxHistory{};
    int historyIndex = 0;
    float prevFlux = 0.0f;
    int framesSinceLastOnset = 0;

    bool transientDetected = false;
    float transientStrength = 0.0f;
    bool kickDetected = false;
    bool snareDetected = false;
};

/**
 * HighFrequencyContentDetector
 *
 * Alternative transient detection using high-frequency content (HFC),
 * which is more sensitive to percussive attacks.
 */
class HighFrequencyContentDetector
{
public:
    /**
     * Calculate HFC from magnitude spectrum.
     * @param magnitudes FFT magnitude spectrum
     * @param numBins Number of bins to process
     * @return HFC value (unnormalized)
     */
    static float calculate(const float* magnitudes, int numBins)
    {
        float hfc = 0.0f;
        for (int k = 1; k < numBins; ++k) {
            hfc += static_cast<float>(k * k) * magnitudes[k] * magnitudes[k];
        }
        return hfc;
    }

    /**
     * Process a new HFC value for onset detection.
     * @param hfc Current HFC value
     * @return true if onset detected
     */
    bool process(float hfc)
    {
        float diff = hfc - prevHfc;
        bool onset = (diff > threshold) && (diff > prevDiff);

        prevDiff = diff;
        prevHfc = hfc;

        return onset;
    }

    void setThreshold(float t) { threshold = t; }

private:
    float prevHfc = 0.0f;
    float prevDiff = 0.0f;
    float threshold = 1000.0f;
};

} // namespace LuminaMix
