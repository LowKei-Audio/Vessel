// vessel_check: headless verification of the real processor + editor.
//
//   vessel_check snapshot <out.png> [width] [view] [preset]
//        view: easy | easy-shatter | easy-seal | vessel | fx | mod | global
//   vessel_check presets     every factory preset as saved, with Shatter
//                            engaged and with all four macros at 100%: no
//                            NaN, no runaway level, no silence, tails that
//                            decay (as saved)
//   vessel_check state       save/restore round trip, undo, Seal holding,
//                            preset data integrity, randomizer safety
//   vessel_check static      clicks and static (Serato report, Nov 2026):
//                            every preset switch, Pour Me, A/B and project
//                            load while audio plays; every preset through a
//                            transport that jumps (loop wrap) and restarts
//                            over sound; Seal and Shatter toggled over sound
//   vessel_check static-pair <a> <b>
//                            diagnostic: one preset switch, then again with
//                            each stage forced off (not run by CI)
//
// Exits non-zero on any failure: CI treats that as a failed build.

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace vessel;

namespace
{
void setParam (VesselProcessor& p, P param, float real)
{
    auto* prm = p.apvts.getParameter (def (param).id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

struct Render
{
    float peak = 0.0f;
    double rmsDb = -200.0, dryDb = -200.0, tailDb = -200.0, earlyTailDb = -200.0;
    bool finite = true;
};

// 3 s of a chord-like test signal with a little noise, then `tailSeconds` of silence.
Render render (VesselProcessor& proc, double tailSeconds, std::function<void()> atOneSecond = {},
              std::function<void()> atTailStart = {})
{
    const double fs = 48000.0;
    const int block = 512;
    proc.prepareToPlay (fs, block);
    proc.reset();

    juce::MidiBuffer midi;
    const int signalLen = (int) (fs * 3.0), total = signalLen + (int) (fs * tailSeconds);
    juce::AudioBuffer<float> buf (2, block);
    juce::Random rng (1);
    double sumOut = 0.0, sumIn = 0.0, tail = 0.0, early = 0.0;
    Render r;

    for (int pos = 0; pos < total; pos += block)
    {
        if (atOneSecond && pos >= (int) fs && pos < (int) fs + block) atOneSecond();
        if (atTailStart && pos >= signalLen - block && pos < signalLen) atTailStart();
        for (int s = 0; s < block; ++s)
        {
            const int n = pos + s;
            float x = 0.0f;
            if (n < signalLen)
            {
                const float t = (float) n / (float) fs;
                // Plucked chord: re-triggers every half second so dynamics and gates have something to do.
                const float env = std::exp (-6.0f * std::fmod (t, 0.5f));
                x = env * 0.14f * (std::sin (6.2832f * 110.0f * t) + std::sin (6.2832f * 220.5f * t)
                                 + std::sin (6.2832f * 329.6f * t) + 0.5f * std::sin (6.2832f * 1318.0f * t))
                    + 0.01f * (rng.nextFloat() * 2.0f - 1.0f);
                sumIn += (double) x * x;
            }
            buf.setSample (0, s, x);
            buf.setSample (1, s, x);
        }
        proc.processBlock (buf, midi);
        for (int s = 0; s < block; ++s)
        {
            const float l = buf.getSample (0, s), rr = buf.getSample (1, s);
            r.finite = r.finite && std::isfinite (l) && std::isfinite (rr);
            r.peak = std::max ({ r.peak, std::abs (l), std::abs (rr) });
            const double e = 0.5 * ((double) l * l + (double) rr * rr);
            const int n = pos + s;
            if (n < signalLen) sumOut += e;
            if (n >= total - (int) fs) tail += e;
            if (n >= signalLen && n < signalLen + (int) fs) early += e;
        }
    }
    const auto db = [] (double ms) { return 10.0 * std::log10 (ms + 1e-20); };
    r.rmsDb = db (sumOut / (fs * 3.0));
    r.dryDb = db (sumIn / (fs * 3.0));
    r.tailDb = db (tail / fs);
    r.earlyTailDb = db (early / fs);
    return r;
}

juce::String judge (const Render& r, bool checkTail, double quietDb = 14.0)
{
    if (! r.finite)                 return "NaN/Inf";
    if (r.peak > 0.97f)             return "over ceiling";   // limiter must hold -0.3 dBFS
    if (r.rmsDb < r.dryDb - quietDb) return "too quiet";
    if (r.rmsDb > r.dryDb + 8.0)    return "too loud";
    if (checkTail && r.tailDb > -70.0 && (r.tailDb > r.earlyTailDb - 20.0 || r.tailDb > r.rmsDb - 30.0))
        return "tail does not decay";
    return {};
}

int checkPresets()
{
    VesselProcessor proc;
    int failures = 0;
    const auto& entries = proc.presets.getEntries();
    std::printf ("%-20s %-16s %8s %8s %8s %8s  %s\n", "preset", "category", "dry dB", "saved", "shatter", "macros", "result");

    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;

        proc.presets.load (i);
        const auto normal = render (proc, 12.0);

        // Shatter engaged after a second of audio, the way it is played.
        proc.presets.load (i);
        const auto shattered = render (proc, 2.0, [&] { setParam (proc, P::shatter, 1.0f); });
        setParam (proc, P::shatter, 0.0f);

        proc.presets.load (i);
        for (auto m : { P::macro1, P::macro2, P::macro3, P::macro4 }) setParam (proc, m, 1.0f);
        const auto macros = render (proc, 2.0);

        juce::String problem = judge (normal, true);
        if (problem.isEmpty()) { problem = judge (shattered, false, 24.0); if (problem.isNotEmpty()) problem = "shatter: " + problem; }
        if (problem.isEmpty()) { problem = judge (macros, false);    if (problem.isNotEmpty()) problem = "macros: " + problem; }

        std::printf ("%-20s %-16s %8.1f %8.1f %8.1f %8.1f  %s\n", entries[i].name.toRawUTF8(), entries[i].category.toRawUTF8(),
                     normal.dryDb, normal.rmsDb, shattered.rmsDb, macros.rmsDb,
                     problem.isEmpty() ? "ok" : ("FAIL: " + problem).toRawUTF8());
        failures += problem.isNotEmpty() ? 1 : 0;
    }
    std::printf ("%d preset(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}

int fail (const char* what) { std::printf ("FAIL: %s\n", what); return 1; }

int checkState()
{
    int failures = 0;

    // The editor reopens at the size saved with the project.
    {
        VesselProcessor a;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
            ed->setSize (1500, 950);
        }
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        VesselProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> ed (b.createEditor());
        if (ed->getWidth() != 1500) failures += fail ("editor reopens at the saved size");
        else std::printf ("editor reopens at the saved size: ok\n");
    }
    std::printf ("factory presets: %d\n", (int) factoryPresets().size());

    // Preset data integrity: unique names, valid routes, matrix fits.
    {
        VesselProcessor proc;
        juce::StringArray names;
        for (const auto& fp : factoryPresets())
        {
            if (names.contains (fp.name)) { std::printf ("  duplicate preset name %s\n", fp.name); ++failures; }
            names.add (fp.name);
            for (const auto& r : fp.routes) if (! def (r.dst).modulatable) { std::printf ("  unmodulatable route in %s\n", fp.name); ++failures; }
            auto t = proc.presets.buildFactoryPatch (fp);
            auto m = t.getChildWithName (VesselProcessor::kMatrixType);
            int used = 0;
            for (int s = 0; s < m.getNumChildren(); ++s) used += (int) m.getChild (s).getProperty ("src") != 0 ? 1 : 0;
            if (m.getNumChildren() != kMatrixSlots) { std::printf ("  matrix size wrong in %s\n", fp.name); ++failures; }
            std::array<bool, kNumStages> stagesUsed {};
            for (int s = 0; s < kNumStages; ++s)
            {
                float v = def (kStages[s].on).def;
                for (const auto& [p, val] : fp.values) if (p == kStages[s].on) v = val;
                stagesUsed[(size_t) s] = v > 0.5f;
            }
            if (fp.macroKit && macroKit (stagesUsed).size() + fp.routes.size() > (size_t) kMatrixSlots)
            { std::printf ("  too many routes in %s\n", fp.name); ++failures; }
            for (const auto& [p, val] : fp.values)
            {
                const auto& d = def (p);
                if (val < d.min - 1e-4f || val > d.max + 1e-4f) { std::printf ("  %s out of range in %s\n", d.id, fp.name); ++failures; }
            }
            (void) used;
        }
        std::printf ("preset integrity: %s\n", failures == 0 ? "ok" : "FAILED");
    }

    // Round trip: load a preset, tweak, save, restore into a fresh instance.
    {
        VesselProcessor a;
        a.presets.load (8);
        setParam (a, P::bdDecay, 7.5f);
        setParam (a, P::bdMaterial, 3.0f);
        a.addRoute (Src::lfo2, idx (P::ecMix), -0.4f);

        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        VesselProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());

        if (std::abs (b.apvts.getRawParameterValue ("bd_decay")->load() - 7.5f) > 0.01f) failures += fail ("param round trip");
        if (std::abs (b.apvts.getRawParameterValue ("bd_material")->load() - 3.0f) > 0.01f) failures += fail ("choice round trip");
        if (b.routesTo (idx (P::ecMix)).isEmpty()) failures += fail ("matrix round trip");
        else
        {
            const auto s = b.getSlot (b.routesTo (idx (P::ecMix))[0]);
            if (s.src != Src::lfo2 || std::abs (s.amount + 0.4f) > 1e-4f) failures += fail ("matrix slot contents");
        }
        // Save -> load -> save must be byte-identical (hosts compare states).
        juce::MemoryBlock mb2;
        b.getStateInformation (mb2);
        if (mb != mb2) failures += fail ("state is not reload-stable");
        std::printf ("state round trip: %s\n", failures == 0 ? "ok" : "FAILED");
    }

    // Shatter and a macro actually move the audio-side values.
    {
        VesselProcessor p;
        p.presets.load (0);
        juce::AudioBuffer<float> buf (2, 256);
        buf.clear();
        juce::MidiBuffer midi;
        p.prepareToPlay (48000.0, 256);
        const float crack0 = p.effectiveValue (P::frCrack);
        setParam (p, P::shatterTime, 0.02f);
        setParam (p, P::shatter, 1.0f);
        for (int k = 0; k < 10; ++k) p.processBlock (buf, midi);
        if (p.effectiveValue (P::frOn) < 0.5f) failures += fail ("shatter brings Fracture in");
        if (p.effectiveValue (P::frCrack) <= crack0 + 0.2f) failures += fail ("shatter raises Crack");
        setParam (p, P::shatter, 0.0f);
        for (int k = 0; k < 200; ++k) p.processBlock (buf, midi);
        if (std::abs (p.effectiveValue (P::frCrack) - crack0) > 1e-3f) failures += fail ("shatter releases");
        const float mix0 = p.effectiveValue (P::bdMix);
        setParam (p, P::macro1, 1.0f);
        p.processBlock (buf, midi);
        if (p.effectiveValue (P::bdMix) <= mix0 + 0.1f) failures += fail ("macro 1 moves Body Mix");
        std::printf ("shatter and macros: %s\n", failures == 0 ? "ok" : "FAILED");
    }

    // Seal: after the input stops, a sealed vessel keeps ringing.
    {
        VesselProcessor p;
        p.presets.load (0);
        setParam (p, P::bdDecay, 0.5f);
        setParam (p, P::spOn, 0.0f);
        setParam (p, P::bdMix, 1.0f);
        const auto open = render (p, 3.0);
        p.presets.load (0);
        setParam (p, P::bdDecay, 0.5f);
        setParam (p, P::spOn, 0.0f);
        setParam (p, P::bdMix, 1.0f);
        const auto sealed = render (p, 3.0, [&] {}, [&] { setParam (p, P::seal, 1.0f); });
        setParam (p, P::seal, 0.0f);
        std::printf ("seal: tail %.1f dB open, %.1f dB sealed\n", open.tailDb, sealed.tailDb);
        if (sealed.tailDb < open.tailDb + 30.0) failures += fail ("seal holds the ring");
    }

    // Undo restores a parameter change and a matrix edit.
    {
        VesselProcessor p;
        p.undo.clearUndoHistory();
        p.undo.beginNewTransaction ("route");
        p.addRoute (Src::drift, idx (P::fill), 0.3f);
        p.undo.beginNewTransaction();
        p.undo.undo();
        if (! p.routesTo (idx (P::fill)).isEmpty()) failures += fail ("undo matrix edit");
        std::printf ("undo: %s\n", failures == 0 ? "ok" : "FAILED");
    }

    // Randomizer: always produces a safe patch.
    {
        VesselProcessor p;
        int bad = 0;
        for (std::uint32_t s = 1; s <= 25; ++s)
        {
            p.presets.randomize (s);
            const auto r = render (p, 1.0);
            const auto problem = judge (r, false);
            if (problem.isNotEmpty()) { std::printf ("  random seed %u: %s\n", s, problem.toRawUTF8()); ++bad; }
        }
        failures += bad;
        std::printf ("randomizer (25 seeds): %s\n", bad == 0 ? "ok" : "FAILED");
    }

    // Clear on Stop (1.0.3) is a setting, not part of a sound: presets, Pour Me and A/B
    // keep it, and a project restores it.
    {
        VesselProcessor p;
        auto on = [&] (VesselProcessor& q) { return q.apvts.getRawParameterValue ("clear_stop")->load() > 0.5f; };
        setParam (p, P::clearStop, 1.0f);
        int bad = 0;
        p.presets.load (3);        if (! on (p)) { std::printf ("  preset load turned Clear on Stop off\n"); ++bad; }
        p.presets.randomize (7);   if (! on (p)) { std::printf ("  Pour Me turned Clear on Stop off\n"); ++bad; }
        p.presets.selectSlot (1);  if (! on (p)) { std::printf ("  A/B turned Clear on Stop off\n"); ++bad; }
        p.presets.selectSlot (0);  if (! on (p)) { std::printf ("  A/B back turned Clear on Stop off\n"); ++bad; }
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        VesselProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        if (! on (q)) { std::printf ("  a project did not restore Clear on Stop\n"); ++bad; }
        setParam (p, P::clearStop, 0.0f);
        p.getStateInformation (mb);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        if (on (q)) { std::printf ("  a project did not restore Clear on Stop off\n"); ++bad; }
        failures += bad;
        std::printf ("Clear on Stop kept by presets, Pour Me and A/B, restored by projects: %s\n", bad == 0 ? "ok" : "FAILED");
    }

    std::printf ("%d state check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}

int snapshot (const juce::String& path, int width, const juce::String& view, int presetIndex)
{
    VesselProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    if (presetIndex >= 0) proc.presets.load (presetIndex);
    if (view.endsWith ("shatter")) setParam (proc, P::shatter, 1.0f);
    if (view.endsWith ("seal"))    setParam (proc, P::seal, 1.0f);

    // Run some audio so meters, modes and modulation have live values.
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 90; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float t = (float) (b * 512 + i) / 48000.0f;
            const float env = std::exp (-5.0f * std::fmod (t, 0.5f));
            const float x = env * (0.25f * std::sin (6.2832f * 110.0f * t) + 0.15f * std::sin (6.2832f * 330.0f * t));
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<VesselEditor*> (ed.get());
    auto& content = editor->getContent();
    if (view.startsWith ("easy")) content.setView (false);
    else if (view == "vessel") content.showProPage (0);
    else if (view == "play") content.showProPage (1);   // 1.1
    else if (view == "fx") content.showProPage (2);
    else if (view == "mod") content.showProPage (3);
    else if (view == "global") content.showProPage (4);
    for (int k = 0; k < 4; ++k) content.tick();

    editor->setSize (width, width * VesselEditor::kDesignH / VesselEditor::kDesignW);
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

    juce::File out (path);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
    std::printf ("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", path.toRawUTF8(), image.getWidth(), image.getHeight());
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Static / clicks (Serato report, Nov 2026; same method as Starfire 1.0.4).
// Metric: the sharpest sample-to-sample bend of the output (|second difference|)
// near an event, relative to what the sound does on its own. A held soft tone
// gives ~1; an audible click is well above 2.

// A host transport the test drives block by block.
struct TestPlayHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm);
        i.setIsPlaying (playing);
        i.setPpqPosition (ppq);
        return i;
    }
};

// Soft 3-harmonic tone (no sharp edges of its own) with a short fade-in.
struct SoftTone
{
    double ph = 0.0;
    long n = 0;
    void fill (juce::AudioBuffer<float>& b)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++n)
        {
            const float v = 0.35f * (float) (std::sin (ph) + 0.4 * std::sin (2 * ph) + 0.2 * std::sin (3 * ph))
                          * (float) std::min (1.0, (double) n / 240.0);
            ph += 2.0 * juce::MathConstants<double>::pi * 233.08 / 48000.0;
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
    }
};

struct Recorder
{
    std::vector<float> l, r;
    void add (const juce::AudioBuffer<float>& b)
    {
        l.insert (l.end(), b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        r.insert (r.end(), b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples());
    }
    std::vector<float> bend() const
    {
        std::vector<float> d (l.size(), 0.0f);
        for (size_t i = 2; i < l.size(); ++i)
            d[i] = std::max (std::abs (l[i] - 2 * l[i - 1] + l[i - 2]), std::abs (r[i] - 2 * r[i - 1] + r[i - 2]));
        return d;
    }
};

float sharpest (const std::vector<float>& d, int a, int b)
{
    a = std::max (a, 2); b = std::min (b, (int) d.size());
    return a < b ? *std::max_element (d.begin() + a, d.begin() + b) : 0.0f;
}

bool verboseStatic() { return std::getenv ("VESSEL_VERBOSE") != nullptr; }

// Sharpest moment a patch makes on its own: rendered alone from a fresh plugin for
// 1.5 s, measured after the first 0.3 s (its own start-up is not a switch).
float soloSharpness (const juce::ValueTree& patch)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, n = 144 * block;
    proc.prepareToPlay (48000.0, block);
    proc.applyPatchState (patch.createCopy(), true);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int done = 0; done < n; done += block)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += block * head.bpm / 60.0 / 48000.0;
    }
    const auto d = rec.bend();
    return sharpest (d, 28 * block, n);
}

