#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include "pffft.h"
#include <array>
#include <vector>
#include <cmath>
#include <memory>

namespace LuminaMix {

/**
 * FFTAnalyzer
 *
 * Performs real-time FFT analysis including:
 * - 8-band frequency energy
 * - Spectral centroid (brightness)
 * - Spectral flux (change rate)
 * - Spectral flatness (tonality)
 * - Spectral rolloff
 */
class FFTAnalyzer
{
public:
    FFTAnalyzer()
    {
        // Initialize FFT setup
        fftSetup = pffft_new_setup(DSPConstants::FFT_SIZE, PFFFT_REAL);

        // Allocate aligned buffers
        inputBuffer = static_cast<float*>(pffft_aligned_malloc(DSPConstants::FFT_SIZE * sizeof(float)));
        outputBuffer = static_cast<float*>(pffft_aligned_malloc(DSPConstants::FFT_SIZE * sizeof(float)));
        workBuffer = static_cast<float*>(pffft_aligned_malloc(DSPConstants::FFT_SIZE * sizeof(float)));

        // Initialize Hann window
        for (int i = 0; i < DSPConstants::FFT_SIZE; ++i) {
            float phase = static_cast<float>(i) / static_cast<float>(DSPConstants::FFT_SIZE);
            hannWindow[i] = 0.5f * (1.0f - std::cos(2.0f * M_PI * phase));
        }

        reset();
    }

    ~FFTAnalyzer()
    {
        if (fftSetup) pffft_destroy_setup(fftSetup);
        if (inputBuffer) pffft_aligned_free(inputBuffer);
        if (outputBuffer) pffft_aligned_free(outputBuffer);
        if (workBuffer) pffft_aligned_free(workBuffer);
    }

    // Non-copyable
    FFTAnalyzer(const FFTAnalyzer&) = delete;
    FFTAnalyzer& operator=(const FFTAnalyzer&) = delete;

    /**
     * Prepare the analyzer for processing.
     * @param sampleRate The audio sample rate in Hz
     */
    void prepare(double sampleRate)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        reset();
    }

    /**
     * Reset the analyzer state.
     */
    void reset()
    {
        std::fill(inputBuffer, inputBuffer + DSPConstants::FFT_SIZE, 0.0f);
        std::fill(prevMagnitudes.begin(), prevMagnitudes.end(), 0.0f);
        writePosition = 0;
        frameReady = false;
    }

    /**
     * Push samples into the analyzer's ring buffer.
     * @param samples Input sample buffer
     * @param numSamples Number of samples
     * @return true if a new FFT frame is ready for analysis
     */
    bool pushSamples(const float* samples, int numSamples)
    {
        frameReady = false;

        for (int i = 0; i < numSamples; ++i) {
            inputBuffer[writePosition] = samples[i];
            writePosition++;

            if (writePosition >= DSPConstants::FFT_SIZE) {
                // Buffer full - perform FFT
                performFFT();
                frameReady = true;

                // Shift buffer by hop size for overlap
                std::copy(inputBuffer + DSPConstants::HOP_SIZE,
                          inputBuffer + DSPConstants::FFT_SIZE,
                          inputBuffer);
                writePosition = DSPConstants::FFT_SIZE - DSPConstants::HOP_SIZE;
            }
        }

        return frameReady;
    }

    /**
     * Check if a new FFT frame is ready.
     */
    bool isFrameReady() const { return frameReady; }

    /**
     * Get the 8-band energy values.
     */
    const std::array<float, DSPConstants::NUM_BANDS>& getBandEnergies() const
    {
        return bandEnergies;
    }

    /**
     * Get the spectral centroid (0-1 normalized brightness).
     */
    float getSpectralCentroid() const { return spectralCentroid; }

    /**
     * Get the spectral flux (change rate, 0-1 normalized).
     */
    float getSpectralFlux() const { return spectralFlux; }

    /**
     * Get the spectral flatness (0=tonal, 1=noisy).
     */
    float getSpectralFlatness() const { return spectralFlatness; }

    /**
     * Get the spectral rolloff frequency (Hz).
     */
    float getSpectralRolloff() const { return spectralRolloff; }

    /**
     * Get raw magnitude spectrum (read-only).
     */
    const std::array<float, DSPConstants::FFT_SIZE / 2>& getMagnitudes() const
    {
        return magnitudes;
    }

private:
    void performFFT()
    {
        // Apply Hann window
        for (int i = 0; i < DSPConstants::FFT_SIZE; ++i) {
            workBuffer[i] = inputBuffer[i] * hannWindow[i];
        }

        // Perform FFT
        pffft_transform_ordered(fftSetup, workBuffer, outputBuffer, nullptr, PFFFT_FORWARD);

        // Calculate magnitudes (output is [DC, R1, I1, R2, I2, ..., Nyquist])
        // For real FFT, pffft stores: DC, real/imag pairs, Nyquist
        magnitudes[0] = std::abs(outputBuffer[0]); // DC

        for (int i = 1; i < DSPConstants::FFT_SIZE / 2; ++i) {
            float real = outputBuffer[2 * i];
            float imag = outputBuffer[2 * i + 1];
            magnitudes[i] = std::sqrt(real * real + imag * imag);
        }

        // Calculate features
        calculateBandEnergies();
        calculateSpectralCentroid();
        calculateSpectralFlux();
        calculateSpectralFlatness();
        calculateSpectralRolloff();

        // Store current magnitudes for flux calculation
        prevMagnitudes = magnitudes;
    }

