/*
  ==============================================================================
    PluginProcessor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//==============================================================================
class AUMCSCAudioProcessor  : public juce::AudioProcessor
{
public:
    AUMCSCAudioProcessor();
    ~AUMCSCAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Editor / Debug helpers
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    /** Für UI: Sidechain aktiv? (Bus existiert + ist enabled + Parameter enabled) */
    bool isSidechainCurrentlyEnabled() const;

    /** Für UI: aktueller Sidechain RMS in dB (wird im Audio-Thread aktualisiert). */
    float getSidechainRmsDb() const { return sidechainRmsDb.load(); }

    /** Für UI: “LED”: Sidechain aktiv über Schwelle */
    bool getSidechainIsActive() const { return sidechainActive.load(); }

    /** Für UI: Einzeiliger Status-Text (Bus/Channel Infos) */
    juce::String getStatusText() const;

    /** Für UI: letzter Layout-Support (OK/REJECTED) */
    juce::String getLastLayoutDecisionText() const;

private:
    //==============================================================================
    enum class Mode
    {
        pass = 0,
        gainHalf = 1,
        mute = 2
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Parameters
    juce::AudioProcessorValueTreeState apvts;

    // Audio-thread -> UI-thread values
    std::atomic<float> sidechainRmsDb { -100.0f };
    std::atomic<bool>  sidechainActive { false };

    // Layout debug (wird aus isBusesLayoutSupported beschrieben)
    mutable juce::CriticalSection layoutCs;
    mutable juce::String lastLayoutDecision = "unknown";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AUMCSCAudioProcessor)
};