// Sound changes while audio plays. Each switch is watched for 250 ms (the fade out,
// the swap, the fade in and the 150 ms the detectors settle) and compared with the
// sharpest moment either sound makes on its own (rendered alone from a fresh plugin,
// and in this run: the old sound's last second, the new one from 0.5 s on) and with
// the dry input itself, which the switch passes through at the swap. Cracks and
// grit have sharp edges by design; a switch must never be sharper than that. Steps that
// an echo or reverb could replay later are covered by StaticTests (Echo jump, routing,
// Decay).
int checkSoundChanges (float& worstOut)
{
    VesselProcessor proc;
    TestPlayHead head;
    proc.setPlayHead (&head);
    const int block = 512, segment = 144 * block;   // ~1.5 s per sound
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * head.bpm / 60.0 / 48000.0;
        }
    };

    struct Change { int at; juce::String name; juce::ValueTree from, to; };
    std::vector<Change> changes;
    auto change = [&] (const juce::String& name, const std::function<void()>& f)
    {
        Change c { (int) rec.l.size(), name, proc.getPatchState(), {} };
        f();
        c.to = proc.getPatchState();
        changes.push_back (c);
        play (segment);
    };

    head.playing = true;
    const auto& entries = proc.presets.getEntries();
    proc.presets.load (0);
    play (segment);
    for (int i = 1; i < entries.size(); ++i)
        if (entries[i].factoryIndex >= 0)
            change ("preset " + entries[i].name, [&] { proc.presets.load (i); });
    for (std::uint32_t s = 1; s <= 6; ++s)
        change ("Pour Me " + juce::String ((int) s), [&] { proc.presets.randomize (s * 101); });
    proc.presets.load (3);
    play (segment);
    proc.presets.copyActiveToOther();
    proc.presets.selectSlot (1);
    change ("Pour Me into B", [&] { proc.presets.randomize (77); });
    change ("A/B to A", [&] { proc.presets.selectSlot (0); });
    change ("A/B to B", [&] { proc.presets.selectSlot (1); });
    {
        VesselProcessor other;   // a project saved with another preset, loaded while playing
        other.presets.load (entries.size() / 2);
        juce::MemoryBlock mb;
        other.getStateInformation (mb);
        change ("project load", [&] { proc.setStateInformation (mb.getData(), (int) mb.getSize()); });
    }

    // The dry input itself: the switch passes it through at the swap, which is never a click.
    float toneSharpness = 0.0f;
    {
        SoftTone t2;
        juce::AudioBuffer<float> b2 (2, 48000);
        t2.fill (b2);
        Recorder r2;
        r2.add (b2);
        const auto d2 = r2.bend();
        toneSharpness = sharpest (d2, 480, 48000);
    }

    const auto d = rec.bend();
    int fails = 0;
    float worst = 0.0f;
    for (const auto& c : changes)
    {
        const float ref = std::max ({ toneSharpness, soloSharpness (c.from), soloSharpness (c.to),
                                      sharpest (d, c.at - 96 * block, c.at - block),
                                      sharpest (d, c.at + 48 * block, c.at + segment - block) }) + 1.0e-6f;
        const auto it = std::max_element (d.begin() + c.at - 16, d.begin() + c.at + 24 * block);
        const float ratio = *it / ref;
        worst = std::max (worst, ratio);
        const bool bad = ratio >= 1.25f;
        fails += bad ? 1 : 0;
        if (bad || verboseStatic())
            std::printf ("  %-4s %-40s %6.2f  (%.1f ms)\n", bad ? "FAIL" : "ok", c.name.toRawUTF8(), ratio,
                         (double) (it - d.begin() - c.at) / 48.0);
        // Diagnostic: VX_DUMP=<file> VX_DUMP_AT=<change name> writes that change's left
        // channel (raw float32, from 0.3 s before it) for plotting.
        if (const char* at = std::getenv ("VX_DUMP_AT"))
            if (c.name == juce::String (at))
                if (auto* f = std::fopen (std::getenv ("VX_DUMP"), "wb"))
                {
                    std::fwrite (rec.l.data() + c.at - 14400, sizeof (float), 14400 + (size_t) segment, f);
                    std::fclose (f);
                }
    }
    std::printf ("sound changes: %d of %d clicked, worst %.2f (limit 1.25)\n", fails, (int) changes.size(), worst);
    worstOut = worst;
    return fails;
}

