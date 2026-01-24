#pragma once

#include "common/Constants.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace LuminaMix {

/**
 * HarmonicAnalyzer
 *
 * Analyzes harmonic content including:
 * - Chroma features (pitch class energy distribution)
 * - Key detection (Krumhansl-Schmuckler algorithm)
 * - Major/minor mode ratio
 * - Dissonance estimation
 */
class HarmonicAnalyzer
{
public:
    HarmonicAnalyzer() = default;

    /**
     * Prepare the analyzer for processing.
     * @param sampleRate Audio sample rate in Hz
     * @param fftSize Size of FFT
     */
    void prepare(double sampleRate, int fftSize = DSPConstants::FFT_SIZE)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        this->fftSize = fftSize;
        reset();
    }

    /**
     * Reset the analyzer state.
     */
    void reset()
    {
        std::fill(chroma.begin(), chroma.end(), 0.0f);
        std::fill(smoothedChroma.begin(), smoothedChroma.end(), 0.0f);
        detectedKey = 0;
        isMajor = true;
        keyCorrelation = 0.0f;
        modeRatio = 0.5f;
        dissonanceLevel = 0.0f;
    }

    /**
     * Analyze the magnitude spectrum.
     * @param magnitudes FFT magnitude spectrum
     * @param numBins Number of magnitude bins
     */
    void analyze(const float* magnitudes, int numBins)
    {
        calculateChroma(magnitudes, numBins);
        detectKey();
        calculateModeRatio();
        calculateDissonance(magnitudes, numBins);
    }

    /**
     * Get the 12-element chroma vector.
     */
    const std::array<float, 12>& getChroma() const { return smoothedChroma; }

    /**
     * Get the detected key (0-11, C to B).
     */
    int getDetectedKey() const { return detectedKey; }

    /**
     * Get the key name as a string.
     */
    const char* getKeyName() const
    {
        static const char* noteNames[] = {
            "C", "C#", "D", "D#", "E", "F",
            "F#", "G", "G#", "A", "A#", "B"
        };
        return noteNames[detectedKey];
    }

    /**
     * Check if the detected key is major.
     */
    bool isMajorKey() const { return isMajor; }

    /**
     * Get the key detection correlation (confidence 0-1).
     */
    float getKeyCorrelation() const { return keyCorrelation; }

    /**
     * Get the major/minor ratio (0=minor, 1=major).
     */
    float getModeRatio() const { return modeRatio; }

    /**
     * Get the dissonance level (0-1).
     */
    float getDissonanceLevel() const { return dissonanceLevel; }

