#pragma once
// Preset browsing (factory + user), saving, A/B comparison and the
// "Pour Me" randomizer. Message-thread only (called from the UI).
//
// A preset is a complete patch: every parameter plus the mod matrix.

#include "FactoryPresets.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace vessel
{

class VesselProcessor;

class PresetManager : public juce::ChangeBroadcaster
{
public:
    struct Entry
    {
        juce::String name, category, description;
        int factoryIndex = -1;   // >= 0 for factory presets
        juce::File file;         // for user presets
    };

    static constexpr const char* kExtension = ".vessel";

    explicit PresetManager (VesselProcessor& p);

    const juce::Array<Entry>& getEntries() const noexcept { return entries; }
    int getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentName() const;
    juce::String getCurrentDescription() const;
    void load (int index);
    void next()     { step (+1); }
    void previous() { step (-1); }
    void refreshUserPresets();

    static juce::File getUserPresetFolder();
    bool saveUserPreset (const juce::String& name);

    // "Pour Me": a random but musical patch. Same seed = same patch.
    void randomize (std::uint32_t seed);

    bool isBActive() const noexcept { return activeSlot == 1; }
    void selectSlot (int slot);
    void copyActiveToOther();

    void restoreSelectionFromState();

    // Favorites (1.1), kept in Documents\Vessel\Favorites.txt.
    bool isFavorite (const Entry& e) const { return favorites.contains (favoriteKey (e)); }
    void toggleFavorite (const Entry& e);

    // 1.1: the other A/B slot in the saved project, so Morph survives a reload.
    void writeCompare (juce::ValueTree& root) const;      // any thread
    void readCompare (const juce::ValueTree& compare);

    // Builds the full patch tree for a factory preset (also used by tests).
    juce::ValueTree buildFactoryPatch (const FactoryPreset& fp) const;

private:
    void step (int delta);
    void publish();   // tell the processor about the other slot (Morph)
    void setSlotState (int slot, const juce::ValueTree& t);
    static juce::String favoriteKey (const Entry& e) { return e.category + "/" + e.name; }
    void loadFavorites();
    void applyTree (const juce::ValueTree& tree, const juce::String& name);

    VesselProcessor& proc;
    juce::Array<Entry> entries;
    int currentIndex = 0;
    int activeSlot = 0;
    juce::ValueTree slots[2];
    juce::CriticalSection slotLock;   // a host may save (writeCompare) off the message thread
    juce::StringArray favorites;
};

} // namespace vessel