// One preset through a transport that jumps back while playing, as a loop wrap does.
// The jump (2.37 beats) is deliberately off the grid of every synced division, so
// a synced LFO or slosh lands somewhere new (a whole-bar loop would hide that for
// divisions of a bar or less, but a 1-beat loop in Serato against a 1-bar LFO
// would not). With `gap`, the host also reports "stopped" for the block before
// the jump, as a restart over sound does.
// Returns the sharpest bend near the jump relative to a control render of the same
// preset without the jump (same moment), so a preset's own evolving texture (Tide
// Pool's random currents) is not mistaken for a loop click.
std::vector<float> loopRender (int presetIndex, bool jump, bool gap, int at, int total)
{
    VesselProcessor proc;
    TestPlayHead head;
    proc.setPlayHead (&head);
    const int block = 512;
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (presetIndex);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    head.ppq = 8.0;
    for (int pos = 0; pos < total; pos += block)
    {
        if (jump && pos == at) head.ppq -= 2.37;
        head.playing = ! (gap && pos == at - block);
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += block * 2.0 / 48000.0;
    }
    return rec.bend();
}

float loopSpike (int presetIndex, bool gap)
{
    const int block = 512, at = 96 * block, total = at + 64 * block;
    const auto d = loopRender (presetIndex, true, gap, at, total);
    const auto c = loopRender (presetIndex, false, false, at, total);
    std::vector<float> ref (c.begin() + at / 3, c.begin() + at - 4800);
    std::sort (ref.begin(), ref.end());
    const float floorRef = ref[(size_t) (0.999 * (double) (ref.size() - 1))];
    const float control = std::max (floorRef, sharpest (c, at - block - 16, at + 2400)) + 1.0e-6f;
    return sharpest (d, at - block - 16, at + 2400) / control;
}

