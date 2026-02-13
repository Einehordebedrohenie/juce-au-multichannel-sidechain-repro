/*
  ==============================================================================
    PluginProcessor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// Parameter IDs (stabil halten, sonst brechen Presets)
static constexpr const char* kParamMode      = "mode";
static constexpr const char* kParamScEnabled = "sidechainEnabled";

//==============================================================================

juce::AudioProcessorValueTreeState::ParameterLayout
AUMCSCAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // JUCE 8: Parameter-Versionierung für AU über ParameterID(id, versionHint)
    const juce::ParameterID modeID { "mode", 1 };
    const juce::ParameterID scID   { "sidechainEnabled", 1 };

    // Mode: 0=Pass, 1=Gain 0.5, 2=Mute
    params.push_back (std::make_unique<juce::AudioParameterChoice>(
        modeID,
        "Mode",
        juce::StringArray { "Pass", "Gain 0.5", "Mute" },
        1 // default = Gain 0.5
    ));

    // Sidechain Enabled (nur Messung/Anzeige, kein Mischen)
    params.push_back (std::make_unique<juce::AudioParameterBool>(
        scID,
        "Sidechain Enabled",
        false
    ));

    return { params.begin(), params.end() };
}



//==============================================================================

AUMCSCAudioProcessor::AUMCSCAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                       .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false) // as soon as I remove this line, Multichannel processing works, but no sidechain anymore of course
                     #endif
                       )
#endif
    , apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}


AUMCSCAudioProcessor::~AUMCSCAudioProcessor() = default;

//==============================================================================

const juce::String AUMCSCAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool AUMCSCAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool AUMCSCAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool AUMCSCAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double AUMCSCAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

//==============================================================================

int AUMCSCAudioProcessor::getNumPrograms()                { return 1; }
int AUMCSCAudioProcessor::getCurrentProgram()             { return 0; }
void AUMCSCAudioProcessor::setCurrentProgram (int)        {}
const juce::String AUMCSCAudioProcessor::getProgramName (int) { return {}; }
void AUMCSCAudioProcessor::changeProgramName (int, const juce::String&) {}

//==============================================================================

void AUMCSCAudioProcessor::prepareToPlay (double, int)
{
    sidechainRmsDb.store (-100.0f);
    sidechainActive.store (false);
}

void AUMCSCAudioProcessor::releaseResources()
{
}

//==============================================================================

#ifndef JucePlugin_PreferredChannelConfigurations
bool AUMCSCAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // Ziel: Multi-Channel MAIN unterstützen (Input == Output), Sidechain optional.
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    // 1) Output darf nicht disabled sein
    if (mainOut.isDisabled())
    {
        const juce::ScopedLock sl (layoutCs);
        lastLayoutDecision = "REJECTED: main output disabled";
        return false;
    }

    // 2) Für Effekte: Input/Output müssen gleich sein
   #if ! JucePlugin_IsSynth
    if (mainIn != mainOut)
    {
        const juce::ScopedLock sl (layoutCs);
        lastLayoutDecision = "REJECTED: main input != main output";
        return false;
    }
   #endif

    // 3) Sidechain: wenn vorhanden, erlauben wir mono/stereo/disabled (und ignorieren sonstige Sets nicht hart)
    //    ABER: wir verbieten NICHT Multi-Channel am Main. Das ist der Sinn des Testplugins.
    if (layouts.inputBuses.size() > 1)
    {
        const auto scSet = layouts.getChannelSet (true, 1);

        if (! scSet.isDisabled())
        {
            // Minimal konservativ: sidechain mono oder stereo erlauben
            if (scSet != juce::AudioChannelSet::mono() && scSet != juce::AudioChannelSet::stereo())
            {
                const juce::ScopedLock sl (layoutCs);
                lastLayoutDecision = "REJECTED: sidechain not mono/stereo";
                return false;
            }
        }
    }

    {
        const juce::ScopedLock sl (layoutCs);
        lastLayoutDecision = "OK";
    }
    return true;
  #endif
}
#endif

//==============================================================================

bool AUMCSCAudioProcessor::isSidechainCurrentlyEnabled() const
{
    const auto* p = apvts.getRawParameterValue (kParamScEnabled);
    const bool paramEnabled = (p != nullptr) ? (p->load() >= 0.5f) : false;

    if (! paramEnabled)
        return false;

    if (getBusCount (true) < 2)
        return false;

    if (auto* scBus = getBus (true, 1))
        return scBus->isEnabled();

    return false;
}

void AUMCSCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainOut = getBusBuffer (buffer, false, 0);

    // In case we have more outputs than inputs, clear “extra” output channels (JUCE template safety)
    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    //==========================================================================
    // SIDECHAIN MEASUREMENT (read-only)
    // We do NOT mix sidechain into output. We only compute an RMS and expose it to the UI.
    float scRms = 0.0f;

    const auto* scEnableParam = apvts.getRawParameterValue ("sidechainEnabled");
    const bool scEnabledByParam = (scEnableParam != nullptr) ? (scEnableParam->load() >= 0.5f) : false;

    if (scEnabledByParam && getBusCount (true) > 1)
    {
        if (auto* scBus = getBus (true, 1))
        {
            if (scBus->isEnabled())
            {
                // Same rule: don't bind to non-const reference
                auto scIn = getBusBuffer (buffer, true, 1);

                const int scCh = scIn.getNumChannels();
                const int n    = scIn.getNumSamples();

                if (scCh > 0 && n > 0)
                {
                    double sumSquares = 0.0;
                    int count = 0;

                    for (int ch = 0; ch < scCh; ++ch)
                    {
                        const float* r = scIn.getReadPointer (ch);
                        for (int i = 0; i < n; ++i)
                        {
                            const float v = r[i];
                            sumSquares += (double) v * (double) v;
                        }
                        count += n;
                    }

                    if (count > 0)
                        scRms = (float) std::sqrt (sumSquares / (double) count);
                }
            }
        }
    }

    const float scDb = juce::Decibels::gainToDecibels (scRms, -100.0f);
    sidechainRmsDb.store (scDb);
    sidechainActive.store (scDb > -60.0f); // simple “LED” threshold

    //==========================================================================
    // MAIN PROCESSING (ultra simple)
    // Mode is a choice parameter:
    // 0 = Pass, 1 = Gain 0.5, 2 = Mute
    const auto* modeParam = apvts.getRawParameterValue ("mode");
    const int modeIdx = (modeParam != nullptr) ? (int) modeParam->load() : 1; // default: Gain 0.5

    if (modeIdx == 0) // Pass
        return;

    if (modeIdx == 2) // Mute
    {
        mainOut.clear();
        return;
    }

    // Gain 0.5 (=-6 dB) on ALL channels of the main output bus
    mainOut.applyGain (0.5f);
}


//==============================================================================

bool AUMCSCAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AUMCSCAudioProcessor::createEditor()
{
    return new AUMCSCAudioProcessorEditor (*this);
}

//==============================================================================

juce::String AUMCSCAudioProcessor::getStatusText() const
{
    auto fmtBus = [] (const juce::AudioProcessor* p, bool isInput, int idx) -> juce::String
    {
        if (idx >= p->getBusCount (isInput))
            return "n/a";

        if (auto* b = p->getBus (isInput, idx))
        {
            const int ch = b->getNumberOfChannels();
            const bool en = b->isEnabled();
            return juce::String (en ? "enabled" : "disabled") + ", " + juce::String (ch) + " ch";
        }

        return "n/a";
    };

    juce::String s;
    s << "Main In:  " << fmtBus (this, true, 0)  << "\n";
    s << "Main Out: " << fmtBus (this, false, 0) << "\n";

    if (getBusCount (true) > 1)
        s << "Sidechain In: " << fmtBus (this, true, 1) << "\n";
    else
        s << "Sidechain In: (no sidechain bus)\n";

    return s;
}

juce::String AUMCSCAudioProcessor::getLastLayoutDecisionText() const
{
    const juce::ScopedLock sl (layoutCs);
    return lastLayoutDecision;
}

//==============================================================================

void AUMCSCAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // APVTS speichern
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AUMCSCAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
// Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AUMCSCAudioProcessor();
}

