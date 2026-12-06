/**
* Name: Kevin Feanny
* S/N: 219897867
* Course: EECS 4462
* Date: 2026-10-07
*/
#pragma once
#include <JuceHeader.h>

// Main audio/MIDI processor for the Chord Generator / Arpeggiator plugin.
// This class receives MIDI note events from the host, and depending on the
// user's mode selections, either passes them through unmodified, generates
// a chord from a single held note, arpeggiates multiple held notes, or
// combines both behaviours at once.
class A1StarterAudioProcessor : public juce::AudioProcessor
{
public:
    // Which chord type to generate when Chord Generator mode is active.
    enum class ChordType { Major, Minor, Dom7 };

    // Which note-duration pattern the arpeggiator uses when cycling notes.
    enum class DurationPattern { Even, Weighted, Random };

    // --- User-facing parameters, set directly by the GUI (PluginEditor) ---
    float arpSpeed = 0.5f;              // 0.0 (slow) to 1.0 (fast)
    bool chordModeOn = false;           // Chord Generator toggle
    bool arpModeOn = true;              // Arpeggiator toggle
    bool latchOn = false;               // Latch toggle (only meaningful when both modes are on)
    bool arpAscending = true;           // false = descending arpeggio order
    ChordType chordType = ChordType::Major;
    DurationPattern durationPattern = DurationPattern::Even;
    int numOctaves = 1;                 // How many octaves the arpeggio spans

    A1StarterAudioProcessor();
    ~A1StarterAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    // The core processing callback. Called repeatedly by the host audio engine;
    // this is where all MIDI logic for chord generation and arpeggiation lives.
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    // Currently physically held note numbers (updated directly from incoming
    // MIDI note-on/note-off events). A SortedSet keeps them ordered and unique.
    juce::SortedSet<int> notes;

    // The full ordered list of notes the arpeggiator is currently cycling
    // through (built by rebuildPlaySequence whenever the held notes or mode change).
    juce::Array<int> playSequence;

    int currentIndex = 0;        // Position within playSequence the arpeggiator is currently on
    int lastNoteValue = -1;      // The MIDI note number currently sounding from the arpeggiator (-1 = none)
    int time = 0;                // Sample-accurate timer counting toward the next arpeggiator step
    int currentNoteDuration = 0; // How many samples the current arpeggiated note should last
    float rate = 44100.0f;       // Host sample rate, captured in prepareToPlay

    // Tracks whether the arpeggiator/chord was sounding on the *previous*
    // processBlock call. Used to detect the exact moment playback should
    // restart from the beginning of the sequence (see 'justStarted' in .cpp) -
    // this has to be a persistent flag rather than checking "notes is empty"
    // directly, since in Latch mode notes stays empty for the whole duration
    // of playback.
    bool wasActiveLastBlock = false;

    // --- Latch-mode and sustained-chord state ---
    int latchedRoot = -1;                  // The root note "remembered" by latch mode after release
    bool sustainedChordActive = false;     // True while a chord is currently sounding in Chord-only mode
    juce::Array<int> sustainedChordNotes;  // The exact notes of the currently sustained chord

    juce::Random rng; // Used for the "Random" duration pattern

    // Rebuilds playSequence from scratch: either from the currently held notes
    // (plain arpeggiator), or from a generated chord around rootIfSingle
    // (combined chord+arp mode). Applies octave spanning and direction (asc/desc).
    void rebuildPlaySequence(int rootIfSingle, bool isChordArp);

    // Returns the semitone offsets to add to a root note to form the
    // currently selected chord type (e.g. Major = {4, 7}).
    juce::Array<int> getChordIntervals() const;

    // Computes how long (in samples) the next arpeggiated note should last,
    // based on the selected duration pattern.
    int nextNoteDuration();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(A1StarterAudioProcessor)
};