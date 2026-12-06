/**
* Name: Kevin Feanny
* S/N: 219897867
* Course: EECS 4462
* Date: 2026-10-07
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::Colour A1StarterAudioProcessorEditor::neonGreen(0xff39ff14);
const juce::Colour A1StarterAudioProcessorEditor::bgBlack(0xff0a0a0a);

A1StarterAudioProcessorEditor::A1StarterAudioProcessorEditor(A1StarterAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(340, 480);

    // Small local helpers to keep the neon-on-black styling consistent
    // across every control, without repeating the same colour calls everywhere.
    auto styleToggle = [this](juce::ToggleButton& t)
        {
            t.setColour(juce::ToggleButton::textColourId, neonGreen);
            t.setColour(juce::ToggleButton::tickColourId, neonGreen);
            t.setColour(juce::ToggleButton::tickDisabledColourId, neonGreen.withAlpha(0.3f));
            addAndMakeVisible(t);
        };
    auto styleLabel = [this](juce::Label& l, const juce::String& text)
        {
            l.setText(text, juce::dontSendNotification);
            l.setColour(juce::Label::textColourId, neonGreen);
            addAndMakeVisible(l);
        };
    auto styleBox = [this](juce::ComboBox& b)
        {
            b.setColour(juce::ComboBox::textColourId, neonGreen);
            b.setColour(juce::ComboBox::backgroundColourId, bgBlack);
            b.setColour(juce::ComboBox::outlineColourId, neonGreen);
            b.setColour(juce::ComboBox::arrowColourId, neonGreen);
            addAndMakeVisible(b);
        };

    // --- Arp speed slider ---
    arpSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    arpSlider.setRange(0.0, 1.0, 0.05);
    arpSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    arpSlider.setValue(audioProcessor.arpSpeed);
    arpSlider.setTextValueSuffix(" spd");       // unit label shown in the value box
    arpSlider.setNumDecimalPlacesToDisplay(2);
    arpSlider.setColour(juce::Slider::trackColourId, neonGreen);
    arpSlider.setColour(juce::Slider::thumbColourId, neonGreen);
    arpSlider.setColour(juce::Slider::backgroundColourId, neonGreen.withAlpha(0.2f));
    arpSlider.setColour(juce::Slider::textBoxTextColourId, neonGreen);
    arpSlider.setColour(juce::Slider::textBoxOutlineColourId, neonGreen);
    arpSlider.addListener(this);
    addAndMakeVisible(arpSlider);
    styleLabel(arpSpeedLabel, "Arp Speed (0 = slow, 1 = fast)");

    // --- Mode toggles ---
    chordToggle.setToggleState(audioProcessor.chordModeOn, juce::dontSendNotification);
    chordToggle.addListener(this);
    styleToggle(chordToggle);

    arpToggle.setToggleState(audioProcessor.arpModeOn, juce::dontSendNotification);
    arpToggle.addListener(this);
    styleToggle(arpToggle);

    latchToggle.setToggleState(audioProcessor.latchOn, juce::dontSendNotification);
    latchToggle.addListener(this);
    styleToggle(latchToggle);

    directionToggle.setToggleState(!audioProcessor.arpAscending, juce::dontSendNotification);
    directionToggle.addListener(this);
    styleToggle(directionToggle);

    // --- Chord type dropdown ---
    chordTypeBox.addItem("Major", 1);
    chordTypeBox.addItem("Minor", 2);
    chordTypeBox.addItem("Dominant 7th", 3);
    chordTypeBox.setSelectedId(1, juce::dontSendNotification);
    chordTypeBox.addListener(this);
    styleBox(chordTypeBox);
    styleLabel(chordTypeLabel, "Chord Type");

    // --- Duration pattern dropdown ---
    durationBox.addItem("Even", 1);
    durationBox.addItem("Weighted", 2);
    durationBox.addItem("Random", 3);
    durationBox.setSelectedId(1, juce::dontSendNotification);
    durationBox.addListener(this);
    styleBox(durationBox);
    styleLabel(durationLabel, "Note Durations");

    // --- Octave range dropdown ---
    for (int i = 1; i <= 4; ++i)
        octaveBox.addItem(juce::String(i) + (i == 1 ? " Octave" : " Octaves"), i);
    octaveBox.setSelectedId(1, juce::dontSendNotification);
    octaveBox.addListener(this);
    styleBox(octaveBox);
    styleLabel(octaveLabel, "Octave Range");

    // Apply initial show/hide state based on the default toggle values.
    updateVisibility();
}

A1StarterAudioProcessorEditor::~A1StarterAudioProcessorEditor() {}

void A1StarterAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bgBlack);

    g.setColour(neonGreen);
    g.setFont(juce::Font(22.0f, juce::Font::bold));
    g.drawFittedText("CHORD ARP", 0, 10, getWidth(), 28, juce::Justification::centred, 1);

    // Thin neon border around the whole window for a bit of visual polish.
    g.setColour(neonGreen.withAlpha(0.4f));
    g.drawRect(getLocalBounds().reduced(4), 1);
}

void A1StarterAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    area.removeFromTop(40); // space for the title text drawn in paint()
    auto row = [&area](int h) { return area.removeFromTop(h).reduced(0, 2); };

    arpSpeedLabel.setBounds(row(18));
    arpSlider.setBounds(row(28));
    area.removeFromTop(6);

    chordToggle.setBounds(row(26));
    arpToggle.setBounds(row(26));
    area.removeFromTop(4);

    latchToggle.setBounds(row(26));
    directionToggle.setBounds(row(26));
    area.removeFromTop(6);

    chordTypeLabel.setBounds(row(16));
    chordTypeBox.setBounds(row(26));
    area.removeFromTop(4);

    durationLabel.setBounds(row(16));
    durationBox.setBounds(row(26));
    area.removeFromTop(4);

    octaveLabel.setBounds(row(16));
    octaveBox.setBounds(row(26));

    // Note: resized() lays out every control's position regardless of
    // visibility - hidden controls just don't draw. Visible controls
    // still stack in order because row() always consumes space from
    // the remaining area, whether or not the control using it is shown.
}

// Shows or hides each mode-specific control based on the current state of
// the Chord Generator and Arpeggiator toggles, then re-runs resized() so
// the remaining visible controls lay out without gaps.
void A1StarterAudioProcessorEditor::updateVisibility()
{
    bool chordOn = chordToggle.getToggleState();
    bool arpOn = arpToggle.getToggleState();

    // Chord Type only matters when Chord Generator is active.
    chordTypeLabel.setVisible(chordOn);
    chordTypeBox.setVisible(chordOn);

    // Direction, Duration pattern, Octave range, and the speed slider all
    // only matter when the Arpeggiator is active.
    directionToggle.setVisible(arpOn);
    durationLabel.setVisible(arpOn);
    durationBox.setVisible(arpOn);
    octaveLabel.setVisible(arpOn);
    octaveBox.setVisible(arpOn);
    arpSpeedLabel.setVisible(arpOn);
    arpSlider.setVisible(arpOn);

    // Latch only has an effect when both Chord and Arp are on (per the
    // assignment spec), but is shown whenever Chord is on so the user can
    // pre-enable it before also switching Arp on.
    latchToggle.setVisible(chordOn && arpOn);

    resized();
}

void A1StarterAudioProcessorEditor::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &arpSlider) audioProcessor.arpSpeed = (float)arpSlider.getValue();
}

void A1StarterAudioProcessorEditor::buttonClicked(juce::Button* button)
{
    if (button == &chordToggle)          audioProcessor.chordModeOn = chordToggle.getToggleState();
    else if (button == &arpToggle)       audioProcessor.arpModeOn = arpToggle.getToggleState();
    else if (button == &latchToggle)     audioProcessor.latchOn = latchToggle.getToggleState();
    else if (button == &directionToggle) audioProcessor.arpAscending = !directionToggle.getToggleState();

    // Any toggle click can change which controls should be visible.
    updateVisibility();
}

void A1StarterAudioProcessorEditor::comboBoxChanged(juce::ComboBox* box)
{
    if (box == &chordTypeBox)
    {
        switch (chordTypeBox.getSelectedId())
        {
        case 1: audioProcessor.chordType = A1StarterAudioProcessor::ChordType::Major; break;
        case 2: audioProcessor.chordType = A1StarterAudioProcessor::ChordType::Minor; break;
        case 3: audioProcessor.chordType = A1StarterAudioProcessor::ChordType::Dom7;  break;
        }
    }
    else if (box == &durationBox)
    {
        switch (durationBox.getSelectedId())
        {
        case 1: audioProcessor.durationPattern = A1StarterAudioProcessor::DurationPattern::Even; break;
        case 2: audioProcessor.durationPattern = A1StarterAudioProcessor::DurationPattern::Weighted; break;
        case 3: audioProcessor.durationPattern = A1StarterAudioProcessor::DurationPattern::Random; break;
        }
    }
    else if (box == &octaveBox)
    {
        audioProcessor.numOctaves = octaveBox.getSelectedId();
    }
}