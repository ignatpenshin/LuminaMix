#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include "output/MIDIOutput.h"
#include "output/ArtNetOutput.h"
#include "output/sACNOutput.h"
#include "output/OSCOutput.h"
#include <chrono>
#include <memory>

namespace LuminaMix {

/**
 * OutputRouter
 *
 * Coordinates all output protocols (MIDI, Art-Net, sACN, OSC) and
 * manages timing to maintain 40 Hz output rate.
 */
class OutputRouter
{
public:
    /**
     * Master configuration for all outputs.
     */
    struct Config {
        bool midiEnabled = true;
        bool artnetEnabled = false;
        bool sacnEnabled = false;
        bool oscEnabled = false;

        float outputRateHz = DSPConstants::OUTPUT_RATE_HZ;  // 40 Hz default

        MIDIOutput::Config midiConfig;
        ArtNetOutput::Config artnetConfig;
        sACNOutput::Config sacnConfig;
        OSCOutput::Config oscConfig;
    };

    OutputRouter()
        : artnetOutput(std::make_unique<ArtNetOutput>()),
          sacnOutput(std::make_unique<sACNOutput>()),
          oscOutput(std::make_unique<OSCOutput>())
    {
    }

    /**
     * Set the master configuration.
     */
    void setConfig(const Config& cfg)
    {
        config = cfg;

        // Update individual outputs
        config.midiConfig.enabled = cfg.midiEnabled;
        midiOutput.setConfig(config.midiConfig);

        config.artnetConfig.enabled = cfg.artnetEnabled;
        artnetOutput->setConfig(config.artnetConfig);

        config.sacnConfig.enabled = cfg.sacnEnabled;
        sacnOutput->setConfig(config.sacnConfig);

        config.oscConfig.enabled = cfg.oscEnabled;
        oscOutput->setConfig(config.oscConfig);

        // Calculate output interval
        outputIntervalMs = 1000.0f / config.outputRateHz;
    }

    /**
     * Get the current configuration.
     */
    const Config& getConfig() const { return config; }

    /**
     * Reset all outputs.
     */
    void reset()
    {
        midiOutput.reset();
        lastOutputTime = std::chrono::steady_clock::now();
    }

    /**
     * Check if it's time to send output.
     * Call this from the audio thread to rate-limit network output.
     */
    bool shouldSendOutput()
    {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - lastOutputTime).count();

        if (elapsed >= static_cast<long>(outputIntervalMs)) {
            lastOutputTime = now;
            return true;
        }

        return false;
    }

    /**
     * Send all enabled outputs.
     *
     * @param mood Current mood state
     * @param features Current feature vector
     * @param lighting Current lighting parameters
     * @param midiBuffer JUCE MIDI buffer for MIDI output
     * @param sampleOffset Sample offset for MIDI timing
     */
    void send(const MoodState& mood,
              const FeatureVector& features,
              const LightingParams& lighting,
              juce::MidiBuffer& midiBuffer,
              int sampleOffset = 0)
    {
        // MIDI output (always available, goes through DAW)
        if (config.midiEnabled) {
            midiOutput.generate(mood, features, lighting, midiBuffer, sampleOffset);
        }

        // Network outputs (rate-limited)
        if (shouldSendOutput()) {
            sendNetworkOutputs(mood, features, lighting);
        }
    }

    /**
     * Send network outputs immediately (bypasses rate limiting).
     * Use this for real-time threads that handle their own timing.
     */
    void sendNetworkOutputs(const MoodState& mood,
                            const FeatureVector& features,
                            const LightingParams& lighting)
    {
        if (config.artnetEnabled) {
            artnetOutput->send(mood, features, lighting);
        }

        if (config.sacnEnabled) {
            sacnOutput->send(mood, features, lighting);
        }

        if (config.oscEnabled) {
            oscOutput->send(mood, features, lighting);
        }
    }

    /**
     * Generate MIDI clock (call from audio thread).
     */
    void generateMidiClock(float bpm, int numSamples, double sampleRate,
                           juce::MidiBuffer& midiBuffer)
    {
        if (config.midiEnabled && config.midiConfig.sendClock) {
            midiOutput.generateClock(bpm, numSamples, sampleRate, midiBuffer);
        }
    }

    // Direct access to individual outputs for advanced configuration
    MIDIOutput& getMIDIOutput() { return midiOutput; }
    ArtNetOutput& getArtNetOutput() { return *artnetOutput; }
    sACNOutput& getsACNOutput() { return *sacnOutput; }
    OSCOutput& getOSCOutput() { return *oscOutput; }

    const MIDIOutput& getMIDIOutput() const { return midiOutput; }
    const ArtNetOutput& getArtNetOutput() const { return *artnetOutput; }
    const sACNOutput& getsACNOutput() const { return *sacnOutput; }
    const OSCOutput& getOSCOutput() const { return *oscOutput; }

    /**
     * Enable/disable MIDI output.
     */
    void setMidiEnabled(bool enabled)
    {
        config.midiEnabled = enabled;
        config.midiConfig.enabled = enabled;
        midiOutput.setConfig(config.midiConfig);
    }

    /**
     * Enable/disable Art-Net output.
     */
    void setArtNetEnabled(bool enabled)
    {
        config.artnetEnabled = enabled;
        config.artnetConfig.enabled = enabled;
        artnetOutput->setConfig(config.artnetConfig);
    }

    /**
     * Enable/disable sACN output.
     */
    void setsACNEnabled(bool enabled)
    {
        config.sacnEnabled = enabled;
        config.sacnConfig.enabled = enabled;
        sacnOutput->setConfig(config.sacnConfig);
    }

    /**
     * Enable/disable OSC output.
     */
    void setOSCEnabled(bool enabled)
    {
        config.oscEnabled = enabled;
        config.oscConfig.enabled = enabled;
        oscOutput->setConfig(config.oscConfig);
    }

    /**
     * Set Art-Net target IP and universe.
     */
    void setArtNetTarget(const juce::String& ip, int universe = 0)
    {
        config.artnetConfig.targetIP = ip;
        config.artnetConfig.universe = universe;
        artnetOutput->setConfig(config.artnetConfig);
    }

    /**
     * Set sACN universe.
     */
    void setsACNUniverse(int universe)
    {
        config.sacnConfig.universe = universe;
        sacnOutput->setConfig(config.sacnConfig);
    }

    /**
     * Set OSC target IP and port.
     */
    void setOSCTarget(const std::string& ip, int port)
    {
        config.oscConfig.targetIP = ip;
        config.oscConfig.targetPort = port;
        oscOutput->setConfig(config.oscConfig);
    }

private:
    Config config;

    // Output modules
    MIDIOutput midiOutput;
    std::unique_ptr<ArtNetOutput> artnetOutput;
    std::unique_ptr<sACNOutput> sacnOutput;
    std::unique_ptr<OSCOutput> oscOutput;

    // Rate limiting
    float outputIntervalMs = DSPConstants::OUTPUT_INTERVAL_MS;
    std::chrono::steady_clock::time_point lastOutputTime;
};

} // namespace LuminaMix
