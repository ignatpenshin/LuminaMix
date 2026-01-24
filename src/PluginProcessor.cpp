#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace LuminaMix {

//==============================================================================
LuminaMixProcessor::LuminaMixProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    // Initialize with default output configuration
    OutputRouter::Config outputConfig;
    outputConfig.midiEnabled = true;  // MIDI enabled by default
    outputConfig.artnetEnabled = false;
    outputConfig.sacnEnabled = false;
    outputConfig.oscEnabled = false;
    outputRouter.setConfig(outputConfig);
}

LuminaMixProcessor::~LuminaMixProcessor()
{
}

//==============================================================================
const juce::String LuminaMixProcessor::getName() const
{
    return JucePlugin_Name;
}

bool LuminaMixProcessor::acceptsMidi() const
{
    return false;
}

bool LuminaMixProcessor::producesMidi() const
{
    return true;
}

bool LuminaMixProcessor::isMidiEffect() const
{
    return false;
}

double LuminaMixProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int LuminaMixProcessor::getNumPrograms()
{
    return 1;
}

int LuminaMixProcessor::getCurrentProgram()
{
    return 0;
}

void LuminaMixProcessor::setCurrentProgram(int /*index*/)
{
}

const juce::String LuminaMixProcessor::getProgramName(int /*index*/)
{
    return "Default";
}

void LuminaMixProcessor::changeProgramName(int /*index*/, const juce::String& /*newName*/)
{
}

//==============================================================================
void LuminaMixProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;

    // Prepare analysis engine
    analysisEngine.prepare(sampleRate, samplesPerBlock);

    // Calculate frame rate for mood classifier
    float frameRate = static_cast<float>(sampleRate) / DSPConstants::HOP_SIZE;
    moodClassifier.prepare(frameRate);

    // Calculate frames per output for rate limiting
    // We want 40 Hz output, so calculate how many audio blocks per output
    float blocksPerSecond = static_cast<float>(sampleRate) / samplesPerBlock;
    framesPerOutput = blocksPerSecond / DSPConstants::OUTPUT_RATE_HZ;
    frameCounter = 0;

    // Reset output router
    outputRouter.reset();
}

void LuminaMixProcessor::releaseResources()
{
    analysisEngine.reset();
    moodClassifier.reset();
}

bool LuminaMixProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Support mono or stereo input/output
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // Input must match output
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void LuminaMixProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                       juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // Get audio data
    const float* leftChannel = buffer.getReadPointer(0);
    const float* rightChannel = totalNumInputChannels > 1
        ? buffer.getReadPointer(1)
        : buffer.getReadPointer(0);
    int numSamples = buffer.getNumSamples();

    // Process audio through analysis engine
    analysisEngine.processBlock(leftChannel, rightChannel, numSamples);

    // Apply BPM override if enabled
    if (bpmOverrideEnabled.load()) {
        analysisEngine.setBpm(bpmOverrideValue.load());
    }

    // Get features
    FeatureVector features = analysisEngine.getFeatureVector();

    // Classify mood and compute lighting
    MoodState mood;
    LightingParams lighting;
    moodClassifier.process(features, mood, lighting);

    // Update atomic state for UI
    atomicMoodState.arousal.store(mood.arousal);
    atomicMoodState.valence.store(mood.valence);
    atomicMoodState.quadrant.store(static_cast<int>(mood.quadrant));
    atomicMoodState.confidence.store(mood.confidence);
    atomicMoodState.dropDetected.store(mood.dropDetected);
    atomicMoodState.buildUpProgress.store(mood.buildUpProgress);

    // Store current state for UI (with lock)
    {
        juce::SpinLock::ScopedLockType lock(stateLock);
        currentFeatures = features;
        currentMood = mood;
        currentLighting = lighting;
    }

    // Clear incoming MIDI (we generate our own)
    midiMessages.clear();

    // Generate MIDI clock if enabled
    outputRouter.generateMidiClock(features.bpm, numSamples, currentSampleRate, midiMessages);

    // Rate-limited output generation
    frameCounter++;
    if (frameCounter >= static_cast<int>(framesPerOutput)) {
        frameCounter = 0;

        // Generate all outputs
        outputRouter.send(mood, features, lighting, midiMessages, 0);
    }

    // Pass-through audio (this is an analyzer, not an effect)
    // Audio is not modified
}

