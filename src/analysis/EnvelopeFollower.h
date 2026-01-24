#pragma once

#include "common/Constants.h"
#include <algorithm>
#include <cmath>

namespace LuminaMix {

/**
 * EnvelopeFollower
 *
 * Tracks the RMS and peak envelope of an audio signal with configurable
 * attack and release times. Uses one-pole smoothing filters.
 */
class EnvelopeFollower
{
public:
    EnvelopeFollower() = default;

    /**
     * Prepare the envelope follower for processing.
     * @param sampleRate The audio sample rate in Hz
     * @param attackMs Attack time in milliseconds (default 5ms)
     * @param releaseMs Release time in milliseconds (default 100ms)
     */
    void prepare(double sampleRate,
                 float attackMs = DSPConstants::ATTACK_MS,
                 float releaseMs = DSPConstants::RELEASE_MS)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        setAttackTime(attackMs);
        setReleaseTime(releaseMs);
        reset();
    }

    /**
     * Reset the envelope follower state.
     */
    void reset()
    {
        rmsEnvelope = 0.0f;
        peakEnvelope = 0.0f;
        rmsSquaredSum = 0.0f;
        sampleCount = 0;
    }

    /**
     * Set the attack time.
     * @param attackMs Attack time in milliseconds
     */
    void setAttackTime(float attackMs)
    {
        attackCoeff = DSPConstants::computeAttackCoeff(attackMs, sampleRate);
    }

    /**
     * Set the release time.
     * @param releaseMs Release time in milliseconds
     */
    void setReleaseTime(float releaseMs)
    {
        releaseCoeff = DSPConstants::computeReleaseCoeff(releaseMs, sampleRate);
        peakDecay = std::exp(-1.0f / (releaseMs * sampleRate / 1000.0f));
    }

    /**
     * Process a single sample.
     * @param sample The input sample
     */
    void processSample(float sample)
    {
        // Accumulate for RMS calculation
        rmsSquaredSum += sample * sample;
        sampleCount++;

        // Peak detection with decay
        float absSample = std::abs(sample);
        if (absSample > peakEnvelope) {
            peakEnvelope = absSample;
        } else {
            peakEnvelope *= peakDecay;
        }
    }

    /**
     * Process a block of audio samples.
     * @param samples Pointer to the sample buffer
     * @param numSamples Number of samples to process
     */
    void processBlock(const float* samples, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i) {
            processSample(samples[i]);
        }

        // Update RMS envelope at end of block
        if (sampleCount > 0) {
            float blockRms = std::sqrt(rmsSquaredSum / static_cast<float>(sampleCount));
            updateRmsEnvelope(blockRms);
            rmsSquaredSum = 0.0f;
            sampleCount = 0;
        }
    }

    /**
     * Process a stereo block (averages channels).
     * @param left Left channel samples
     * @param right Right channel samples
     * @param numSamples Number of samples per channel
     */
    void processBlockStereo(const float* left, const float* right, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i) {
            float mono = (left[i] + right[i]) * 0.5f;
            processSample(mono);
        }

        if (sampleCount > 0) {
            float blockRms = std::sqrt(rmsSquaredSum / static_cast<float>(sampleCount));
            updateRmsEnvelope(blockRms);
            rmsSquaredSum = 0.0f;
            sampleCount = 0;
        }
    }

    /**
     * Get the current RMS envelope level (linear, 0-1+).
     */
    float getRmsLevel() const { return rmsEnvelope; }

    /**
     * Get the current RMS envelope level in decibels.
     */
    float getRmsLevelDb() const
    {
        return DSPConstants::linearToDb(rmsEnvelope);
    }

    /**
     * Get the normalized RMS level (0-1, mapped from -40dB to -6dB).
     */
    float getRmsNormalized() const
    {
        float db = getRmsLevelDb();
        return DSPConstants::normalize(db, -40.0f, -6.0f);
    }

    /**
     * Get the current peak envelope level (linear, 0-1+).
     */
    float getPeakLevel() const { return peakEnvelope; }

    /**
     * Get the current peak envelope level in decibels.
     */
    float getPeakLevelDb() const
    {
        return DSPConstants::linearToDb(peakEnvelope);
    }

private:
    void updateRmsEnvelope(float newRms)
    {
        float coeff = (newRms > rmsEnvelope) ? attackCoeff : releaseCoeff;
        rmsEnvelope = coeff * newRms + (1.0f - coeff) * rmsEnvelope;
    }

    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float peakDecay = 0.0f;

    float rmsEnvelope = 0.0f;
    float peakEnvelope = 0.0f;

    // Block accumulation
    float rmsSquaredSum = 0.0f;
    int sampleCount = 0;
};

} // namespace LuminaMix
