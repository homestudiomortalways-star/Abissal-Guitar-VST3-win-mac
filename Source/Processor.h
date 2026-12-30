#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"

struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
const std::vector<Preset>& factoryPresets();

class AbissalProcessor : public juce::AudioProcessor
{
public:
    AbissalProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Abissal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return factoryPresets()[(size_t) i].name; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadIR (const juce::File&);
    void clearIR();
    juce::String irName() const;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    abissal::Gate gate;
    abissal::Amp amp;
    abissal::Cab cab;
    abissal::Biquad low, midEq, high;
    juce::dsp::Oversampling<float> os { 1, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Convolution conv;
    juce::dsp::DelayLine<float> delayL { 400000 }, delayR { 400000 }, doubler { 8192 };
    juce::Reverb reverb;
    juce::AudioBuffer<float> mono, key;
    juce::SmoothedValue<float> inGain, outGain, delayTime;
    float fbL = 0, fbR = 0;
    double sr = 48000;
    int program = 0, maxBlock = 512;
    std::atomic<bool> irActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AbissalProcessor)
};