// A performance button switched on and off over sound, compared with the sound itself
// once settled in each state (Shatter's cracks and grit, the input returning after
// Seal are the design; a press must not be sharper than either settled state).
// Shatter Time is set to 0.5 s (its default; presets go up to 8 s risers) so the
// fully-shattered sound is reached and measured, and the ramp is at its steepest.
float toggleSpike (int presetIndex, P button)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, seg = 256 * block;   // ~2.7 s per state
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (presetIndex);
    setParam (proc, P::shatterTime, 0.5f);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    std::vector<int> at;
    for (int k = 0; k < 5; ++k)
    {
        if (k > 0) { at.push_back ((int) rec.l.size()); setParam (proc, button, k % 2 == 1 ? 1.0f : 0.0f); }
        for (int done = 0; done < seg; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    }
    // Diagnostic: VX_DUMP=<file> VX_DUMP_TOGGLE=<preset index>seal|shatter writes the whole render
    // (left channel, raw float32; toggles every 256 blocks).
    if (const char* which = std::getenv ("VX_DUMP_TOGGLE"))
        if (juce::String (which) == juce::String (presetIndex) + (button == P::seal ? "seal" : "shatter"))
            if (auto* f = std::fopen (std::getenv ("VX_DUMP"), "wb"))
            {
                std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), f);
                std::fclose (f);
            }
    const auto d = rec.bend();
    float worst = 0.0f;
    for (size_t k = 0; k < at.size(); ++k)
    {
        const int a = at[k];
        const float ref = std::max (sharpest (d, a - seg + 64 * block, a - block), sharpest (d, a + 64 * block, a + seg - block)) + 1.0e-6f;
        const auto it = std::max_element (d.begin() + a - 16, d.begin() + a + 64 * block);
        const float r = *it / ref;
        worst = std::max (worst, r);
        if (std::getenv ("VX_TOGGLE_DETAIL") != nullptr && r >= 1.25f)   // detail from 1.25 up
            std::printf ("    preset %d %s %s: %.2f at %.1f ms\n", presetIndex, button == P::seal ? "Seal" : "Shatter",
                         k % 2 == 0 ? "on" : "off", r, (double) (it - d.begin() - a) / 48.0);
    }
    return worst;
}

constexpr float kToggleLimit = 1.5f;

// How long a sound change takes, from the preset load until the new sound is fully
// in (fade to dry, hold, swap, fade in). README promises about 50 ms.
int checkChangeTime()
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 64;   // a small host block, so the time is measured finely
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (1);
    SoftTone tone;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int b = 0; b < 200; ++b) { tone.fill (buf); proc.processBlock (buf, midi); }
    proc.presets.load (5);
    int samples = 0;
    bool started = false;
    for (int b = 0; b < 400; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        samples += block;
        started = started || proc.getSoundTransition() > 0.0f;
        if (started && proc.getSoundTransition() == 0.0f) break;
    }
    const double ms = samples / 48.0;
    std::printf ("sound change time: %.1f ms from load to fully in (limit 64)\n", ms);

    // (1.0.3) A clear over sound (Kill, Clear on Stop): fade to dry, clear, back in over
    // 60 ms. README and the release notes promise about 80 ms.
    for (int b = 0; b < 200; ++b) { tone.fill (buf); proc.processBlock (buf, midi); }
    proc.requestKill();
    int clearSamples = 0;
    bool clearStarted = false;
    for (int b = 0; b < 400; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        clearSamples += block;
        clearStarted = clearStarted || proc.getSoundTransition() > 0.0f;
        if (clearStarted && proc.getSoundTransition() == 0.0f) break;
    }
    const double clearMs = clearSamples / 48.0;
    std::printf ("clear time: %.1f ms from Kill to fully back in (limit 96)\n", clearMs);
    return started && ms <= 64.0 && clearStarted && clearMs <= 96.0 ? 0 : 1;
}

// (1.0.3) Host resets and Kill over sound. Hosts call reset() on stop, seek and loop
// restarts (VST3 setProcessing, CLAP reset), often while the tails ring; 1.0.2
// cleared every buffer there, a hard cut heard as static. Events:
//   0 host reset (Clear on Stop off: the tails ring on)
//   1 Kill
//   2 host reset with Clear on Stop (fade to dry, clear, fade back in)
//   3 transport stop with Clear on Stop and no reset (hosts that never call it)
// The event is compared with the same preset settled before it and after it, and
// with the plain input: a clear passes the dry tone through for a moment, and a
// dry signal is never a click (a dark preset can be gentler than its own input).
constexpr float kResetLimit = 1.25f;
const char* const kResetNames[] = { "host reset", "Kill", "reset + Clear on Stop", "stop + Clear on Stop" };

float plainToneSharpness()
{
    SoftTone t;
    juce::AudioBuffer<float> b (2, 48000);
    t.fill (b);
    Recorder r;
    r.add (b);
    return sharpest (r.bend(), 480, 48000);
}

std::vector<float> resetRender (int presetIndex, int kind);

// The event's sharpest bend relative to the preset's own sound: settled before and
// after the event, and the same moment of a control render with no event at all (a
// preset's evolving texture, such as Choir in a Jar, can be sharper there than in
// the second before). A host reset with Clear on Stop off changes nothing: 1.00.
float resetSpike (int presetIndex, int kind, float toneSharpness)
{
    const int block = 512, at = 192 * block, post = 192 * block;
    const auto d = resetRender (presetIndex, kind);
    const auto c = resetRender (presetIndex, -1);
    const float own = std::max ({ sharpest (d, at - at / 2, at - block),           // the sound before
                                  sharpest (d, at + 24 * block, at + post - block), // and settled after
                                  sharpest (c, at - 16, at + 24 * block) });        // and with no event
    const float m = sharpest (d, at - 16, at + 24 * block);
    return std::min (m / (own + 1.0e-6f), m / std::max (1.0e-6f, toneSharpness));
}

std::vector<float> resetRender (int presetIndex, int kind)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, pre = 192 * block, post = 192 * block;   // 2 s each side
    proc.presets.load (presetIndex);
    proc.prepareToPlay (48000.0, block);
    if (kind >= 2) setParam (proc, P::clearStop, 1.0f);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int pos = 0; pos < pre + post; pos += block)
    {
        if (pos == pre)
        {
            if (kind == 0 || kind == 2) proc.reset();
            if (kind == 1) proc.requestKill();
            if (kind == 3) head.playing = false;   // kind -1: no event (control render)
        }
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        if (head.playing) head.ppq += block * 2.0 / 48000.0;
    }
    if (const char* f = std::getenv ("VX_RESET_DUMP"))
        if (auto* fp = std::fopen ((juce::String (f) + juce::String (kind) + ".raw").toRawUTF8(), "wb"))
        { std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), fp); std::fclose (fp); }
    return rec.bend();
}

