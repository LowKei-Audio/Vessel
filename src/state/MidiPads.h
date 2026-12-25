#pragma once
// MIDI pads (1.1): a note for each performance pad (Seal, Shatter, Strike), on one
// channel or any.
//
//   Hold    the pad is on while the note is held (Strike always fires on note-on)
//   Toggle  each note-on flips Seal / Shatter
//
// MIDI acts on the audio thread at once (no message-thread round trip, so a pad
// lands on the beat), alongside the on-screen pad: the engine sees the pad on
// when either the parameter or MIDI holds it. The UI lights pads held by MIDI.
//
// Like the CC map, these settings are the project's, never a preset's.

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace vessel
{

class MidiPads
{
public:
    static constexpr int kPads = 3;
    enum Pad { seal = 0, shatter, strike };
    static constexpr int kDefaultNotes[kPads] = { 36, 37, 38 };   // C1, C#1, D1 (middle C = C3). Other notes play MIDI Tune (MidiNotes.h)

    MidiPads()
    {
        for (int k = 0; k < kPads; ++k) note[(size_t) k].store (kDefaultNotes[k]);
    }

    // --- settings (message thread writes, audio thread reads) -----------------
    std::array<std::atomic<int>, kPads> note;
    std::atomic<int> channel { 0 };        // 0 = any, 1..16
    std::atomic<bool> toggle { false };    // false = hold
    std::atomic<bool> enabled { true };

    // --- audio thread ---------------------------------------------------------
    /** Returns true when the message was for a pad (or on another channel): MIDI Tune
        then ignores it. Every other note goes on to MIDI Tune. */
    bool handle (const juce::MidiMessage& m) noexcept
    {
        activity.fetch_add (1, std::memory_order_relaxed);
        const int ch = channel.load (std::memory_order_relaxed);
        if (ch > 0 && m.getChannel() != ch)
            return true;
        if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            held.fill (false);
            publish();
            return false;   // MIDI Tune releases its notes too
        }
        if (! enabled.load (std::memory_order_relaxed) || ! (m.isNoteOn() || m.isNoteOff()))
            return false;
        const int n = m.getNoteNumber();
        const bool down = m.isNoteOn();   // velocity 0 counts as note-off (JUCE)
        bool pad = false;
        for (int k = 0; k < kPads; ++k)
        {
            if (note[(size_t) k].load (std::memory_order_relaxed) != n)
                continue;
            pad = true;
            if (toggle.load (std::memory_order_relaxed) && k != strike)
            {
                if (down) latched[(size_t) k] = ! latched[(size_t) k];
            }
            else
            {
                held[(size_t) k] = down;
                if (k == strike && down) strikes += m.getFloatVelocity();
            }
        }
        publish();
        return pad;
    }

    /** Strike velocities (0..1 each) received since the last call, added up. */
    float takeStrikes() noexcept { const float s = strikes; strikes = 0.0f; return s; }

    /** Switching modes or turning MIDI pads off releases everything they hold. */
    void syncMode() noexcept
    {
        const bool t = toggle.load (std::memory_order_relaxed), on = enabled.load (std::memory_order_relaxed);
        if (t != lastToggle || ! on)
        {
            held.fill (false);
            latched.fill (false);
            lastToggle = t;
            publish();
        }
    }

    bool active (int pad) const noexcept { return held[(size_t) pad] || latched[(size_t) pad]; }

    // --- UI -------------------------------------------------------------------
    bool uiActive (int pad) const noexcept { return uiOn[(size_t) pad].load (std::memory_order_relaxed); }
    std::uint32_t uiActivity() const noexcept { return activity.load (std::memory_order_relaxed); }

    // --- state ----------------------------------------------------------------
    static inline const juce::Identifier kNode { "MIDIPADS" };

    void writeState (juce::ValueTree& root) const
    {
        auto t = root.getOrCreateChildWithName (kNode, nullptr);
        t.setProperty ("enabled", enabled.load(), nullptr);
        t.setProperty ("channel", channel.load(), nullptr);
        t.setProperty ("toggle", toggle.load(), nullptr);
        for (int k = 0; k < kPads; ++k)
            t.setProperty ("note" + juce::String (k), note[(size_t) k].load(), nullptr);
    }

    /** A state without the node (a project from before 1.1) gets the defaults. */
    void readState (const juce::ValueTree& root)
    {
        const auto t = root.getChildWithName (kNode);
        enabled.store ((bool) t.getProperty ("enabled", true));
        channel.store (juce::jlimit (0, 16, (int) t.getProperty ("channel", 0)));
        toggle.store ((bool) t.getProperty ("toggle", false));
        for (int k = 0; k < kPads; ++k)
            note[(size_t) k].store (juce::jlimit (0, 127, (int) t.getProperty ("note" + juce::String (k), kDefaultNotes[k])));
    }

private:
    void publish() noexcept
    {
        for (int k = 0; k < kPads; ++k)
            uiOn[(size_t) k].store (active (k), std::memory_order_relaxed);
    }

    std::array<bool, kPads> held {}, latched {};
    bool lastToggle = false;
    float strikes = 0.0f;
    std::array<std::atomic<bool>, kPads> uiOn {};
    std::atomic<std::uint32_t> activity { 0 };
};

} // namespace vessel
