#include "PluginEditor.h"

namespace LuminaMix {

//==============================================================================
LuminaMixEditor::LuminaMixEditor(LuminaMixProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    // Title
    titleLabel.setText("LuminaMix", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(24.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(titleLabel);

    // Spectrum display
    addAndMakeVisible(spectrumDisplay);

    // Mood display
    addAndMakeVisible(moodDisplay);

    // Metrics display
    addAndMakeVisible(metricsDisplay);

    // Output toggles
    auto setupToggle = [this](juce::ToggleButton& toggle, bool initialState,
                              std::function<void(bool)> callback) {
        toggle.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        toggle.setColour(juce::ToggleButton::tickColourId, juce::Colours::lightgreen);
        toggle.setToggleState(initialState, juce::dontSendNotification);
        toggle.onClick = [&toggle, callback]() {
            callback(toggle.getToggleState());
        };
        addAndMakeVisible(toggle);
    };

    const auto& config = processorRef.getOutputRouter().getConfig();
    setupToggle(midiToggle, config.midiEnabled, [this](bool enabled) {
        processorRef.getOutputRouter().setMidiEnabled(enabled);
    });
    setupToggle(oscToggle, config.oscEnabled, [this](bool enabled) {
        processorRef.getOutputRouter().setOSCEnabled(enabled);
    });
    setupToggle(artnetToggle, config.artnetEnabled, [this](bool enabled) {
        processorRef.getOutputRouter().setArtNetEnabled(enabled);
    });
    setupToggle(sacnToggle, config.sacnEnabled, [this](bool enabled) {
        processorRef.getOutputRouter().setsACNEnabled(enabled);
    });

    // Obsidian button
    obsidianButton.setButtonText("Open Project Notes");
    obsidianButton.onClick = []() {
        LuminaMixProcessor::openObsidianNotes();
    };
    addAndMakeVisible(obsidianButton);

    // Set editor size
    setSize(700, 500);

    // Start timer for UI updates (60 Hz)
    startTimerHz(60);
}

LuminaMixEditor::~LuminaMixEditor()
{
    stopTimer();
}

//==============================================================================
void LuminaMixEditor::paint(juce::Graphics& g)
{
    // Background gradient
    juce::ColourGradient gradient(
        juce::Colour(0xff1a1a2e), 0.0f, 0.0f,
        juce::Colour(0xff16213e), 0.0f, static_cast<float>(getHeight()),
        false);
    g.setGradientFill(gradient);
    g.fillAll();

    // Draw section labels
    g.setColour(juce::Colours::white.withAlpha(0.5f));
    g.setFont(10.0f);

    auto bounds = getLocalBounds().reduced(15);
    bounds.removeFromTop(40);  // Title

    // Labels
    g.drawText("SPECTRUM", 15, 45, 100, 15, juce::Justification::left);
    g.drawText("MOOD", 15, 195, 100, 15, juce::Justification::left);
    g.drawText("METRICS", bounds.getRight() - 100, 45, 100, 15, juce::Justification::right);
    g.drawText("OUTPUT", 15, 360, 100, 15, juce::Justification::left);

    // Version info
    g.setColour(juce::Colours::darkgrey);
    g.setFont(10.0f);
    g.drawText("LuminaMix v1.0.0", getLocalBounds().removeFromBottom(20),
               juce::Justification::centredRight);
}

void LuminaMixEditor::resized()
{
    auto bounds = getLocalBounds().reduced(15);

    // Title at top
    titleLabel.setBounds(bounds.removeFromTop(40));

    // Main content area
    auto contentBounds = bounds.reduced(0, 5);

    // Right column for metrics
    auto rightColumn = contentBounds.removeFromRight(120);
    metricsDisplay.setBounds(rightColumn.removeFromTop(100).reduced(5));

    // Left/center for spectrum and mood
    auto leftColumn = contentBounds;

    // Spectrum display (top)
    spectrumDisplay.setBounds(leftColumn.removeFromTop(140).reduced(0, 5));

    // Mood display (middle)
    moodDisplay.setBounds(leftColumn.removeFromTop(160).reduced(0, 5));

    // Output controls (bottom)
    auto outputArea = leftColumn.removeFromTop(80).reduced(0, 10);

    int toggleWidth = (outputArea.getWidth() - 20) / 4;
    midiToggle.setBounds(outputArea.removeFromLeft(toggleWidth));
    oscToggle.setBounds(outputArea.removeFromLeft(toggleWidth));
    artnetToggle.setBounds(outputArea.removeFromLeft(toggleWidth));
    sacnToggle.setBounds(outputArea.removeFromLeft(toggleWidth));

    // Obsidian button at bottom
    auto bottomArea = leftColumn;
    obsidianButton.setBounds(bottomArea.withSizeKeepingCentre(180, 30));
}

void LuminaMixEditor::timerCallback()
{
    // Get current state from processor
    auto features = processorRef.getFeatureVector();
    auto mood = processorRef.getMoodState();

    // Update spectrum display
    spectrumDisplay.updateBands(features.bandEnergy);

    // Update mood display
    moodDisplay.updateMood(mood.arousal, mood.valence, mood.quadrant);

    // Update metrics display
    metricsDisplay.updateMetrics(features.bpm, features.rmsNormalized,
                                  features.beatPhase, features.beatDetected);
}

} // namespace LuminaMix
