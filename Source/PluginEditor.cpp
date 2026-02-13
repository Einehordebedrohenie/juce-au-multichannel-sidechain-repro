/*
  ==============================================================================
    PluginEditor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

// IDs müssen zu Processor.cpp passen
static constexpr const char* kParamMode      = "mode";
static constexpr const char* kParamScEnabled = "sidechainEnabled";

AUMCSCAudioProcessorEditor::AUMCSCAudioProcessorEditor (AUMCSCAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (520, 260);

    titleLabel.setText ("BusCheck (Multi-Channel + Sidechain)", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (16.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    // Mode Box
    modeBox.addItem ("Pass", 1);
    modeBox.addItem ("Gain 0.5", 2);
    modeBox.addItem ("Mute", 3);
    addAndMakeVisible (modeBox);

    // Sidechain enable
    sidechainEnableToggle.setButtonText ("Sidechain Enabled (bus 1)");
    addAndMakeVisible (sidechainEnableToggle);

    // Status label (multiline)
    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    statusLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    statusLabel.setText ("(status)", juce::dontSendNotification);
    addAndMakeVisible (statusLabel);

    // Sidechain info
    sidechainLabel.setJustificationType (juce::Justification::topLeft);
    sidechainLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    sidechainLabel.setText ("SC: (n/a)", juce::dontSendNotification);
    addAndMakeVisible (sidechainLabel);

    // Layout decision
    layoutDecisionLabel.setJustificationType (juce::Justification::topLeft);
    layoutDecisionLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    layoutDecisionLabel.setText ("Layout: (unknown)", juce::dontSendNotification);
    addAndMakeVisible (layoutDecisionLabel);

    // APVTS Attachments
    auto& apvts = audioProcessor.getAPVTS();
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, kParamMode, modeBox);
    sidechainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, kParamScEnabled, sidechainEnableToggle);

    // UI Refresh timer (10 Hz reicht)
    startTimerHz (10);
    refreshStatusText();
}

AUMCSCAudioProcessorEditor::~AUMCSCAudioProcessorEditor() = default;

//==============================================================================
void AUMCSCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);

    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawRect (getLocalBounds().reduced (8), 1);
}

void AUMCSCAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    titleLabel.setBounds (r.removeFromTop (24));

    r.removeFromTop (8);

    auto topRow = r.removeFromTop (28);
    modeBox.setBounds (topRow.removeFromLeft (160));
    topRow.removeFromLeft (12);
    sidechainEnableToggle.setBounds (topRow.removeFromLeft (240));

    r.removeFromTop (10);

    layoutDecisionLabel.setBounds (r.removeFromTop (20));
    sidechainLabel.setBounds (r.removeFromTop (20));

    r.removeFromTop (6);

    statusLabel.setBounds (r);
}

void AUMCSCAudioProcessorEditor::timerCallback()
{
    refreshStatusText();
}

void AUMCSCAudioProcessorEditor::refreshStatusText()
{
    // Status
    statusLabel.setText (audioProcessor.getStatusText(), juce::dontSendNotification);

    // Layout decision (aus isBusesLayoutSupported)
    layoutDecisionLabel.setText ("Layout: " + audioProcessor.getLastLayoutDecisionText(),
                                 juce::dontSendNotification);

    // Sidechain LED + dB
    const auto db = audioProcessor.getSidechainRmsDb();
    const bool active = audioProcessor.getSidechainIsActive();
    const bool enabled = audioProcessor.isSidechainCurrentlyEnabled();

    juce::String sc;
    sc << "SC: " << (enabled ? "enabled" : "disabled")
       << " | " << (active ? "ACTIVE" : "idle")
       << " | " << juce::String (db, 1) << " dB";

    sidechainLabel.setText (sc, juce::dontSendNotification);
}