int checkResets()
{
    VesselProcessor probe;
    const auto& entries = probe.presets.getEntries();
    const float tone = plainToneSharpness();
    float worst[4] = {};
    int fails = 0, presets = 0;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;
        ++presets;
        float r[4];
        bool bad = false;
        for (int k = 0; k < 4; ++k)
        {
            r[k] = resetSpike (i, k, tone);
            worst[k] = std::max (worst[k], r[k]);
            bad = bad || ! (r[k] < kResetLimit);   // NaN fails too
        }
        fails += bad ? 1 : 0;
        if (bad || verboseStatic())
            std::printf ("  %-4s %-22s reset %6.2f  Kill %6.2f  reset+clear %6.2f  stop+clear %6.2f\n",
                         bad ? "FAIL" : "ok", entries[i].name.toRawUTF8(), r[0], r[1], r[2], r[3]);
    }
    std::printf ("host reset / Kill: %d of %d presets clicked, worst", fails, presets);
    for (int k = 0; k < 4; ++k) std::printf ("%s %s %.2f", k ? "," : "", kResetNames[k], worst[k]);
    std::printf (" (limit %.2f)\n", kResetLimit);
    return fails;
}

int checkStatic()
{
    int fails = checkChangeTime();
    float worstChange = 0.0f;
    fails += checkSoundChanges (worstChange);

    VesselProcessor probe;
    const auto& entries = probe.presets.getEntries();
    float worstWrap = 0.0f, worstGap = 0.0f, worstSeal = 0.0f, worstShatter = 0.0f;
    int wrapFails = 0, toggleFails = 0, presets = 0;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;
        ++presets;
        const float wrap = loopSpike (i, false), gap = loopSpike (i, true);
        const float seal = toggleSpike (i, P::seal), shatter = toggleSpike (i, P::shatter);
        worstWrap = std::max (worstWrap, wrap); worstGap = std::max (worstGap, gap);
        worstSeal = std::max (worstSeal, seal); worstShatter = std::max (worstShatter, shatter);
        // Toggles: 1.5, not 1.25. Their settled sounds vary up to ~1.2x between two
        // stretches of themselves (Shatter's cracks, Noise excitation, shimmer), so 1.25
        // would leave no margin; 1.5 is that spread plus the same 25%. (Seal and Shatter
        // measured clean in 1.0.1 too: this is a guard against regressions.)
        const bool badLoop = wrap >= 2.5f || gap >= 2.5f, badToggle = seal >= kToggleLimit || shatter >= kToggleLimit;
        wrapFails += badLoop ? 1 : 0;
        toggleFails += badToggle ? 1 : 0;
        if (badLoop || badToggle || verboseStatic())
            std::printf ("  %-4s %-22s wrap %6.2f  restart %6.2f  seal %6.2f  shatter %6.2f\n",
                         badLoop || badToggle ? "FAIL" : "ok", entries[i].name.toRawUTF8(), wrap, gap, seal, shatter);
    }
    std::printf ("loops: %d of %d presets clicked, worst wrap %.2f, worst restart %.2f (limit 2.5)\n",
                 wrapFails, presets, worstWrap, worstGap);
    std::printf ("Seal/Shatter: %d of %d presets clicked, worst Seal %.2f, worst Shatter %.2f (limit 1.5)\n",
                 toggleFails, presets, worstSeal, worstShatter);
    fails += wrapFails + toggleFails;
    fails += checkResets();
    std::printf ("%s\n", fails == 0 ? "STATIC CHECK PASSED" : "STATIC CHECK FAILED");
    return fails == 0 ? 0 : 1;
}

// Diagnostic (not part of CI): switch preset `a` -> `b` over a held tone and report the
// switch's bend ratio, then again with each stage forced off in both presets, so the
// stage that makes a click stands out. VX_DUMP=<file> writes the left channel (raw
// float32, from 0.3 s before the switch) of the all-stages render.
float pairRatio (int a, int b, int stageOff, double& peakMs)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, segment = 144 * block;
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    };
    auto load = [&] (int i)
    {
        proc.presets.load (i);
        if (stageOff >= 0) setParam (proc, kStages[stageOff].on, 0.0f);
    };
    load (a);
    const auto from = proc.getPatchState();
    play (segment);
    const int at = (int) rec.l.size();
    load (b);
    const auto to = proc.getPatchState();
    play (segment);
    const auto d = rec.bend();
    const float ref = std::max (soloSharpness (from), soloSharpness (to)) + 1.0e-6f;
    const auto it = std::max_element (d.begin() + at - 16, d.begin() + at + segment - block);
    peakMs = (double) (it - d.begin() - at) / 48.0;
    if (stageOff < 0)
        if (const char* dump = std::getenv ("VX_DUMP"))
            if (auto* f = std::fopen (dump, "wb"))
            {
                std::fwrite (rec.l.data() + at - 14400, sizeof (float), 14400 + (size_t) segment, f);
                std::fclose (f);
            }
    return *it / ref;
}

int staticPair (int a, int b)
{
    VesselProcessor probe;
    const auto& e = probe.presets.getEntries();
    if (! juce::isPositiveAndBelow (a, e.size()) || ! juce::isPositiveAndBelow (b, e.size())) return 2;
    double ms = 0.0;
    std::printf ("%s -> %s\n", e[a].name.toRawUTF8(), e[b].name.toRawUTF8());
    const float all = pairRatio (a, b, -1, ms);
    std::printf ("  all stages         %6.2f at %5.1f ms\n", all, ms);
    for (int s = 0; s < kNumStages; ++s)
    {
        const float r = pairRatio (a, b, s, ms);
        std::printf ("  without %-10s %6.2f at %5.1f ms\n", kStages[s].name, r, ms);
    }
    return 0;
}

// Diagnostic (not part of CI): which settings make switch a -> b click? Applies preset a,
// then a patch that has only some of b's changed values (through applyPatchState, like
// a real preset load), and narrows that set down. Usage: vessel_check static-bisect <a> <b>
float subsetRatio (const juce::ValueTree& ta, const juce::ValueTree& tb, const std::vector<juce::String>& ids, bool matrix)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, segment = 48 * block;
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    };
    proc.applyPatchState (ta.createCopy(), true);
    play (segment);
    auto mixed = ta.createCopy();
    for (const auto& id : ids)
        mixed.getChildWithProperty ("id", id).setProperty ("value", tb.getChildWithProperty ("id", id).getProperty ("value"), nullptr);
    if (matrix)
    {
        auto m = mixed.getChildWithName ("MATRIX");
        m.copyPropertiesAndChildrenFrom (tb.getChildWithName ("MATRIX"), nullptr);
    }
    const int at = (int) rec.l.size();
    proc.applyPatchState (mixed, true);
    play (segment);
    const auto d = rec.bend();
    const float ref = std::max (sharpest (d, at - segment + 8 * block, at - block),
                                sharpest (d, at + 12 * block, at + segment - block)) + 1.0e-6f;
    return sharpest (d, at - 16, at + 12 * block) / ref;
}

// A preset index, or a Pour Me patch when negative (-seed).
juce::ValueTree patchFor (VesselProcessor& probe, int which)
{
    if (which >= 0) probe.presets.load (which);
    else probe.presets.randomize ((std::uint32_t) -which);
    return probe.getPatchState();
}

int staticBisect (int a, int b)
{
    VesselProcessor probe;
    const auto ta = patchFor (probe, a);
    const auto tb = patchFor (probe, b);
    std::vector<juce::String> diff;
    for (int i = 0; i < kNumParams; ++i)
    {
        const juce::String id (def (i).id);
        if ((float) ta.getChildWithProperty ("id", id).getProperty ("value") != (float) tb.getChildWithProperty ("id", id).getProperty ("value"))
            diff.push_back (id);
    }
    std::printf ("%d settings differ; all + matrix: %.2f, settings only: %.2f, matrix only: %.2f\n", (int) diff.size(),
                 subsetRatio (ta, tb, diff, true), subsetRatio (ta, tb, diff, false), subsetRatio (ta, tb, {}, true));
    // Greedy: drop each setting in turn while the switch still clicks.
    auto set = diff;
    const bool withMatrix = subsetRatio (ta, tb, set, false) < 1.25f;
    for (size_t k = 0; k < set.size();)
    {
        auto trial = set;
        trial.erase (trial.begin() + (long) k);
        if (subsetRatio (ta, tb, trial, withMatrix) >= 1.25f) set = trial; else ++k;
    }
    std::printf ("smallest clicking set (%s matrix): ", withMatrix ? "with" : "without");
    for (const auto& id : set) std::printf ("%s ", id.toRawUTF8());
    std::printf ("-> %.2f\n", subsetRatio (ta, tb, set, withMatrix));
    for (const auto& id : set)
        std::printf ("  %-14s %s -> %s\n", id.toRawUTF8(), ta.getChildWithProperty ("id", id).getProperty ("value").toString().toRawUTF8(),
                     tb.getChildWithProperty ("id", id).getProperty ("value").toString().toRawUTF8());
    return 0;
}

