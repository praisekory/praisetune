#include "PluginEditor.h"

namespace
{
    const juce::Colour bg        { 0xff0a0618 };
    const juce::Colour bgGlow    { 0xff2a1456 };
    const juce::Colour panel     { 0xff130c2b };
    const juce::Colour panelEdge { 0xff3a2a6e };
    const juce::Colour accent    { 0xff7df9ff };   // cyan glow
    const juce::Colour accent2   { 0xffff7ad9 };   // pink glow
    const juce::Colour halo      { 0xffffe29a };   // warm gold halo
    const juce::Colour textHi    { 0xfff4f0ff };
    const juce::Colour textLo    { 0xff9a8fc4 };

    void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float width)
    {
        for (int i = 5; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.07f));
            g.strokePath (p, juce::PathStrokeType (width + (float) i * 4.0f,
                                                   juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void glowDot (juce::Graphics& g, float cx, float cy, float r, juce::Colour c)
    {
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.55f), cx, cy, c.withAlpha (0.0f), cx + r * 4.0f, cy, true));
        g.fillEllipse (cx - r * 4.0f, cy - r * 4.0f, r * 8.0f, r * 8.0f);
        g.setColour (c);
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillEllipse (cx - r * 0.45f, cy - r * 0.45f, r * 0.9f, r * 0.9f);
    }

    void glowText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r,
                   juce::Justification j, juce::Colour c)
    {
        g.setColour (c.withAlpha (0.12f));
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy)
                if (dx != 0 || dy != 0)
                    g.drawText (t, r.translated (dx, dy), j);
        g.setColour (c);
        g.drawText (t, r, j);
    }

    juce::String noteName (int midi)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        if (midi < 0) return "-";
        return juce::String (names[midi % 12]) + juce::String (midi / 12 - 1);
    }
}

//==============================================================================
PraiseTuneLookAndFeel::PraiseTuneLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::textColourId, textHi);
    setColour (juce::ComboBox::arrowColourId, halo);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, textHi);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, textHi);
    setColour (juce::Label::textColourId, textLo);
    setColour (juce::Slider::textBoxTextColourId, textHi);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void PraiseTuneLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle,
                                              juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (10.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (3.0f, radius * 0.12f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (panelEdge);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        glowStroke (g, value, accent, lineW);
    }

    const float knobR = arcR - lineW * 1.4f;
    g.setGradientFill (juce::ColourGradient (bgGlow.brighter (0.3f), centre.x, centre.y - knobR,
                                             panel, centre.x, centre.y + knobR, false));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour (panelEdge.brighter (0.4f));
    g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

    juce::Point<float> tip (centre.x + (knobR - 4.0f) * std::sin (angle),
                            centre.y - (knobR - 4.0f) * std::cos (angle));
    juce::Point<float> base (centre.x + knobR * 0.35f * std::sin (angle),
                             centre.y - knobR * 0.35f * std::cos (angle));
    juce::Path pointer;
    pointer.startNewSubPath (base);
    pointer.lineTo (tip);
    glowStroke (g, pointer, halo, 2.5f);
}

