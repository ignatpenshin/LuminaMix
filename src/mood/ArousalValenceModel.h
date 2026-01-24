#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <cmath>
#include <algorithm>

namespace LuminaMix {

/**
 * ArousalValenceModel
 *
 * Maps audio features to arousal-valence space based on Russell's
 * Circumplex Model of affect. Uses weighted feature combinations
 * to estimate emotional dimensions.
 */
class ArousalValenceModel
{
public:
    /**
     * Configuration for feature-to-emotion mapping.
     */
    struct Weights {
        // Arousal weights (energy, activation)
        float energyWeight = DSPConstants::MoodWeights::ENERGY_WEIGHT;
        float tempoWeight = DSPConstants::MoodWeights::TEMPO_WEIGHT;
        float fluxWeight = DSPConstants::MoodWeights::FLUX_WEIGHT;
        float hfcWeight = DSPConstants::MoodWeights::HFC_WEIGHT;
        float densityWeight = DSPConstants::MoodWeights::DENSITY_WEIGHT;

        // Valence weights (positive/negative affect)
        float modeWeight = DSPConstants::MoodWeights::MODE_WEIGHT;
        float brightnessWeight = DSPConstants::MoodWeights::BRIGHTNESS_WEIGHT;
        float harmonyWeight = DSPConstants::MoodWeights::HARMONY_WEIGHT;
        float registerWeight = DSPConstants::MoodWeights::REGISTER_WEIGHT;
        float stabilityWeight = DSPConstants::MoodWeights::STABILITY_WEIGHT;

        // Overall sensitivity
        float arousalSensitivity = 1.0f;
        float valenceSensitivity = 1.0f;
    };

    ArousalValenceModel() = default;

    /**
     * Set the mapping weights.
     */
    void setWeights(const Weights& w) { weights = w; }

    /**
     * Get the current weights.
     */
    const Weights& getWeights() const { return weights; }

    /**
     * Calculate arousal from feature vector.
     *
     * Arousal = weighted sum of:
     * - Energy (RMS level)
     * - Tempo (BPM)
     * - Spectral flux (change rate)
     * - High-frequency content
     * - Transient density
     *
     * @param features The feature vector from audio analysis
     * @return Arousal value (0-1)
     */
    float calculateArousal(const FeatureVector& features) const
    {
        // Energy component (RMS normalized to 0-1)
        float aEnergy = features.rmsNormalized;

        // Tempo component (normalized from 60-180 BPM range)
        float aTempo = DSPConstants::normalize(features.bpm, 60.0f, 180.0f);

        // Spectral flux component (already 0-1)
        float aFlux = features.spectralFlux;

        // High-frequency content component
        float aHfc = features.highFreqContent;

        // Transient density - estimate from recent transient activity
        float aDensity = features.transientDetected ? features.transientStrength : 0.0f;
        // Smooth density over time (handled externally)

        // Weighted sum
        float arousal = weights.energyWeight * aEnergy +
                        weights.tempoWeight * aTempo +
                        weights.fluxWeight * aFlux +
                        weights.hfcWeight * aHfc +
                        weights.densityWeight * aDensity;

        // Apply sensitivity
        arousal = std::pow(arousal, 1.0f / weights.arousalSensitivity);

        return std::clamp(arousal, 0.0f, 1.0f);
    }

    /**
     * Calculate valence from feature vector.
     *
     * Valence = weighted sum of:
     * - Mode (major vs minor)
     * - Brightness (spectral centroid)
     * - Harmony (consonance)
     * - Register (pitch height)
     * - Stability (tempo consistency)
     *
     * @param features The feature vector from audio analysis
     * @param bpmStability The BPM stability metric (0-1)
     * @return Valence value (0-1)
     */
    float calculateValence(const FeatureVector& features, float bpmStability = 0.5f) const
    {
        // Mode component (major = positive, minor = negative)
        float vMode = features.modeRatio;

        // Brightness component (spectral centroid, already 0-1)
        float vBrightness = features.spectralCentroid;

        // Harmony component (inverse of dissonance)
        float vHarmony = 1.0f - features.dissonanceLevel;

        // Register component - estimate from chroma energy distribution
        float vRegister = estimateRegister(features);

        // Stability component
        float vStability = bpmStability;

        // Weighted sum
        float valence = weights.modeWeight * vMode +
                        weights.brightnessWeight * vBrightness +
                        weights.harmonyWeight * vHarmony +
                        weights.registerWeight * vRegister +
                        weights.stabilityWeight * vStability;

        // Apply sensitivity
        valence = std::pow(valence, 1.0f / weights.valenceSensitivity);

        return std::clamp(valence, 0.0f, 1.0f);
    }

    /**
     * Map arousal and valence to mood quadrant.
     */
    static MoodQuadrant getQuadrant(float arousal, float valence)
    {
        if (arousal >= 0.5f && valence >= 0.5f) return MoodQuadrant::Euphoric;
        if (arousal >= 0.5f && valence < 0.5f) return MoodQuadrant::Aggressive;
        if (arousal < 0.5f && valence >= 0.5f) return MoodQuadrant::Chill;
        return MoodQuadrant::Melancholic;
    }

    /**
     * Calculate confidence in the mood classification.
     *
     * @param features Feature vector
     * @param arousal Calculated arousal
     * @param valence Calculated valence
     * @return Confidence value (0-1)
     */
    float calculateConfidence(const FeatureVector& features,
                              float arousal, float valence) const
    {
        // Confidence factors:
        // 1. RMS stability (consistent energy = higher confidence)
        float cEnergy = features.rmsNormalized > 0.1f ? 0.8f : 0.3f;

        // 2. BPM confidence
        float cTempo = features.bpmConfidence;

        // 3. Key correlation
        float cKey = features.keyConfidence;

        // 4. Distance from center (extremes = more confident)
        float distFromCenter = std::sqrt(std::pow(arousal - 0.5f, 2) +
                                         std::pow(valence - 0.5f, 2));
        float cExtreme = distFromCenter * std::sqrt(2.0f);  // Normalize to 0-1

        // Average confidence factors
        return (cEnergy + cTempo + cKey + cExtreme) / 4.0f;
    }

private:
    float estimateRegister(const FeatureVector& features) const
    {
        // Estimate pitch register from chroma distribution
        // Higher chroma bins generally indicate higher register

        // Weight higher notes more in this simple heuristic
        float weightedSum = 0.0f;
        float totalEnergy = 0.0f;

        for (int i = 0; i < 12; ++i) {
            float weight = static_cast<float>(i) / 11.0f;  // 0 to 1
            weightedSum += features.chroma[i] * weight;
            totalEnergy += features.chroma[i];
        }

        if (totalEnergy > DSPConstants::EPSILON) {
            return weightedSum / totalEnergy;
        }

        return 0.5f;  // Default to middle
    }

    Weights weights;
};

} // namespace LuminaMix