    void calculateBandEnergies()
    {
        for (int band = 0; band < DSPConstants::NUM_BANDS; ++band) {
            const auto& def = DSPConstants::BAND_DEFINITIONS[band];
            float energy = 0.0f;
            int count = 0;

            for (int k = def.binStart; k < def.binEnd && k < DSPConstants::FFT_SIZE / 2; ++k) {
                energy += magnitudes[k] * magnitudes[k];
                count++;
            }

            if (count > 0) {
                energy /= static_cast<float>(count);
            }

            // Apply A-weighting
            energy *= DSPConstants::A_WEIGHT_COEFFICIENTS[band];

            // Convert to normalized level (0-1)
            float db = 10.0f * std::log10(energy + DSPConstants::EPSILON);
            bandEnergies[band] = DSPConstants::normalize(db, DSPConstants::DB_FLOOR, 0.0f);
        }
    }

    void calculateSpectralCentroid()
    {
        float weightedSum = 0.0f;
        float magnitudeSum = 0.0f;

        for (int k = 1; k < DSPConstants::FFT_SIZE / 2; ++k) {
            float freq = static_cast<float>(k) * sampleRate / DSPConstants::FFT_SIZE;
            weightedSum += freq * magnitudes[k];
            magnitudeSum += magnitudes[k];
        }

        float centroidHz = (magnitudeSum > DSPConstants::EPSILON)
            ? weightedSum / magnitudeSum
            : 0.0f;

        // Normalize to 0-1 (20 Hz to Nyquist)
        spectralCentroid = DSPConstants::normalize(centroidHz, 20.0f, sampleRate / 2.0f);

        // Apply smoothing
        static float smoothedCentroid = 0.0f;
        smoothedCentroid = DSPConstants::CENTROID_SMOOTHING * smoothedCentroid +
                           (1.0f - DSPConstants::CENTROID_SMOOTHING) * spectralCentroid;
        spectralCentroid = smoothedCentroid;
    }

    void calculateSpectralFlux()
    {
        float flux = 0.0f;

        for (int k = 1; k < DSPConstants::FFT_SIZE / 2; ++k) {
            float diff = magnitudes[k] - prevMagnitudes[k];
            // Half-wave rectification (only positive changes)
            if (diff > 0.0f) {
                flux += diff * diff;
            }
        }

        // Normalize
        flux /= static_cast<float>(DSPConstants::FFT_SIZE / 2);
        spectralFlux = std::min(flux * 100.0f, 1.0f);  // Scale for typical values
    }

    void calculateSpectralFlatness()
    {
        float logSum = 0.0f;
        float linearSum = 0.0f;
        int count = 0;

        for (int k = 1; k < DSPConstants::FFT_SIZE / 2; ++k) {
            if (magnitudes[k] > DSPConstants::EPSILON) {
                logSum += std::log(magnitudes[k] + DSPConstants::EPSILON);
                linearSum += magnitudes[k];
                count++;
            }
        }

        if (count > 0 && linearSum > DSPConstants::EPSILON) {
            float geometricMean = std::exp(logSum / static_cast<float>(count));
            float arithmeticMean = linearSum / static_cast<float>(count);
            spectralFlatness = geometricMean / arithmeticMean;
        } else {
            spectralFlatness = 0.0f;
        }
    }

    void calculateSpectralRolloff()
    {
        // Find frequency containing 85% of spectral energy
        float totalEnergy = 0.0f;
        for (int k = 1; k < DSPConstants::FFT_SIZE / 2; ++k) {
            totalEnergy += magnitudes[k] * magnitudes[k];
        }

        float threshold = totalEnergy * DSPConstants::SPECTRAL_ROLLOFF_THRESHOLD;
        float cumulativeEnergy = 0.0f;
        int rolloffBin = DSPConstants::FFT_SIZE / 2 - 1;

        for (int k = 1; k < DSPConstants::FFT_SIZE / 2; ++k) {
            cumulativeEnergy += magnitudes[k] * magnitudes[k];
            if (cumulativeEnergy >= threshold) {
                rolloffBin = k;
                break;
            }
        }

        spectralRolloff = static_cast<float>(rolloffBin) * sampleRate / DSPConstants::FFT_SIZE;
    }

    // FFT setup and buffers
    PFFFT_Setup* fftSetup = nullptr;
    float* inputBuffer = nullptr;
    float* outputBuffer = nullptr;
    float* workBuffer = nullptr;

    // Hann window
    std::array<float, DSPConstants::FFT_SIZE> hannWindow{};

    // Magnitude spectrum
    std::array<float, DSPConstants::FFT_SIZE / 2> magnitudes{};
    std::array<float, DSPConstants::FFT_SIZE / 2> prevMagnitudes{};

    // Analysis results
    std::array<float, DSPConstants::NUM_BANDS> bandEnergies{};
    float spectralCentroid = 0.0f;
    float spectralFlux = 0.0f;
    float spectralFlatness = 0.0f;
    float spectralRolloff = 0.0f;

    // State
    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int writePosition = 0;
    bool frameReady = false;
};

} // namespace LuminaMix