//==============================================================================
PraiseTuneAudioProcessorEditor::PraiseTuneAudioProcessorEditor (PraiseTuneAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lnf);

    auto& params = audioProcessor.apvts;

    keyBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList ({ "Chromatic", "Major", "Minor", "Harmonic Minor",
                            "Major Pentatonic", "Minor Pentatonic", "Blues" }, 1);
    for (auto* box : { &keyBox, &scaleBox })
    {
        box->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*box);
    }
    keyAtt   = std::make_unique<ComboAttachment> (params, "key", keyBox);
    scaleAtt = std::make_unique<ComboAttachment> (params, "scale", scaleBox);

    for (auto [label, text] : { std::pair<juce::Label*, const char*> { &keyLabel, "KEY" },
                                std::pair<juce::Label*, const char*> { &scaleLabel, "SCALE" } })
    {
        label->setText (text, juce::dontSendNotification);
        label->setJustificationType (juce::Justification::centredLeft);
        label->setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        addAndMakeVisible (*label);
    }

    setupKnob (retuneKnob,    retuneLabel,    "RETUNE SPEED");
    setupKnob (amountKnob,    amountLabel,    "AMOUNT");
    setupKnob (transposeKnob, transposeLabel, "TRANSPOSE");
    setupKnob (mixKnob,       mixLabel,       "MIX");

    retuneAtt    = std::make_unique<SliderAttachment> (params, "retune",    retuneKnob);
    amountAtt    = std::make_unique<SliderAttachment> (params, "amount",    amountKnob);
    transposeAtt = std::make_unique<SliderAttachment> (params, "transpose", transposeKnob);
    mixAtt       = std::make_unique<SliderAttachment> (params, "mix",       mixKnob);

    retuneKnob.setTextValueSuffix (" ms");
    amountKnob.setTextValueSuffix (" %");
    transposeKnob.setTextValueSuffix (" st");
    mixKnob.setTextValueSuffix (" %");

    setSize (640, 400);
    startTimerHz (30);
}

PraiseTuneAudioProcessorEditor::~PraiseTuneAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PraiseTuneAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                           juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);

    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    addAndMakeVisible (l);
}

void PraiseTuneAudioProcessorEditor::timerCallback()
{
    const int target = audioProcessor.targetNote.load();
    if (target >= 0)
    {
        const float midi  = audioProcessor.detectedMidi.load();
        const float shift = audioProcessor.currentShift.load();
        const float inCents  = juce::jlimit (-60.0f, 60.0f, (midi - (float) target) * 100.0f);
        const float outCents = juce::jlimit (-60.0f, 60.0f, (midi + shift - (float) target) * 100.0f);
        shownInputCents  += (inCents  - shownInputCents)  * 0.4f;
        shownOutputCents += (outCents - shownOutputCents) * 0.4f;
        shownMidi = midi;
        shownTarget = target;
        holdFrames = 12;
    }
    else if (holdFrames > 0 && --holdFrames == 0)
    {
        shownTarget = -1;
    }
    repaint (displayArea);
}

