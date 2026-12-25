#pragma once
// MIDI learn (1.1, shared across the family): right-click a control -> "MIDI Learn", move a
// hardware knob, and that CC now drives the parameter.
//
// Threading: the audio thread only touches atomics (handleCc). The message thread applies
// pending values to the parameters (so hosts see an ordinary parameter change and can
// record it as automation) via applyPending(), from the processor's timer. One CC drives
// one parameter; learning a CC that is already mapped moves it.
//
// The map is part of the project (saved with the session), never of a preset.

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>

namespace lowkei
{
class MidiLearn
{
public:
    static constexpr int kNumCc = 128;

    explicit MidiLearn (juce::AudioProcessor& processor)
        : proc (processor), pending ((size_t) processor.getParameters().size())
    {
        for (auto& c : ccToParam) c.store (-1);
        for (auto& p : pending) p.store (-1.0f);
    }

    // --- Message thread ---
    void startLearning (int paramIndex) noexcept { learning.store (paramIndex); }
    void cancelLearning() noexcept               { learning.store (-1); }
    int  learningParam() const noexcept          { return learning.load(); }

    void clearParam (int paramIndex) noexcept
    {
        for (auto& c : ccToParam)
            if (c.load() == paramIndex) c.store (-1);
        mapChanged.store (true);
    }
    void clearAll() noexcept
    {
        for (auto& c : ccToParam) c.store (-1);
        mapChanged.store (true);
    }
    int ccForParam (int paramIndex) const noexcept
    {
        for (int cc = 0; cc < kNumCc; ++cc)
            if (ccToParam[(size_t) cc].load() == paramIndex) return cc;
        return -1;
    }
    int paramForCc (int cc) const noexcept { return cc >= 0 && cc < kNumCc ? ccToParam[(size_t) cc].load() : -1; }

    /** Applies CC values received since the last call; true when something changed. */
    bool applyPending()
    {
        bool any = mapChanged.exchange (false);
        const auto& params = proc.getParameters();
        for (size_t i = 0; i < pending.size() && i < (size_t) params.size(); ++i)
        {
            const float v = pending[i].exchange (-1.0f);
            if (v < 0.0f) continue;
            auto* p = params[(int) i];
            if (std::abs (p->getValue() - v) < 1.0e-6f) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
            any = true;
        }
        return any;
    }

    void writeState (juce::ValueTree& root) const
    {
        auto map = root.getOrCreateChildWithName (kMidiMap, nullptr);
        map.removeAllChildren (nullptr);
        const auto& params = proc.getParameters();
        for (int cc = 0; cc < kNumCc; ++cc)
        {
            const int p = ccToParam[(size_t) cc].load();
            if (p < 0 || p >= params.size()) continue;
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (params[p]))
            {
                juce::ValueTree m (kMap);
                m.setProperty (kCc, cc, nullptr);
                m.setProperty (kParam, withId->paramID, nullptr);
                map.appendChild (m, nullptr);
            }
        }
    }

    /** A state with no map (any 2.x project) clears it. */
    void readState (const juce::ValueTree& root)
    {
        for (auto& c : ccToParam) c.store (-1);
        const auto map = root.getChildWithName (kMidiMap);
        const auto& params = proc.getParameters();
        for (const auto& m : map)
        {
            const int cc = (int) m.getProperty (kCc, -1);
            const auto id = m.getProperty (kParam).toString();
            if (cc < 0 || cc >= kNumCc) continue;
            for (int i = 0; i < params.size(); ++i)
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (params[i]); withId != nullptr && withId->paramID == id)
                {
                    ccToParam[(size_t) cc].store (i);
                    break;
                }
        }
        mapChanged.store (true);
    }

    // --- Audio thread ---
    void handleCc (int cc, int value) noexcept
    {
        if (cc < 0 || cc >= kNumCc) return;
        if (const int target = learning.load(); target >= 0)
        {
            for (auto& c : ccToParam)                // one CC per parameter
                if (c.load() == target) c.store (-1);
            ccToParam[(size_t) cc].store (target);
            learning.store (-1);
            mapChanged.store (true);
        }
        const int param = ccToParam[(size_t) cc].load();
        if (param >= 0 && param < (int) pending.size())
            pending[(size_t) param].store ((float) value / 127.0f);
    }

    static inline const juce::Identifier kMidiMap { "MIDIMAP" }, kMap { "MAP" }, kCc { "cc" }, kParam { "param" };

private:
    juce::AudioProcessor& proc;
    std::array<std::atomic<int>, kNumCc> ccToParam;
    std::atomic<int> learning { -1 };
    std::atomic<bool> mapChanged { false };
    std::vector<std::atomic<float>> pending;   // per parameter: latest normalised value, < 0 = none
};
} // namespace lowkei
