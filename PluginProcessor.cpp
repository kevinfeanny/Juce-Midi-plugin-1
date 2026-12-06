/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/
/**
* Name: Kevin Feanny
* S/N: 219897867
* Course: EECS 4462
* Date: 2026-10-07
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

A1StarterAudioProcessor::A1StarterAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    )
#endif
{
}

A1StarterAudioProcessor::~A1StarterAudioProcessor() {}

const juce::String A1StarterAudioProcessor::getName() const { return JucePlugin_Name; }
bool A1StarterAudioProcessor::acceptsMidi() const { return true; }
bool A1StarterAudioProcessor::producesMidi() const { return true; }
bool A1StarterAudioProcessor::isMidiEffect() const { return true; }
double A1StarterAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int A1StarterAudioProcessor::getNumPrograms() { return 1; }
int A1StarterAudioProcessor::getCurrentProgram() { return 0; }
void A1StarterAudioProcessor::setCurrentProgram(int) {}
const juce::String A1StarterAudioProcessor::getProgramName(int) { return {}; }
void A1StarterAudioProcessor::changeProgramName(int, const juce::String&) {}

// Called once before playback starts (and whenever the sample rate/block size
// changes). Resets all internal state so each new playback session starts clean.
void A1StarterAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    notes.clear();
    playSequence.clear();
    currentIndex = 0;
    lastNoteValue = -1;
    time = 0;
    rate = static_cast<float> (sampleRate);
    currentNoteDuration = static_cast<int> (rate * 0.25); // sensible default before any note plays
    latchedRoot = -1;
    sustainedChordActive = false;
    sustainedChordNotes.clear();
    wasActiveLastBlock = false;
}

void A1StarterAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool A1StarterAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif
    return true;
#endif
}
#endif

// Returns the semitone intervals (relative to the root) that make up the
// currently selected chord type. E.g. Major = root, +4 (major 3rd), +7 (perfect 5th).
juce::Array<int> A1StarterAudioProcessor::getChordIntervals() const
{
    switch (chordType)
    {
    case ChordType::Major: return { 4, 7 };
    case ChordType::Minor: return { 3, 7 };
    case ChordType::Dom7:  return { 4, 7, 10 };
    }
    return {};
}

// Rebuilds the arpeggiator's note sequence from scratch.
//   - If isChordArp is true: builds a chord around rootIfSingle (used for the
//     "chord + arp on a single held note" case from the assignment spec).
//   - Otherwise: builds the sequence directly from whatever notes are
//     currently physically held (plain multi-note arpeggiation).
// Applies octave spanning (numOctaves) and reverses the order if Descending
// is selected.
void A1StarterAudioProcessor::rebuildPlaySequence(int rootIfSingle, bool isChordArp)
{
    juce::Array<int> baseNotes;

    if (isChordArp)
    {
        baseNotes.add(rootIfSingle);
        for (auto interval : getChordIntervals())
            baseNotes.add(rootIfSingle + interval);
    }
    else
    {
        for (auto n : notes)
            baseNotes.add(n);
    }

    std::sort(baseNotes.begin(), baseNotes.end());

    // Stack the base note set across the selected number of octaves
    // (adding 12 semitones per octave).
    playSequence.clear();
    for (int octave = 0; octave < juce::jmax(1, numOctaves); ++octave)
        for (auto n : baseNotes)
            playSequence.add(n + 12 * octave);

    // Reverse the whole sequence for descending playback.
    if (!arpAscending)
    {
        juce::Array<int> reversed;
        for (int i = playSequence.size() - 1; i >= 0; --i)
            reversed.add(playSequence[i]);
        playSequence = reversed;
    }
}

// Computes how long (in samples) the next arpeggiated note should play for,
// based on the selected duration pattern and the Arp Speed slider.
int A1StarterAudioProcessor::nextNoteDuration()
{
    // Base duration derived from the speed slider: higher arpSpeed -> shorter duration.
    auto baseDuration = static_cast<int> (std::ceil(rate * 0.25f * (0.1f + (1.0f - arpSpeed))));

    switch (durationPattern)
    {
    case DurationPattern::Even:
        return baseDuration;

    case DurationPattern::Weighted:
        // The last note in the sequence gets double length; all others get
        // half length, so the pattern lands on a clear "long" beat at the end.
    {
        bool isLastInSequence = (currentIndex == playSequence.size() - 1);
        return isLastInSequence ? baseDuration * 2 : (int)(baseDuration * 0.5f);
    }

    case DurationPattern::Random:
        // Random duration within +/-50% of the base, kept within a
        // reasonable (not too short, not too long) range.
    {
        auto minD = (int)(baseDuration * 0.5f);
        auto maxD = (int)(baseDuration * 1.5f);
        return rng.nextInt(juce::Range<int>(minD, maxD + 1));
    }
    }
    return baseDuration;
}

// The main MIDI processing callback, called once per audio block by the host.
// This is where chord generation, arpeggiation, latch handling, and
// immediate-trigger timing are all implemented.
void A1StarterAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto numSamples = buffer.getNumSamples();

    // --- Case 1: Neither mode on - pure passthrough ---
    // Just track held notes (not strictly needed here, but kept consistent)
    // and let the host's incoming MIDI buffer pass through unmodified.
    if (!chordModeOn && !arpModeOn)
    {
        for (const auto metadata : midi)
        {
            const auto msg = metadata.getMessage();
            if (msg.isNoteOn())  notes.add(msg.getNoteNumber());
            // IMPORTANT: removeValue() removes the element EQUAL to the given
            // value. The similarly-named remove() instead removes the element
            // at a given INDEX - using remove() here was the root cause of a
            // serious note-off bug found during testing.
            else if (msg.isNoteOff()) notes.removeValue(msg.getNoteNumber());
        }
        latchedRoot = -1;
        lastNoteValue = -1;
        return; // pass MIDI through untouched
    }

    // Collect this block's raw incoming note events (with their exact sample
    // offsets) so we can later trigger our own output at the correct offset -
    // this is what makes notes start exactly when the key is pressed, rather
    // than waiting for the next scheduled arpeggiator "tick".
    struct RawEvent { int noteNumber; bool isOn; int samplePos; };
    juce::Array<RawEvent> incoming;

    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            notes.add(msg.getNoteNumber());
            incoming.add({ msg.getNoteNumber(), true, metadata.samplePosition });
        }
        else if (msg.isNoteOff())
        {
            notes.removeValue(msg.getNoteNumber());
            incoming.add({ msg.getNoteNumber(), false, metadata.samplePosition });
        }
    }
    midi.clear(); // we'll add our own output events below

    bool multiNotes = notes.size() > 1;
    bool singleNoteHeld = notes.size() == 1;

    // --- Latch bookkeeping ---
    // Latch only applies in the combined Chord+Arp mode. While a single note
    // is held, remember it as latchedRoot; once more than one note is held,
    // cancel the latch (per the assignment spec).
    if (latchOn && chordModeOn && arpModeOn)
    {
        if (singleNoteHeld) latchedRoot = notes[0];
        else if (multiNotes) latchedRoot = -1;
    }
    else latchedRoot = -1;

    // The "effective" root note to use for chord generation: either the
    // single note currently held, or (if nothing is held but we're latched)
    // the remembered latchedRoot.
    int effectiveRoot = -1;
    if (singleNoteHeld) effectiveRoot = notes[0];
    else if (notes.isEmpty() && latchedRoot >= 0) effectiveRoot = latchedRoot;
    bool haveSingle = effectiveRoot >= 0;

    // True only while we're in the "sustain a static chord" case (Chord on,
    // Arp off, exactly one effective root note).
    bool inChordOnlyBranch = haveSingle && chordModeOn && !arpModeOn;

    // Safety net: the instant we leave chord-only mode for ANY reason
    // (switching modes, releasing the note with no latch, etc.), make sure
    // any still-sounding sustained chord gets properly turned off. This runs
    // on every block regardless of which branch handles the rest of the
    // logic, so no note can ever get silently orphaned mid-chord.
    if (!inChordOnlyBranch && sustainedChordActive)
    {
        for (auto n : sustainedChordNotes) midi.addEvent(juce::MidiMessage::noteOff(1, n), 0);
        sustainedChordActive = false;
        sustainedChordNotes.clear();
    }

    // --- Case 2: Multiple notes held, Arpeggiator OFF ---
    // Per the spec, chord generation only applies to a single held note, and
    // arpeggiation is what's needed for multiple notes - if Arp is off here,
    // there's nothing special to do: just pass the raw notes through.
    if (multiNotes && !arpModeOn)
    {
        for (auto& e : incoming)
        {
            if (e.isOn) midi.addEvent(juce::MidiMessage::noteOn(1, e.noteNumber, (juce::uint8)100), e.samplePos);
            else        midi.addEvent(juce::MidiMessage::noteOff(1, e.noteNumber), e.samplePos);
        }
        if (lastNoteValue > 0) { midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), 0); lastNoteValue = -1; }
        playSequence.clear();
        wasActiveLastBlock = false;
        return;
    }

    // --- Case 3: Single note held, Arpeggiator ON, Chord OFF ---
    // Per the spec, arpeggiation only makes sense with multiple notes - a
    // single note should just sustain normally, not retrigger/cycle. We
    // still track it in lastNoteValue so later code (cleanup, mode switches)
    // knows this note is currently sounding.
    if (singleNoteHeld && arpModeOn && !chordModeOn)
    {
        for (auto& e : incoming)
        {
            if (e.isOn)
            {
                // If a different note was already sounding (shouldn't normally
                // happen here since we're in the single-note branch, but guards
                // against edge cases), turn it off first.
                if (lastNoteValue > 0 && lastNoteValue != e.noteNumber)
                    midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), e.samplePos);
                midi.addEvent(juce::MidiMessage::noteOn(1, e.noteNumber, (juce::uint8)100), e.samplePos);
                lastNoteValue = e.noteNumber;
            }
            else
            {
                midi.addEvent(juce::MidiMessage::noteOff(1, e.noteNumber), e.samplePos);
                if (lastNoteValue == e.noteNumber) lastNoteValue = -1;
            }
        }
        playSequence.clear();
        wasActiveLastBlock = false;
        return;
    }

    // --- Case 4: Chord Generator ON, Arpeggiator OFF, single effective root ---
    // Generates a static chord from the held (or latched) root note and
    // sustains it until release.
    if (inChordOnlyBranch)
    {
        // Clean up any note left sounding from a previous arpeggiator state
        // (e.g. if the user just switched from Arp mode into Chord mode).
        if (lastNoteValue > 0)
        {
            midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), 0);
            lastNoteValue = -1;
        }

        if (!sustainedChordActive)
        {
            juce::Array<int> chordNotes;
            chordNotes.add(effectiveRoot);
            for (auto interval : getChordIntervals()) chordNotes.add(effectiveRoot + interval);

            // Trigger all chord notes at the exact sample offset the key was
            // pressed, not just at the start of the block - this is the
            // "notes start sounding as soon as the user presses a key" fix.
            int offset = incoming.isEmpty() ? 0 : incoming.getFirst().samplePos;
            for (auto n : chordNotes) midi.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), offset);
            sustainedChordNotes = chordNotes;
            sustainedChordActive = true;
        }
        wasActiveLastBlock = false;
        return;
    }

    // --- Case 5: Arpeggiation (plain multi-note, or combined chord+arp) ---
    // Everything below this point handles cycling through playSequence over
    // time: either a plain arpeggio of held notes, or an arpeggiated chord
    // (single note + Chord + Arp both on).

    bool isChordArpCase = haveSingle && chordModeOn && arpModeOn;
    bool notesActive = haveSingle || multiNotes;

    // Nothing to arpeggiate - make sure any previously-sounding note is
    // turned off and stop.
    if (!notesActive)
    {
        if (lastNoteValue > 0) { midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), 0); lastNoteValue = -1; }
        playSequence.clear();
        wasActiveLastBlock = false;
        return;
    }

    // Rebuild the sequence whenever the held notes changed this block, or if
    // we don't have one yet (e.g. just entered this mode).
    bool notesChangedThisBlock = !incoming.isEmpty();
    if (notesChangedThisBlock || playSequence.isEmpty())
        rebuildPlaySequence(isChordArpCase ? effectiveRoot : -1, isChordArpCase);

    // justStarted detects the exact moment arpeggiation begins, so we can
    // restart from the beginning of the sequence and trigger the first note
    // immediately (rather than waiting for the next scheduled tick).
    //
    // NOTE: this must be based on the PREVIOUS block's active state
    // (wasActiveLastBlock), not on whether physical notes are currently held
    // (notes.isEmpty()) - in Latch mode, notes stays empty for the entire
    // duration of playback, so checking notes.isEmpty() here would
    // incorrectly treat every single block as "just started" and the
    // sequence would never advance past index 0. This was a real bug found
    // during testing.
    bool justStarted = notesActive && !wasActiveLastBlock;
    int triggerOffset = incoming.isEmpty() ? 0 : incoming.getFirst().samplePos;

    if (justStarted)
    {
        if (lastNoteValue > 0) { midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), triggerOffset); lastNoteValue = -1; }
        currentIndex = 0;
        if (playSequence.size() > 0)
        {
            lastNoteValue = playSequence[currentIndex];
            midi.addEvent(juce::MidiMessage::noteOn(1, lastNoteValue, (juce::uint8)100), triggerOffset);
        }
        currentNoteDuration = nextNoteDuration();
        time = 0;
    }
    // Otherwise, check whether enough samples have elapsed to advance to the
    // next note in the sequence.
    else if (playSequence.size() > 0 && (time + numSamples) >= currentNoteDuration)
    {
        auto offset = juce::jmax(0, juce::jmin((int)(currentNoteDuration - time), numSamples - 1));
        if (lastNoteValue > 0) { midi.addEvent(juce::MidiMessage::noteOff(1, lastNoteValue), offset); lastNoteValue = -1; }
        currentIndex = (currentIndex + 1) % playSequence.size();
        lastNoteValue = playSequence[currentIndex];
        midi.addEvent(juce::MidiMessage::noteOn(1, lastNoteValue, (juce::uint8)100), offset);
        currentNoteDuration = nextNoteDuration();
        time = 0;
    }

    if (currentNoteDuration > 0)
        time = (time + numSamples) % currentNoteDuration;

    // Remember this block's active state for next time, so justStarted can
    // correctly detect the next genuine start-of-playback transition.
    wasActiveLastBlock = notesActive;
}

bool A1StarterAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* A1StarterAudioProcessor::createEditor() { return new A1StarterAudioProcessorEditor(*this); }
void A1StarterAudioProcessor::getStateInformation(juce::MemoryBlock&) {}
void A1StarterAudioProcessor::setStateInformation(const void*, int) {}

// This creates new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new A1StarterAudioProcessor(); }