void PraiseTuneAudioProcessorEditor::paint (juce::Graphics& g)
{
    // background: deep violet with a glowing halo behind the title
    g.fillAll (bg);
    g.setGradientFill (juce::ColourGradient (bgGlow, (float) getWidth() * 0.2f, 0.0f,
                                             bg, (float) getWidth() * 0.2f, (float) getHeight() * 0.8f, true));
    g.fillRect (getLocalBounds());
    g.setGradientFill (juce::ColourGradient (halo.withAlpha (0.22f), 130.0f, 36.0f,
                                             halo.withAlpha (0.0f), 130.0f, 200.0f, true));
    g.fillEllipse (-70.0f, -130.0f, 400.0f, 330.0f);

    // header
    g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)));
    glowText (g, "PRAISETUNE", { 24, 12, 260, 34 }, juce::Justification::centredLeft, halo);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (textLo);
    g.drawText ("glowing pitch correction", 26, 46, 220, 16, juce::Justification::centredLeft);

    // display panel
    auto d = displayArea.toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (d, 12.0f);
    juce::Path edge;
    edge.addRoundedRectangle (d, 12.0f);
    g.setColour (accent.withAlpha (0.10f));
    g.strokePath (edge, juce::PathStrokeType (5.0f));
    g.setColour (panelEdge.brighter (0.3f));
    g.strokePath (edge, juce::PathStrokeType (1.2f));

    auto inner = displayArea.reduced (20, 14);
    auto noteArea = inner.removeFromLeft (150);

    const bool active = shownTarget >= 0;
    g.setFont (juce::Font (juce::FontOptions (54.0f, juce::Font::bold)));
    if (active)
        glowText (g, noteName (shownTarget), noteArea.removeFromTop (70), juce::Justification::centred, textHi);
    else
    {
        g.setColour (textLo.withAlpha (0.5f));
        g.drawText ("--", noteArea.removeFromTop (70), juce::Justification::centred);
    }
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (textLo);
    g.drawText (active ? juce::String ("input ") + noteName ((int) std::lround (shownMidi))
                             + juce::String::formatted ("  %+.0f c", (shownMidi - std::round (shownMidi)) * 100.0f)
                       : juce::String ("no pitch"),
                noteArea.removeFromTop (20), juce::Justification::centred);

    // cents meter
    inner.removeFromLeft (16);
    auto meter = inner.withSizeKeepingCentre (inner.getWidth(), 56).toFloat();
    const float midX = meter.getCentreX();
    const float halfW = meter.getWidth() * 0.5f;
    auto xFor = [&] (float cents) { return midX + halfW * cents / 60.0f; };

    for (int c = -50; c <= 50; c += 10)
    {
        const float x = xFor ((float) c);
        const float h = (c == 0) ? 56.0f : (c % 50 == 0 ? 30.0f : 16.0f);
        g.setColour (c == 0 ? halo.withAlpha (0.8f) : panelEdge.brighter (0.5f));
        g.drawLine (x, meter.getCentreY() - h * 0.5f, x, meter.getCentreY() + h * 0.5f, c == 0 ? 2.0f : 1.0f);
    }
    g.setColour (textLo);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("-50", (int) xFor (-50) - 20, (int) meter.getBottom() + 2, 40, 14, juce::Justification::centred);
    g.drawText ("+50", (int) xFor (50) - 20,  (int) meter.getBottom() + 2, 40, 14, juce::Justification::centred);
    g.drawText ("cents from target", (int) meter.getX(), (int) meter.getY() - 18, (int) meter.getWidth(), 14,
                juce::Justification::centred);

    if (active)
    {
        const float cy = meter.getCentreY();
        juce::Path bar;
        bar.startNewSubPath (xFor (shownOutputCents), meter.getY());
        bar.lineTo (xFor (shownOutputCents), meter.getBottom());
        glowStroke (g, bar, accent, 3.0f);
        glowDot (g, xFor (shownInputCents), cy, 6.0f, accent2);
    }

    // legend
    auto legend = displayArea.withTrimmedTop (displayArea.getHeight() - 22).reduced (20, 0);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    glowDot (g, (float) legend.getRight() - 166.0f, (float) legend.getY() + 8.0f, 3.5f, accent2);
    g.setColour (textLo);
    g.drawText ("input", legend.getRight() - 156, legend.getY(), 50, 16, juce::Justification::centredLeft);
    g.setColour (accent);
    g.fillRect ((float) legend.getRight() - 100.0f, (float) legend.getY() + 2.0f, 3.0f, 12.0f);
    g.setColour (textLo);
    g.drawText ("corrected", legend.getRight() - 92, legend.getY(), 80, 16, juce::Justification::centredLeft);
}

void PraiseTuneAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24, 16);

    auto header = area.removeFromTop (48);
    auto scaleArea = header.removeFromRight (170);
    header.removeFromRight (12);
    auto keyArea = header.removeFromRight (90);
    keyLabel.setBounds (keyArea.removeFromTop (18));
    keyBox.setBounds (keyArea.removeFromTop (28));
    scaleLabel.setBounds (scaleArea.removeFromTop (18));
    scaleBox.setBounds (scaleArea.removeFromTop (28));

    area.removeFromTop (14);
    displayArea = area.removeFromTop (150);
    area.removeFromTop (14);

    const int w = area.getWidth() / 4;
    juce::Slider* knobs[] = { &retuneKnob, &amountKnob, &transposeKnob, &mixKnob };
    juce::Label* labels[] = { &retuneLabel, &amountLabel, &transposeLabel, &mixLabel };
    for (int i = 0; i < 4; ++i)
    {
        auto col = area.removeFromLeft (w);
        labels[i]->setBounds (col.removeFromTop (18));
        knobs[i]->setBounds (col.reduced (8, 0));
    }
}
