#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include "osc/OscOutboundPacketStream.h"
#include "ip/UdpSocket.h"
#include <memory>
#include <array>

namespace LuminaMix {

/**
 * OSCOutput
 *
 * Sends lighting and analysis data via OSC protocol.
 * Uses the /lumina/* namespace.
 */
class OSCOutput
{
public:
    /**
     * Configuration for OSC output.
     */
    struct Config {
        bool enabled = false;
        std::string targetIP = "127.0.0.1";
        int targetPort = DSPConstants::OSC::DEFAULT_PORT;
        bool bundleMode = true;  // Send as OSC bundle vs individual messages
    };

    OSCOutput() = default;

    ~OSCOutput()
    {
        close();
    }

    /**
     * Set the configuration.
     */
    void setConfig(const Config& cfg)
    {
        bool needReconnect = (config.targetIP != cfg.targetIP ||
                              config.targetPort != cfg.targetPort);
        config = cfg;

        if (config.enabled) {
            if (needReconnect || !isOpen) {
                close();
                open();
            }
        } else {
            close();
        }
    }

    /**
     * Get the configuration.
     */
    const Config& getConfig() const { return config; }

    /**
     * Open the connection.
     */
    bool open()
    {
        if (isOpen) return true;

        try {
            socket = std::make_unique<UdpTransmitSocket>(
                IpEndpointName(config.targetIP.c_str(), config.targetPort));
            isOpen = true;
            return true;
        } catch (...) {
            socket.reset();
            return false;
        }
    }

    /**
     * Close the connection.
     */
    void close()
    {
        socket.reset();
        isOpen = false;
    }

    /**
     * Send lighting parameters as OSC messages.
     *
     * @param mood Current mood state
     * @param features Current feature vector
     * @param lighting Current lighting parameters
     */
    void send(const MoodState& mood,
              const FeatureVector& features,
              const LightingParams& lighting)
    {
        if (!config.enabled || !isOpen || !socket) return;

        if (config.bundleMode) {
            sendBundle(mood, features, lighting);
        } else {
            sendIndividual(mood, features, lighting);
        }
    }

private:
    static constexpr int BUFFER_SIZE = 4096;

    void sendBundle(const MoodState& mood,
                    const FeatureVector& features,
                    const LightingParams& lighting)
    {
        char buffer[BUFFER_SIZE];
        osc::OutboundPacketStream p(buffer, BUFFER_SIZE);

        p << osc::BeginBundle();  // Default timeTag=1 means "immediately"

        // Master controls
        p << osc::BeginMessage("/lumina/master/intensity")
          << lighting.intensity << osc::EndMessage;

        p << osc::BeginMessage("/lumina/master/color")
          << lighting.colorHSV.h << lighting.colorHSV.s << lighting.colorHSV.v
          << osc::EndMessage;

        p << osc::BeginMessage("/lumina/master/rgb")
          << lighting.colorRGB.r << lighting.colorRGB.g << lighting.colorRGB.b
          << osc::EndMessage;

        p << osc::BeginMessage("/lumina/master/movement")
          << lighting.movementSpeed << osc::EndMessage;

        p << osc::BeginMessage("/lumina/master/strobe")
          << lighting.strobeRate << osc::EndMessage;

        // Mood
        p << osc::BeginMessage("/lumina/mood/arousal")
          << mood.arousal << osc::EndMessage;

        p << osc::BeginMessage("/lumina/mood/valence")
          << mood.valence << osc::EndMessage;

        p << osc::BeginMessage("/lumina/mood/quadrant")
          << static_cast<int>(mood.quadrant) << osc::EndMessage;

        p << osc::BeginMessage("/lumina/mood/confidence")
          << mood.confidence << osc::EndMessage;

        p << osc::BeginMessage("/lumina/mood/name")
          << moodQuadrantToString(mood.quadrant) << osc::EndMessage;

        // Analysis
        p << osc::BeginMessage("/lumina/analysis/rms")
          << features.rmsNormalized << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/peak")
          << DSPConstants::dbToLinear(features.peakLevel) << osc::EndMessage;

        // Send bands as array
        p << osc::BeginMessage("/lumina/analysis/bands");
        for (int i = 0; i < 8; ++i) {
            p << features.bandEnergy[i];
        }
        p << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/centroid")
          << features.spectralCentroid << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/flux")
          << features.spectralFlux << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/bpm")
          << features.bpm << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/beat_phase")
          << features.beatPhase << osc::EndMessage;

        p << osc::BeginMessage("/lumina/analysis/bar_phase")
          << features.barPhase << osc::EndMessage;

        // Triggers (send only when active)
        if (lighting.beatTrigger) {
            p << osc::BeginMessage("/lumina/trigger/beat")
              << lighting.beatVelocity << osc::EndMessage;
        }

        if (lighting.downbeatTrigger) {
            p << osc::BeginMessage("/lumina/trigger/downbeat")
              << 1.0f << osc::EndMessage;
        }

        if (lighting.kickTrigger) {
            p << osc::BeginMessage("/lumina/trigger/kick")
              << lighting.kickVelocity << osc::EndMessage;
        }

        if (lighting.snareTrigger) {
            p << osc::BeginMessage("/lumina/trigger/snare")
              << lighting.snareVelocity << osc::EndMessage;
        }

        if (lighting.dropTrigger) {
            p << osc::BeginMessage("/lumina/trigger/drop")
              << osc::EndMessage;
        }

        if (lighting.buildUpProgress > 0.1f) {
            p << osc::BeginMessage("/lumina/trigger/buildup")
              << lighting.buildUpProgress << osc::EndMessage;
        }

        p << osc::EndBundle;

        socket->Send(p.Data(), p.Size());
    }

    void sendIndividual(const MoodState& mood,
                        const FeatureVector& features,
                        const LightingParams& lighting)
    {
        char buffer[BUFFER_SIZE];

        // Send key values as individual messages
        sendFloat("/lumina/master/intensity", lighting.intensity, buffer);
        sendFloat("/lumina/mood/arousal", mood.arousal, buffer);
        sendFloat("/lumina/mood/valence", mood.valence, buffer);
        sendFloat("/lumina/analysis/bpm", features.bpm, buffer);
        sendFloat("/lumina/analysis/beat_phase", features.beatPhase, buffer);

        // Triggers
        if (lighting.beatTrigger) {
            sendFloat("/lumina/trigger/beat", lighting.beatVelocity, buffer);
        }
        if (lighting.dropTrigger) {
            sendTrigger("/lumina/trigger/drop", buffer);
        }
    }

    void sendFloat(const char* address, float value, char* buffer)
    {
        osc::OutboundPacketStream p(buffer, BUFFER_SIZE);
        p << osc::BeginMessage(address) << value << osc::EndMessage;
        socket->Send(p.Data(), p.Size());
    }

    void sendTrigger(const char* address, char* buffer)
    {
        osc::OutboundPacketStream p(buffer, BUFFER_SIZE);
        p << osc::BeginMessage(address) << osc::EndMessage;
        socket->Send(p.Data(), p.Size());
    }

    Config config;
    std::unique_ptr<UdpTransmitSocket> socket;
    bool isOpen = false;
};

} // namespace LuminaMix
