#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PitchCorrector.h"

class PraiseTuneAudioProcessor : public juce::AudioProcessor
{
public:
    PraiseTuneAudioProcessor();
    ~PraiseTuneAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Published for the GUI
    std::atomic<float> detectedHz   { 0.0f };
    std::atomic<float> detectedMidi { 0.0f };
    std::atomic<float> currentShift { 0.0f };
    std::atomic<int>   targetNote   { -1 };

private:
    praisetune::PitchCorrector corrector;
    juce::AudioBuffer<float> monoBuffer;

    std::atomic<float>* keyParam       = nullptr;
    std::atomic<float>* scaleParam     = nullptr;
    std::atomic<float>* retuneParam    = nullptr;
    std::atomic<float>* amountParam    = nullptr;
    std::atomic<float>* transposeParam = nullptr;
    std::atomic<float>* mixParam       = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PraiseTuneAudioProcessor)
};