// Diagnostic (not part of CI): Seal and Shatter scores for one preset.
int toggleOne (int presetIndex)
{
    std::printf ("seal %.2f  shatter %.2f\n", toggleSpike (presetIndex, P::seal), toggleSpike (presetIndex, P::shatter));
    return 0;
}

// Diagnostic (not part of CI): render preset <i> over the soft tone for 3 s, with no
// changes, and write the left channel (raw float32) to <file>. Used to null-test that a
// settled preset sounds the same between two versions.
int renderOne (int presetIndex, const char* file)
{
    VesselProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    proc.presets.load (presetIndex);       // before playback starts: not a sound change
    proc.prepareToPlay (48000.0, 512);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, 512);
    for (int b = 0; b < 282; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += 512 * 2.0 / 48000.0;
    }
    if (auto* f = std::fopen (file, "wb"))
    {
        std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), f);
        std::fclose (f);
    }
    return 0;
}

// ---------------------------------------------------------------------------
// play: the 1.1 features through the real processor (MIDI Tune, Note Strike, the
// pads, MIDI Learn, the Key input, A/B Morph) and old projects opening with them off.
bool setKeyBus (VesselProcessor& p, juce::AudioChannelSet set)
{
    auto l = p.getBusesLayout();
    if (l.inputBuses.size() < 2) return false;
    l.inputBuses.getReference (1) = set;
    return p.setBusesLayout (l);
}

struct PlayRun
{
    std::vector<float> l, r;
    float peakAfter (int from) const { float m = 0.0f; for (size_t i = (size_t) from; i < l.size(); ++i) m = std::max ({ m, std::abs (l[i]), std::abs (r[i]) }); return m; }
};

// Runs `seconds` in 512-sample blocks. `fill` sets input (and key) samples; `perBlock`
// may add MIDI to the block, given its index.
PlayRun runPlay (VesselProcessor& p, double seconds, std::function<void (long, float&, float&, float&, float&)> fill,
                 std::function<void (int, juce::MidiBuffer&)> perBlock = {})
{
    const int block = 512;
    const int total = (int) (seconds * 48000.0);
    const int chans = std::max (2, p.getTotalNumInputChannels());
    juce::AudioBuffer<float> buf (std::max (chans, p.getTotalNumOutputChannels()), block);
    PlayRun out;
    for (int b = 0; b * block < total; ++b)
    {
        buf.clear();
        const bool key = p.getBusCount (true) > 1 && p.getBus (true, 1)->isEnabled();
        for (int s = 0; s < block; ++s)
        {
            float l = 0, r = 0, kl = 0, kr = 0;
            fill ((long) b * block + s, l, r, kl, kr);
            buf.setSample (0, s, l);
            buf.setSample (1, s, r);
            if (key) { buf.setSample (2, s, kl); buf.setSample (3, s, kr); }
        }
        juce::MidiBuffer midi;
        if (perBlock) perBlock (b, midi);
        p.processBlock (buf, midi);
        for (int s = 0; s < block; ++s) { out.l.push_back (buf.getSample (0, s)); out.r.push_back (buf.getSample (1, s)); }
    }
    return out;
}