//==============================================================================
bool LuminaMixProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* LuminaMixProcessor::createEditor()
{
    return new LuminaMixEditor(*this);
}

//==============================================================================
void LuminaMixProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // Create XML state
    auto state = std::make_unique<juce::XmlElement>("LuminaMixState");

    // Save operating mode
    state->setAttribute("operatingMode", static_cast<int>(operatingMode));

    // Save output configuration
    const auto& outputConfig = outputRouter.getConfig();
    state->setAttribute("midiEnabled", outputConfig.midiEnabled);
    state->setAttribute("artnetEnabled", outputConfig.artnetEnabled);
    state->setAttribute("sacnEnabled", outputConfig.sacnEnabled);
    state->setAttribute("oscEnabled", outputConfig.oscEnabled);

    // Save Art-Net config
    state->setAttribute("artnetIP", outputConfig.artnetConfig.targetIP);
    state->setAttribute("artnetUniverse", outputConfig.artnetConfig.universe);

    // Save sACN config
    state->setAttribute("sacnUniverse", outputConfig.sacnConfig.universe);

    // Save OSC config
    state->setAttribute("oscIP", juce::String(outputConfig.oscConfig.targetIP));
    state->setAttribute("oscPort", outputConfig.oscConfig.targetPort);

    // Save BPM override
    state->setAttribute("bpmOverride", bpmOverrideEnabled.load());
    state->setAttribute("bpmValue", bpmOverrideValue.load());

    // Copy to memory block
    copyXmlToBinary(*state, destData);
}

void LuminaMixProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    // Parse XML state
    auto state = getXmlFromBinary(data, sizeInBytes);
    if (!state || state->getTagName() != "LuminaMixState")
        return;

    // Restore operating mode
    operatingMode = static_cast<OperatingMode>(
        state->getIntAttribute("operatingMode", static_cast<int>(OperatingMode::MasterBus)));

    // Restore output configuration
    OutputRouter::Config outputConfig = outputRouter.getConfig();

    outputConfig.midiEnabled = state->getBoolAttribute("midiEnabled", true);
    outputConfig.artnetEnabled = state->getBoolAttribute("artnetEnabled", false);
    outputConfig.sacnEnabled = state->getBoolAttribute("sacnEnabled", false);
    outputConfig.oscEnabled = state->getBoolAttribute("oscEnabled", false);

    outputConfig.artnetConfig.targetIP = state->getStringAttribute("artnetIP", "255.255.255.255");
    outputConfig.artnetConfig.universe = state->getIntAttribute("artnetUniverse", 0);

    outputConfig.sacnConfig.universe = state->getIntAttribute("sacnUniverse", 1);

    outputConfig.oscConfig.targetIP = state->getStringAttribute("oscIP", "127.0.0.1").toStdString();
    outputConfig.oscConfig.targetPort = state->getIntAttribute("oscPort", 8000);

    outputRouter.setConfig(outputConfig);

    // Restore BPM override
    bpmOverrideEnabled.store(state->getBoolAttribute("bpmOverride", false));
    bpmOverrideValue.store(static_cast<float>(state->getDoubleAttribute("bpmValue", 120.0)));
}

//==============================================================================
FeatureVector LuminaMixProcessor::getFeatureVector() const
{
    juce::SpinLock::ScopedLockType lock(stateLock);
    return currentFeatures;
}

MoodState LuminaMixProcessor::getMoodState() const
{
    juce::SpinLock::ScopedLockType lock(stateLock);
    return currentMood;
}

LightingParams LuminaMixProcessor::getLightingParams() const
{
    juce::SpinLock::ScopedLockType lock(stateLock);
    return currentLighting;
}

void LuminaMixProcessor::setBpm(float bpm)
{
    bpmOverrideValue.store(std::clamp(bpm, DSPConstants::BPM_MIN, DSPConstants::BPM_MAX));
}

//==============================================================================
void LuminaMixProcessor::openObsidianNotes()
{
    juce::URL url("obsidian://open?vault=Obsidian%20Vault&file=Concepts/LuminaMix/LuminaMix");
    url.launchInDefaultBrowser();
}

} // namespace LuminaMix

//==============================================================================
// This creates new instances of the plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LuminaMix::LuminaMixProcessor();
}
