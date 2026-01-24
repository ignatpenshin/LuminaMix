#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "common/Types.h"
#include "common/Constants.h"
#include "analysis/AnalysisEngine.h"
#include "mood/MoodClassifier.h"
#include "output/OutputRouter.h"
#include <memory>
#include <atomic>

namespace LuminaMix {

//==============================================================================
/**
 * LuminaMix Audio Processor
 *
 * Audio-reactive stage lighting VST plugin that analyzes music in real-time
 * and generates intelligent lighting control signals.
 */
class LuminaMixProcessor : public juce::AudioProcessor
{
public:
    //==========================================================================
    LuminaMixProcessor();
    ~LuminaMixProcessor() override;

    //==========================================================================
    // AudioProcessor interface
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    // Editor
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==========================================================================
    // Plugin info
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==========================================================================
    // Programs (presets)
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    //==========================================================================
    // State persistence
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    //==========================================================================
    // Public accessors for UI

    OperatingMode getOperatingMode() const { return operatingMode; }
    void setOperatingMode(OperatingMode mode) { operatingMode = mode; }

    // Thread-safe accessors for UI (copy to local variables)
    FeatureVector getFeatureVector() const;
    MoodState getMoodState() const;
    LightingParams getLightingParams() const;

    // Configuration
    OutputRouter& getOutputRouter() { return outputRouter; }
    const OutputRouter& getOutputRouter() const { return outputRouter; }

    MoodClassifier& getMoodClassifier() { return moodClassifier; }
    const MoodClassifier& getMoodClassifier() const { return moodClassifier; }

    // Manual BPM override
    void setBpm(float bpm);
    bool isBpmOverrideEnabled() const { return bpmOverrideEnabled.load(); }
    void setBpmOverrideEnabled(bool enabled) { bpmOverrideEnabled.store(enabled); }

    // Obsidian integration
    static void openObsidianNotes();

private:
    //==========================================================================
    // Operating mode
    OperatingMode operatingMode = OperatingMode::MasterBus;

    // Core processing modules
    AnalysisEngine analysisEngine;
    MoodClassifier moodClassifier;
    OutputRouter outputRouter;

    // Current state (updated from audio thread, read by UI)
    FeatureVector currentFeatures;
    MoodState currentMood;
    LightingParams currentLighting;

    // Atomic state for thread-safe UI access
    AtomicMoodState atomicMoodState;

    // Processing state
    double currentSampleRate = DSPConstants::DEFAULT_SAMPLE_RATE;
    int currentBlockSize = 512;

    // BPM override
    std::atomic<bool> bpmOverrideEnabled{false};
    std::atomic<float> bpmOverrideValue{120.0f};

    // Frame counter for output rate limiting
    int frameCounter = 0;
    float framesPerOutput = 0.0f;

    // Mutex for state access (only for non-atomic complex types)
    mutable juce::SpinLock stateLock;

    //==========================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LuminaMixProcessor)
};

} // namespace LuminaMix