private:
    void calculateChroma(const float* magnitudes, int numBins)
    {
        std::fill(chroma.begin(), chroma.end(), 0.0f);

        // Map FFT bins to chroma
        for (int k = 1; k < numBins; ++k) {
            float freq = static_cast<float>(k) * sampleRate / fftSize;

            // Skip very low and very high frequencies
            if (freq < 50.0f || freq > 5000.0f) continue;

            // Convert frequency to MIDI note number
            float midi = DSPConstants::freqToMidi(freq);

            // Map to chroma bin (0-11)
            int chromaBin = static_cast<int>(std::round(midi)) % 12;
            if (chromaBin < 0) chromaBin += 12;

            chroma[chromaBin] += magnitudes[k] * magnitudes[k];
        }

        // Normalize chroma
        float maxChroma = *std::max_element(chroma.begin(), chroma.end());
        if (maxChroma > DSPConstants::EPSILON) {
            for (float& c : chroma) {
                c /= maxChroma;
            }
        }

        // Apply temporal smoothing
        for (int i = 0; i < 12; ++i) {
            smoothedChroma[i] = 0.7f * smoothedChroma[i] + 0.3f * chroma[i];
        }
    }

    void detectKey()
    {
        float bestCorrelation = -1.0f;
        int bestKey = 0;
        bool bestIsMajor = true;

        // Test all 24 keys (12 major + 12 minor)
        for (int shift = 0; shift < 12; ++shift) {
            // Rotate chroma to test this key
            std::array<float, 12> rotated;
            for (int i = 0; i < 12; ++i) {
                rotated[i] = smoothedChroma[(i + shift) % 12];
            }

            // Test major key
            float corrMajor = pearsonCorrelation(rotated, DSPConstants::MAJOR_KEY_PROFILE);
            if (corrMajor > bestCorrelation) {
                bestCorrelation = corrMajor;
                bestKey = shift;
                bestIsMajor = true;
            }

            // Test minor key
            float corrMinor = pearsonCorrelation(rotated, DSPConstants::MINOR_KEY_PROFILE);
            if (corrMinor > bestCorrelation) {
                bestCorrelation = corrMinor;
                bestKey = shift;
                bestIsMajor = false;
            }
        }

        detectedKey = bestKey;
        isMajor = bestIsMajor;
        keyCorrelation = std::max(0.0f, bestCorrelation);
    }

    void calculateModeRatio()
    {
        // Use the third scale degree to estimate major/minor tendency
        int rootNote = detectedKey;
        int major3rd = (rootNote + 4) % 12;
        int minor3rd = (rootNote + 3) % 12;

        float majorEnergy = smoothedChroma[major3rd];
        float minorEnergy = smoothedChroma[minor3rd];

        float total = majorEnergy + minorEnergy + DSPConstants::EPSILON;
        modeRatio = majorEnergy / total;
    }

    void calculateDissonance(const float* magnitudes, int numBins)
    {
        // Simplified Plomp-Levelt roughness model
        // Find spectral peaks and calculate pairwise roughness

        // Find peaks (simplified - just look at local maxima above threshold)
        std::vector<std::pair<float, float>> peaks; // (frequency, amplitude)

        float threshold = 0.1f;
        for (int k = 2; k < numBins - 2; ++k) {
            if (magnitudes[k] > threshold &&
                magnitudes[k] > magnitudes[k - 1] &&
                magnitudes[k] > magnitudes[k + 1] &&
                magnitudes[k] > magnitudes[k - 2] &&
                magnitudes[k] > magnitudes[k + 2])
            {
                float freq = static_cast<float>(k) * sampleRate / fftSize;
                if (freq > 50.0f && freq < 5000.0f) {
                    peaks.push_back({freq, magnitudes[k]});
                }
            }
        }

        // Limit number of peaks to reduce computation
        if (peaks.size() > 20) {
            std::partial_sort(peaks.begin(), peaks.begin() + 20, peaks.end(),
                [](const auto& a, const auto& b) { return a.second > b.second; });
            peaks.resize(20);
        }

        // Calculate pairwise roughness
        float totalRoughness = 0.0f;

        for (size_t i = 0; i < peaks.size(); ++i) {
            for (size_t j = i + 1; j < peaks.size(); ++j) {
                float f1 = std::min(peaks[i].first, peaks[j].first);
                float f2 = std::max(peaks[i].first, peaks[j].first);
                float a1 = peaks[i].second;
                float a2 = peaks[j].second;

                // Critical bandwidth factor
                float s = 0.24f / (0.021f * f1 + 19.0f);
                float x = (f2 - f1) / (s * f1);

                // Plomp-Levelt roughness curve
                float roughness = std::exp(-3.5f * x) - std::exp(-5.75f * x);
                roughness = std::max(0.0f, roughness);

                totalRoughness += a1 * a2 * roughness;
            }
        }

        // Normalize to 0-1 range
        dissonanceLevel = std::min(totalRoughness * 10.0f, 1.0f);

        // Apply smoothing
        static float smoothedDissonance = 0.0f;
        smoothedDissonance = 0.8f * smoothedDissonance + 0.2f * dissonanceLevel;
        dissonanceLevel = smoothedDissonance;
    }

    template<size_t N>
    float pearsonCorrelation(const std::array<float, N>& x,
                             const std::array<float, N>& y) const
    {
        // Calculate means
        float meanX = std::accumulate(x.begin(), x.end(), 0.0f) / N;
        float meanY = std::accumulate(y.begin(), y.end(), 0.0f) / N;

        // Calculate correlation
        float sumXY = 0.0f, sumX2 = 0.0f, sumY2 = 0.0f;

        for (size_t i = 0; i < N; ++i) {
            float dx = x[i] - meanX;
            float dy = y[i] - meanY;
            sumXY += dx * dy;
            sumX2 += dx * dx;
            sumY2 += dy * dy;
        }

        float denominator = std::sqrt(sumX2 * sumY2);
        if (denominator < DSPConstants::EPSILON) {
            return 0.0f;
        }

        return sumXY / denominator;
    }

    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int fftSize = DSPConstants::FFT_SIZE;

    std::array<float, 12> chroma{};
    std::array<float, 12> smoothedChroma{};

    int detectedKey = 0;  // 0-11 (C to B)
    bool isMajor = true;
    float keyCorrelation = 0.0f;
    float modeRatio = 0.5f;
    float dissonanceLevel = 0.0f;
};

} // namespace LuminaMix