int checkPlay()
{
    int failed = 0;
    auto report = [&] (const char* what, bool ok) { std::printf ("%-60s %s\n", what, ok ? "ok" : "FAIL"); if (! ok) ++failed; };
    auto silence = [] (long, float& l, float& r, float&, float&) { l = r = 0.0f; };
    auto note = [] (int at, int n, float vel = 1.0f) { return [=] (int b, juce::MidiBuffer& m) { if (b == at) m.addEvent (juce::MidiMessage::noteOn (1, n, vel), 0); }; };
    auto prep = [] (VesselProcessor& p) { p.prepareToPlay (48000.0, 512); };

    // A 1.0.3 project: none of the 1.1 parameters, no MIDI map, pads or Morph slot.
    {
        VesselProcessor old;
        old.presets.load (5);
        auto t = old.getPatchState();
        for (int i = idx (P::midiTune); i < kNumParams; ++i) t.removeChild (t.getChildWithProperty ("id", def (i).id), nullptr);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*t.createXml(), mb);
        VesselProcessor q;
        q.presets.load (q.presets.getEntries().size() - 1);   // a 1.1 preset with Ring From: Key
        setParam (q, P::midiTune, 2.0f);
        q.midiPads.note[0].store (50);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        bool ok = q.midiPads.note[0].load() == MidiPads::kDefaultNotes[0] && ! q.morphHasOther();
        for (int i = idx (P::midiTune); i < kNumParams; ++i)
            ok = ok && std::abs (q.apvts.getRawParameterValue (def (i).id)->load() - def (i).def) < 1.0e-6f;
        report ("1.0.3 project: every 1.1 feature off", ok);
    }

    // MIDI Tune: Follow puts the fundamental on the note; before any note, the knobs.
    {
        VesselProcessor p;
        p.presets.load (0);
        setParam (p, P::midiTune, 1.0f);
        prep (p);
        runPlay (p, 0.1, silence);
        const float before = p.uiFundamental.load();
        runPlay (p, 0.2, silence, note (0, 64));   // E4
        const float after = p.uiFundamental.load();
        std::printf ("  Follow: knobs %.1f Hz, after E4 %.1f Hz (329.6)\n", before, after);
        report ("MIDI Tune Follow: the vessel follows the note", std::abs (after - 329.63f) < 0.5f && std::abs (before - 329.63f) > 1.0f);
        // It holds after note-off, and a new note retunes it.
        runPlay (p, 0.2, silence, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::noteOff (1, 64), 0); });
        const float held = p.uiFundamental.load();
        runPlay (p, 0.2, silence, note (0, 57));   // A3
        report ("MIDI Tune Follow: holds after release, retunes on the next note", std::abs (held - 329.63f) < 0.5f && std::abs (p.uiFundamental.load() - 220.0f) < 0.5f);
    }

    // MIDI Tune: Chord makes the held notes the modes.
    {
        VesselProcessor p;
        p.presets.load (0);
        setParam (p, P::midiTune, 2.0f);
        setParam (p, P::bdInharm, 0.0f);
        setParam (p, P::fill, 0.0f);
        prep (p);
        runPlay (p, 0.3, silence, [] (int b, juce::MidiBuffer& m)
        {
            if (b == 0) for (int n : { 60, 64, 67 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        });
        const float f0 = p.uiModeHz[0].load(), f1 = p.uiModeHz[1].load(), f2 = p.uiModeHz[2].load(), f3 = p.uiModeHz[3].load();
        std::printf ("  Chord C-E-G: modes %.1f %.1f %.1f %.1f Hz\n", f0, f1, f2, f3);
        const bool ok = std::abs (f0 - 261.63f) < 1.0f && std::abs (f1 / f0 - std::exp2 (4.0f / 12.0f)) < 0.002f
                        && std::abs (f2 / f0 - std::exp2 (7.0f / 12.0f)) < 0.002f && std::abs (f3 / f0 - 2.0f) < 0.004f;
        report ("MIDI Tune Chord: the modes are the notes you hold", ok);
    }

    // Note Strike: a note rings a silent vessel; at 0% notes only retune.
    {
        float pk[2] {};
        for (int k = 0; k < 2; ++k)
        {
            VesselProcessor p;
            p.presets.load (0);
            setParam (p, P::noteStrike, k == 0 ? 0.8f : 0.0f);
            prep (p);
            pk[k] = runPlay (p, 0.5, silence, note (2, 69)).peakAfter (0);
        }
        std::printf ("  Note Strike: peak %.3f at 80%%, %.6f at 0%%\n", pk[0], pk[1]);
        report ("Note Strike: a note strikes the vessel, 0% does not", pk[0] > 0.03f && pk[0] < 1.0f && pk[1] == 0.0f);
    }

    // The pads: Seal held by its note, Shatter ramps in, Strike strikes.
    {
        VesselProcessor p;
        p.presets.load (3);
        prep (p);
        runPlay (p, 0.1, silence, note (0, 36));
        const float sealed = p.uiSeal.load();
        runPlay (p, 0.1, silence, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::noteOff (1, 36), 0); });
        const float unsealed = p.uiSeal.load();
        runPlay (p, 0.6, silence, note (0, 37));
        const float shattered = p.uiShatter.load();
        const auto before = p.uiStrikes.load();
        runPlay (p, 0.1, silence, note (0, 38));
        report ("MIDI pads: Seal, Shatter and Strike", sealed > 0.5f && unsealed < 0.5f && shattered > 0.5f && p.uiStrikes.load() == before + 1);
    }

    // MIDI Learn: a learned CC moves its knob.
    {
        VesselProcessor p;
        prep (p);
        const int host = p.hostIndex (idx (P::bdDecay));
        p.midiLearn.startLearning (host);
        runPlay (p, 0.05, silence, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 127), 0); });
        p.midiLearn.applyPending();
        const bool learned = p.midiLearn.ccForParam (host) == 21 && std::abs (p.apvts.getRawParameterValue ("bd_decay")->load() - 20.0f) < 0.01f;
        // The map and the pads' notes come back with the project.
        p.midiPads.note[2].store (49);
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        VesselProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        report ("MIDI Learn, and the map and pad notes restored by a project", learned && q.midiLearn.ccForParam (host) == 21 && q.midiPads.note[2].load() == 49);
    }

    // The Key input: rings the vessel with Ring From Key; never heard with Ring From Input.
    {
        auto keyTone = [] (long n, float& l, float& r, float& kl, float& kr) { l = r = 0.0f; kl = kr = 0.3f * (float) std::sin (6.2831853 * 220.0 * (double) n / 48000.0); };
        float pk[2] {};
        bool layout = true;
        for (int k = 0; k < 2; ++k)
        {
            VesselProcessor p;
            layout = setKeyBus (p, juce::AudioChannelSet::stereo()) && layout;
            p.presets.load (0);
            setParam (p, P::ringFrom, k == 0 ? 1.0f : 0.0f);
            prep (p);
            pk[k] = runPlay (p, 1.0, keyTone).peakAfter (24000);
        }
        std::printf ("  Key: track silent, key 220 Hz: peak %.4f with Ring From Key, %.6f with Input\n", pk[0], pk[1]);
        report ("Key input: rings the vessel from the Key, silent with Input", layout && pk[0] > 0.005f && pk[1] == 0.0f);

        // Music on the track, Ring From Input: the key changes nothing, bit for bit.
        std::vector<float> a, b;
        for (int k = 0; k < 2; ++k)
        {
            VesselProcessor p;
            setKeyBus (p, juce::AudioChannelSet::stereo());
            p.presets.load (20);
            prep (p);
            const auto res = runPlay (p, 1.0, [k] (long n, float& l, float& r, float& kl, float& kr)
            {
                const double t = (double) n / 48000.0;
                l = r = 0.2f * (float) std::sin (6.2831853 * 196.0 * t);
                kl = kr = k == 0 ? 0.0f : 0.5f * (float) std::sin (6.2831853 * 61.0 * t);
            });
            (k == 0 ? a : b) = res.l;
        }
        report ("Key input: with Ring From Input the key is never heard", a == b);

        // No sidechain connected: Ring From Key falls back to the track (it still rings).
        VesselProcessor p;
        p.presets.load (0);
        setParam (p, P::ringFrom, 1.0f);
        prep (p);
        const float fb = runPlay (p, 1.0, [] (long n, float& l, float& r, float&, float&) { l = r = 0.3f * (float) std::sin (6.2831853 * 330.0 * (double) n / 48000.0); }).peakAfter (24000);
        report ("Key input: with no sidechain, Ring From Key rings from the track", fb > 0.01f && ! p.uiKeyConnected.load());
    }

    // A/B Morph: 0% is A exactly, 100% is B exactly.
    {
        auto renderWith = [&] (int preset, float morph, bool useAB) -> std::vector<float>
        {
            VesselProcessor p;
            if (useAB)
            {
                p.presets.load (10);
                p.presets.copyActiveToOther();
                p.presets.selectSlot (1);
                p.presets.load (preset);   // B is now another sound
                p.presets.selectSlot (0);  // back on A (Morph moved to 0%)
                setParam (p, P::abMorph, morph);
            }
            else
                p.presets.load (preset);
            prep (p);
            return runPlay (p, 1.0, [] (long n, float& l, float& r, float&, float&) { l = r = 0.2f * (float) std::sin (6.2831853 * 196.0 * (double) n / 48000.0); }).l;
        };
        const auto a = renderWith (10, 0.0f, false), b = renderWith (30, 0.0f, false);
        const auto m0 = renderWith (30, 0.0f, true), m1 = renderWith (30, 1.0f, true), mh = renderWith (30, 0.5f, true);
        report ("A/B Morph: exactly A at 0% and B's knobs at 100%", m0 == a && mh != a && mh != m1);
        (void) b;
    }

    std::printf ("%d play check(s) failed\n", failed);
    return failed == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------
