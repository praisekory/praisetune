#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PraiseTuneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PraiseTuneLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
};

class PraiseTuneAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit PraiseTuneAudioProcessorEditor (PraiseTuneAudioProcessor&);
    ~PraiseTuneAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name);

    PraiseTuneAudioProcessor& audioProcessor;
    PraiseTuneLookAndFeel lnf;

    juce::ComboBox keyBox, scaleBox;
    juce::Label keyLabel, scaleLabel;

    juce::Slider retuneKnob, amountKnob, transposeKnob, mixKnob;
    juce::Label  retuneLabel, amountLabel, transposeLabel, mixLabel;

    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<ComboAttachment>  keyAtt, scaleAtt;
    std::unique_ptr<SliderAttachment> retuneAtt, amountAtt, transposeAtt, mixAtt;

    juce::Rectangle<int> displayArea;

    // smoothed display values
    float shownInputCents = 0.0f, shownOutputCents = 0.0f;
    float shownMidi = 0.0f;
    int   shownTarget = -1;
    int   holdFrames = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PraiseTuneAudioProcessorEditor)
};
