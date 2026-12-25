#pragma once
// MIDI Tune (1.1): the notes you play retune the vessel.
//
//   Follow  the last note you play sets the pitch (the Note tuning, or the root of a Chord)
//   Chord   the notes you play together become the vessel's modes, stacked up the octaves
//
// Both hold after you let go, so the vessel stays in tune between phrases: a new
// chord starts with the first note played while nothing is held. Every note can also
// strike the vessel (Note Strike), with its velocity.
//
// Audio thread only, apart from the ui* atomics. Nothing here is saved: a project
// opens tuned by its knobs until you play.

#include "../dsp/Materials.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <bitset>

namespace vessel
{

class MidiNotes
{
public:
    void noteOn (int note, float velocity) noexcept
    {
        note = juce::jlimit (0, 127, note);
        if (held.none()) chord.reset();      // nothing held: this note starts a new chord
        held.set ((size_t) note);
        chord.set ((size_t) note);
        last = note;
        strikes += velocity;
        publish();
    }

    void noteOff (int note) noexcept { held.reset ((size_t) juce::jlimit (0, 127, note)); }
    void allOff() noexcept { held.reset(); }

    /** Velocities of the notes played since the last call, added up. */
    float takeStrikes() noexcept { const float s = strikes; strikes = 0.0f; return s; }

    bool hasNote() const noexcept { return last >= 0; }
    int lastNote() const noexcept { return last; }

    /** The chord as its lowest note and the others in semitones above it (up to 16). */
    int lowestNote() const noexcept
    {
        for (int n = 0; n < 128; ++n) if (chord.test ((size_t) n)) return n;
        return -1;
    }
    dsp::PlayedChord playedChord() const noexcept
    {
        dsp::PlayedChord pc;
        const int lo = lowestNote();
        if (lo < 0) return pc;
        for (int n = lo; n < 128 && pc.count < dsp::kMaxModes; ++n)
            if (chord.test ((size_t) n)) pc.semis[(size_t) pc.count++] = n - lo;
        return pc;
    }

    /** Forget everything (a sound change keeps the notes; this is for tests and resets). */
    void clear() noexcept { held.reset(); chord.reset(); last = -1; strikes = 0.0f; publish(); }

    // UI: the last note played and how many notes the chord has (-1 / 0 before any).
    std::atomic<int> uiLast { -1 }, uiChordCount { 0 };

private:
    void publish() noexcept
    {
        uiLast.store (last, std::memory_order_relaxed);
        uiChordCount.store ((int) chord.count(), std::memory_order_relaxed);
    }

    std::bitset<128> held, chord;
    int last = -1;
    float strikes = 0.0f;
};

} // namespace vessel