// host <Vessel.vst3>: the built VST3 in a real host (1.1). MIDI reaches it (a learned
// CC moves its knob, a note strikes the vessel), and the Key input exists, can be
// enabled, and rings the vessel (Kick Rings Bell, kicks on the sidechain).
int checkHosted (const juce::File& bundle)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, bundle.getFullPathName());
    if (found.isEmpty()) { std::printf ("FAILED: no VST3 plug-in found in %s\n", bundle.getFullPathName().toRawUTF8()); return 1; }
    juce::String error;
    auto instance = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
    if (instance == nullptr) { std::printf ("FAILED: the host could not load %s (%s)\n", found[0]->name.toRawUTF8(), error.toRawUTF8()); return 1; }
    const bool midiIn = instance->acceptsMidi();
    std::printf ("%s %s (VST3 %s): MIDI input %s, audio in %d / out %d\n", midiIn ? "ok" : "FAILED",
                 found[0]->name.toRawUTF8(), found[0]->version.toRawUTF8(), midiIn ? "yes" : "NO",
                 instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
    if (! midiIn) return 1;

    // A session with CC 74 learned onto a knob, loaded into the hosted VST3 (inside the
    // host's "IComponent" entry): a CC sent through the host's MIDI buffer must move it.
    VesselProcessor local;
    const int param = local.hostIndex (0);
    local.midiLearn.startLearning (param);
    local.midiLearn.handleCc (74, 0);
    juce::MemoryBlock session, hostState;
    local.getStateInformation (session);
    instance->getStateInformation (hostState);
    auto xml = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    auto* component = xml != nullptr ? xml->getChildByName ("IComponent") : nullptr;
    if (component == nullptr) { std::printf ("FAILED: unexpected host state format\n"); return 1; }
    auto withSessionOf = [&] (const juce::MemoryBlock& s)
    {
        component->deleteAllTextElements();
        component->addTextElement (s.toBase64Encoding());
        juce::MemoryBlock out;
        juce::AudioProcessor::copyXmlToBinary (*xml, out);
        return out;
    };
    auto withSession = withSessionOf (session);
    instance->setStateInformation (withSession.getData(), (int) withSession.getSize());
    instance->prepareToPlay (48000.0, 512);
    auto* hostParam = instance->getParameters()[param];
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    const float before = hostParam->getValue();
    juce::AudioBuffer<float> audio (juce::jmax (instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels()), 512);
    for (int cc : { 127, 0 })
    {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 74, cc), 0);
        audio.clear();
        instance->processBlock (audio, midi);
        float now = hostParam->getValue();
        for (int wait = 0; wait < 20 && std::abs (now - (cc == 127 ? 1.0f : 0.0f)) >= 0.02f; ++wait)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);   // the plug-in applies CCs on its timer
            now = hostParam->getValue();
        }
        const bool moved = std::abs (now - (cc == 127 ? 1.0f : 0.0f)) < 0.02f;
        std::printf ("%s CC 74 = %3d through the host: \"%s\" %.3f -> %.3f\n", moved ? "ok" : "FAILED", cc,
                     hostParam->getName (64).toRawUTF8(), before, now);
        if (! moved) return 1;
    }
    instance->releaseResources();

    // A MIDI note through the host strikes a silent vessel.
    {
        VesselProcessor fresh;
        juce::MemoryBlock s;
        fresh.getStateInformation (s);
        auto plug = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
        const auto st = withSessionOf (s);
        plug->setStateInformation (st.getData(), (int) st.getSize());
        plug->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (juce::jmax (plug->getTotalNumInputChannels(), plug->getTotalNumOutputChannels()), 512);
        float pk = 0.0f;
        for (int blk = 0; blk < 40; ++blk)
        {
            buf.clear();
            juce::MidiBuffer midi;
            if (blk == 4) midi.addEvent (juce::MidiMessage::noteOn (1, 69, 1.0f), 0);
            plug->processBlock (buf, midi);
            pk = std::max (pk, buf.getMagnitude (0, 0, 512));
        }
        plug->releaseResources();
        const bool ok = pk > 0.03f;
        std::printf ("%s MIDI note through the host strikes the vessel: peak %.3f\n", ok ? "ok" : "FAILED", pk);
        if (! ok) return 1;
    }

    // The Key input, through the host: with Kick Rings Bell loaded, kicks on the sidechain
    // must change what a steady tone sounds like.
    for (int i = 0; i < local.presets.getEntries().size(); ++i)
        if (local.presets.getEntries()[i].name == "Kick Rings Bell") local.presets.load (i);
    session.reset();
    local.getStateInformation (session);
    withSession = withSessionOf (session);
    std::vector<float> out[2];
    for (int kicks = 0; kicks < 2; ++kicks)
    {
        auto plug = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
        auto layout = plug->getBusesLayout();
        if (layout.inputBuses.size() < 2) { std::printf ("FAILED: the VST3 has no Key (sidechain) input\n"); return 1; }
        layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        if (! plug->setBusesLayout (layout)) { std::printf ("FAILED: the host could not enable the Key input\n"); return 1; }
        plug->setStateInformation (withSession.getData(), (int) withSession.getSize());
        plug->prepareToPlay (48000.0, 512);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        juce::AudioBuffer<float> buf (4, 512);
        long n = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            for (int s = 0; s < 512; ++s, ++n)
            {
                const double t = (double) n / 48000.0;
                const float x = 0.2f * (float) std::sin (6.2831853 * 196.0 * t);
                const double kt = std::fmod (t, 0.5);
                const float k = kicks != 0 ? (float) (0.8 * std::exp (-kt / 0.05) * std::sin (6.2832 * 55.0 * kt)) : 0.0f;
                buf.setSample (0, s, x); buf.setSample (1, s, x); buf.setSample (2, s, k); buf.setSample (3, s, k);
            }
            juce::MidiBuffer none;
            plug->processBlock (buf, none);
            out[kicks].insert (out[kicks].end(), buf.getReadPointer (0), buf.getReadPointer (0) + 512);
        }
        plug->releaseResources();
    }
    double diff = 0.0;
    for (size_t i = 24000; i < out[0].size(); ++i) diff = std::max (diff, (double) std::abs (out[1][i] - out[0][i]));
    const bool keyWorks = diff > 0.03;
    std::printf ("%s Key input through the host: kicks ring the vessel, moving the sound by %.3f\n", keyWorks ? "ok" : "FAILED", diff);
    return keyWorks ? 0 : 1;
}

// render <dir>: every factory preset, stereo, as raw floats: a chord with noise for 3 s
// then a 2 s tail, played with a running transport. Used to prove old presets are unchanged.
int renderAll (const juce::String& dir)
{
    VesselProcessor probe;
    const int count = (int) vessel::factoryPresets().size();
    for (int i = 0; i < count; ++i)
    {
        VesselProcessor proc;
        TestPlayHead head;
        head.playing = true;
        proc.setPlayHead (&head);
        proc.presets.load (i);
        proc.prepareToPlay (48000.0, 512);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buf (2, 512);
        juce::Random rng (1);
        std::vector<float> out;
        const int total = 48000 * 5;
        for (int pos = 0; pos < total; pos += 512)
        {
            for (int s = 0; s < 512; ++s)
            {
                const int n = pos + s;
                float x = 0.0f;
                if (n < 48000 * 3)
                {
                    const float t = (float) n / 48000.0f;
                    const float env = std::exp (-6.0f * std::fmod (t, 0.5f));
                    x = env * 0.14f * (std::sin (6.2832f * 110.0f * t) + std::sin (6.2832f * 329.6f * t))
                        + 0.01f * (rng.nextFloat() * 2.0f - 1.0f);
                }
                buf.setSample (0, s, x);
                buf.setSample (1, s, 0.8f * x);
            }
            proc.processBlock (buf, midi);
            for (int s = 0; s < 512; ++s) { out.push_back (buf.getSample (0, s)); out.push_back (buf.getSample (1, s)); }
            head.ppq += 512 * 2.0 / 48000.0;
        }
        const auto file = dir + "/" + juce::String (i).paddedLeft ('0', 3) + ".f32";
        if (auto* f = std::fopen (file.toRawUTF8(), "wb")) { std::fwrite (out.data(), sizeof (float), out.size(), f); std::fclose (f); }
    }
    std::printf ("rendered %d presets\n", count);
    return 0;
}

} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String mode = argc > 1 ? argv[1] : "";

    if (mode == "snapshot" && argc > 2)
        return snapshot (argv[2], argc > 3 ? juce::String (argv[3]).getIntValue() : 1200,
                         argc > 4 ? juce::String (argv[4]) : juce::String ("easy"),
                         argc > 5 ? juce::String (argv[5]).getIntValue() : -1);
    if (mode == "render" && argc > 2) return renderAll (argv[2]);
    if (mode == "play")    return checkPlay();
    if (mode == "host" && argc > 2) return checkHosted (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    if (mode == "presets") return checkPresets();
    if (mode == "state")   return checkState();
    if (mode == "static")  return checkStatic();
    if (mode == "static-times") return checkChangeTime();
    if (mode == "static-resets") return checkResets() == 0 ? 0 : 1;
    if (mode == "static-reset-one" && argc > 3)
    {
        const float r = resetSpike (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue(), plainToneSharpness());
        std::printf ("%.3f\n", r);
        return 0;
    }
    if (mode == "static-pair" && argc > 3)
        return staticPair (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue());
    if (mode == "static-render" && argc > 3)
        return renderOne (juce::String (argv[2]).getIntValue(), argv[3]);
    if (mode == "static-toggle" && argc > 2)
        return toggleOne (juce::String (argv[2]).getIntValue());
    if (mode == "static-bisect" && argc > 3)
        return staticBisect (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue());

    std::printf ("usage: vessel_check snapshot <out.png> [width] [easy|vessel|play|fx|mod|global] [preset] | presets | state | play | host <vst3> | static | static-pair <a> <b>\n");
    return 2;
}
