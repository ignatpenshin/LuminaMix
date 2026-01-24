#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include "analysis/EnvelopeFollower.h"
#include "analysis/FFTAnalyzer.h"
#include "analysis/TransientDetector.h"
#include "analysis/BPMTracker.h"
#include "analysis/HarmonicAnalyzer.h"
#include <memory>

namespace LuminaMix {

/**
 * AnalysisEngine
 *
 * Central DSP analysis module that coordinates all analyzers and produces
 * a unified FeatureVector output. This is the main interface for audio
 * analysis in LuminaMix.
 */
class AnalysisEngine
{
public:
    AnalysisEngine()
        : fftAnalyzer(std::make_unique<FFTAnalyzer>())
    {
    }

    ~AnalysisEngine() = default;

    // Non-copyable
    AnalysisEngine(const AnalysisEngine&) = delete;
    AnalysisEngine& operator=(const AnalysisEngine&) = delete;

    /**
     * Prepare all analyzers for processing.
     * @param sampleRate Audio sample rate in Hz
     * @param blockSize Maximum expected block size
     */
    void prepare(double sampleRate, int blockSize)
    {
        this->sampleRate = static_cast<float>(sampleRate);
        this->blockSize = blockSize;

        envelopeFollower.prepare(sampleRate);
        fftAnalyzer->prepare(sampleRate);
        transientDetector.prepare(sampleRate, DSPConstants::HOP_SIZE);
        bpmTracker.prepare(sampleRate, DSPConstants::HOP_SIZE);
        harmonicAnalyzer.prepare(sampleRate, DSPConstants::FFT_SIZE);
    }

    /**
     * Reset all analyzer states.
     */
    void reset()
    {
        envelopeFollower.reset();
        fftAnalyzer->reset();
        transientDetector.reset();
        bpmTracker.reset();
        harmonicAnalyzer.reset();
        featureVector = FeatureVector();
    }

    /**
     * Process a stereo audio block.
     * @param left Left channel samples
     * @param right Right channel samples
     * @param numSamples Number of samples per channel
     */
    void processBlock(const float* left, const float* right, int numSamples)
    {
        // Mix to mono for analysis
        monoBuffer.resize(static_cast<size_t>(numSamples));
        for (int i = 0; i < numSamples; ++i) {
            monoBuffer[i] = (left[i] + right[i]) * 0.5f;
        }

        // Process envelope
        envelopeFollower.processBlockStereo(left, right, numSamples);

        // Push to FFT analyzer
        bool newFrame = fftAnalyzer->pushSamples(monoBuffer.data(), numSamples);

        if (newFrame) {
            // FFT frame ready - process spectral features
            processSpectralFrame();
        }

        // Update feature vector with envelope data
        updateEnvelopeFeatures();
    }

    /**
     * Process a mono audio block.
     * @param samples Mono samples
     * @param numSamples Number of samples
     */
    void processBlockMono(const float* samples, int numSamples)
    {
        envelopeFollower.processBlock(samples, numSamples);
        bool newFrame = fftAnalyzer->pushSamples(samples, numSamples);

        if (newFrame) {
            processSpectralFrame();
        }

        updateEnvelopeFeatures();
    }

    /**
     * Get the current feature vector.
     */
    const FeatureVector& getFeatureVector() const { return featureVector; }

    /**
     * Set the BPM manually (useful for DAW sync).
     */
    void setBpm(float bpm) { bpmTracker.setBpm(bpm); }

    /**
     * Set the transient detection sensitivity.
     * @param sensitivity Threshold multiplier (higher = less sensitive)
     */
    void setTransientSensitivity(float sensitivity)
    {
        transientDetector.setSensitivity(sensitivity);
    }

