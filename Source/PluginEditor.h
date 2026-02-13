/*
  ==============================================================================
    PluginEditor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class AUMCSCAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit AUMCSCAudioProcessorEditor (AUMCSCAudioProcessor&);
    ~AUMCSCAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshStatusText();

    AUMCSCAudioProcessor& audioProcessor;

    // UI controls
    juce::Label titleLabel;
    juce::ComboBox modeBox;
    juce::ToggleButton sidechainEnableToggle;

    juce::Label statusLabel;
    juce::Label sidechainLabel;
    juce::Label layoutDecisionLabel;

    // Attachments (APVTS <-> UI)
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sidechainAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AUMCSCAudioProcessorEditor)
};

