/**
* Name: Kevin Feanny
* S/N: 219897867
* Course: EECS 4462
* Date: 2026-10-07
*/
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// The plugin's GUI. Presents controls for every user-facing parameter in
// PluginProcessor, with a dark/neon visual theme, and dynamically shows or
// hides controls depending on which modes (Chord Generator / Arpeggiator)
// are currently active.
class A1StarterAudioProcessorEditor : public juce::AudioProcessorEditor,
    private juce::Slider::Listener,
    private juce::Button::Listener,
    private juce::ComboBox::Listener
{
public:
    A1StarterAudioProcessorEditor(A1StarterAudioProcessor&);
    ~A1StarterAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void sliderValueChanged(juce::Slider* slider) override;
    void buttonClicked(juce::Button* button) override;
    void comboBoxChanged(juce::ComboBox* box) override;

    // Shows/hides each control based on the current Chord Generator /
    // Arpeggiator toggle states, then re-lays-out the remaining visible
    // controls so there's no leftover empty space.
    void updateVisibility();

    A1StarterAudioProcessor& audioProcessor;

    juce::Slider arpSlider;                 // Arpeggiator speed (0 = slow, 1 = fast)
    juce::Label  arpSpeedLabel;
    juce::ToggleButton chordToggle{ "Chord Generator" };
    juce::ToggleButton arpToggle{ "Arpeggiator" };
    juce::ToggleButton latchToggle{ "Latch" };
    juce::ToggleButton directionToggle{ "Descending" };
    juce::ComboBox chordTypeBox;            // Major / Minor / Dominant 7th
    juce::Label    chordTypeLabel;
    juce::ComboBox durationBox;             // Even / Weighted / Random
    juce::Label    durationLabel;
    juce::ComboBox octaveBox;               // 1-4 octaves
    juce::Label    octaveLabel;

    // Theme colours: black background, neon green accents/text throughout.
    static const juce::Colour neonGreen;
    static const juce::Colour bgBlack;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(A1StarterAudioProcessorEditor)
};