    // Direct access to individual analyzers (for advanced use)
    const EnvelopeFollower& getEnvelopeFollower() const { return envelopeFollower; }
    const FFTAnalyzer& getFFTAnalyzer() const { return *fftAnalyzer; }
    const TransientDetector& getTransientDetector() const { return transientDetector; }
    const BPMTracker& getBPMTracker() const { return bpmTracker; }
    const HarmonicAnalyzer& getHarmonicAnalyzer() const { return harmonicAnalyzer; }

private:
    void processSpectralFrame()
    {
        // Get band energies
        const auto& bands = fftAnalyzer->getBandEnergies();
        std::copy(bands.begin(), bands.end(), featureVector.bandEnergy.begin());

        // Spectral features
        featureVector.spectralCentroid = fftAnalyzer->getSpectralCentroid();
        featureVector.spectralFlux = fftAnalyzer->getSpectralFlux();
        featureVector.spectralFlatness = fftAnalyzer->getSpectralFlatness();
        featureVector.spectralRolloff = fftAnalyzer->getSpectralRolloff();

        // Transient detection
        float lowEnergy = (bands[0] + bands[1]) * 0.5f;  // Sub-bass + Bass
        float midEnergy = (bands[2] + bands[3]) * 0.5f;  // Low-Mid + Mid
        float highEnergy = (bands[4] + bands[5] + bands[6]) / 3.0f;  // Upper-Mid + Presence + Brilliance

        transientDetector.process(featureVector.spectralFlux, lowEnergy, midEnergy, highEnergy);

        featureVector.transientDetected = transientDetector.isTransientDetected();
        featureVector.transientStrength = transientDetector.getTransientStrength();

        // BPM tracking - use spectral flux as onset detection function
        float odfValue = featureVector.spectralFlux;
        if (featureVector.transientDetected) {
            odfValue = std::max(odfValue, featureVector.transientStrength);
        }
        bpmTracker.process(odfValue);

        featureVector.bpm = bpmTracker.getBpm();
        featureVector.bpmConfidence = bpmTracker.getConfidence();
        featureVector.beatPhase = bpmTracker.getBeatPhase();
        featureVector.barPhase = bpmTracker.getBarPhase();
        featureVector.beatDetected = bpmTracker.isBeatDetected();
        featureVector.downbeatDetected = bpmTracker.isDownbeatDetected();

        // Harmonic analysis
        const auto& magnitudes = fftAnalyzer->getMagnitudes();
        harmonicAnalyzer.analyze(magnitudes.data(), static_cast<int>(magnitudes.size()));

        const auto& chroma = harmonicAnalyzer.getChroma();
        std::copy(chroma.begin(), chroma.end(), featureVector.chroma.begin());

        featureVector.detectedKey = harmonicAnalyzer.getDetectedKey();
        featureVector.isMajorKey = harmonicAnalyzer.isMajorKey();
        featureVector.keyConfidence = harmonicAnalyzer.getKeyCorrelation();
        featureVector.modeRatio = harmonicAnalyzer.getModeRatio();
        featureVector.dissonanceLevel = harmonicAnalyzer.getDissonanceLevel();

        // Calculate high-frequency content for percussive detection
        featureVector.highFreqContent = calculateHighFreqContent(magnitudes);
    }

    void updateEnvelopeFeatures()
    {
        featureVector.rmsLevel = envelopeFollower.getRmsLevelDb();
        featureVector.rmsNormalized = envelopeFollower.getRmsNormalized();
        featureVector.peakLevel = envelopeFollower.getPeakLevelDb();
    }

    float calculateHighFreqContent(const std::array<float, DSPConstants::FFT_SIZE / 2>& magnitudes)
    {
        float hfc = 0.0f;
        int numBins = DSPConstants::FFT_SIZE / 2;

        for (int k = 1; k < numBins; ++k) {
            hfc += static_cast<float>(k * k) * magnitudes[k] * magnitudes[k];
        }

        // Normalize
        return std::min(hfc / 1e8f, 1.0f);
    }

    // Individual analyzers
    EnvelopeFollower envelopeFollower;
    std::unique_ptr<FFTAnalyzer> fftAnalyzer;
    TransientDetector transientDetector;
    BPMTracker bpmTracker;
    HarmonicAnalyzer harmonicAnalyzer;

    // Output
    FeatureVector featureVector;

    // State
    float sampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int blockSize = 512;
    std::vector<float> monoBuffer;
};

} // namespace LuminaMix
