#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace vessel
{
using namespace juce;

namespace
{
const Identifier kSlotType ("SLOT");
const Identifier kSrcProp ("src"), kDstProp ("dst"), kAmtProp ("amt");

// What Shatter does, in normalised units at full depth. Fracture (and Echo,
// if it is off) are brought in by Shatter itself, from a mix of zero.
struct ShatterMove { P p; float amount; };
constexpr ShatterMove kShatter[] = {
    { P::frCrack, 0.75f }, { P::frGrit, 0.45f }, { P::frFold, 0.4f }, { P::frShard, 0.3f },
    { P::bdInharm, 0.35f }, { P::fill, 0.3f }, { P::bdSpread, 0.4f },
    { P::ecMix, 0.3f }, { P::ecFeedback, 0.2f }, { P::ecReturn, 0.35f }, { P::spMix, 0.15f },
};
} // namespace

// ---------------------------------------------------------------------------
VesselProcessor::VesselProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          // 1.1: optional and off by default, so hosts and projects that
                          // never use a sidechain see the same layout as 1.0.
                          .withInput  ("Key",    AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "VESSEL", createParameterLayout())
{
    for (int i = 0; i < kNumParams; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (def (i).id);
        jassert (raw[(size_t) i] != nullptr);
        ranges[(size_t) i] = apvts.getParameterRange (def (i).id);
    }
    lfos[0].setIndex (0);
    lfos[1].setIndex (1);

    ensureStateStructure();
    apvts.state.addListener (this);
    refreshFromState();

    // A loaded state: audio-side data at once from the incoming tree, then the live
    // tree's structure once stateGuard has put it in place on the message thread.
    stateGuard.onDeferredLoad = [this] (const ValueTree& t) { refreshFrom (t); };
    stateGuard.onApplied = [this] { ensureStateStructure(); refreshFromState(); };

    presets.load (0);            // start on the Init preset
    undo.clearUndoHistory();     // loading Init is not an undoable edit
    startTimerHz (30);           // MIDI Learn
}

VesselProcessor::~VesselProcessor()
{
    stopTimer();
    apvts.state.removeListener (this);
}

bool VesselProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto key = layouts.getChannelSet (true, 1);
        if (! key.isDisabled() && key != AudioChannelSet::mono() && key != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VesselProcessor::publishCompare (const ValueTree& other, bool bActive)
{
    // Every continuous knob of the other slot, normalised (missing values: the default).
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto child = other.isValid() ? other.getChildWithProperty ("id", def (i).id) : ValueTree();
        const float real = child.isValid() ? (float) child.getProperty ("value") : def (i).def;
        otherNorm[(size_t) i].store (ranges[(size_t) i].convertTo0to1 (jlimit (def (i).min, def (i).max, real)), std::memory_order_relaxed);
    }
    activeIsB.store (bActive);
    hasOther.store (other.isValid());
}

void VesselProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    takeSound();
    seenSoundChange = soundGate.current();   // a change made while stopped is simply current now
    holdingSound = false;
    transition = transitionTarget = 0.0f;
    transitionOut = (float) (1.0 / (0.010 * sampleRate));   // fade to dry in 10 ms
    transitionIn  = (float) (1.0 / (0.030 * sampleRate));   // back in over 30 ms
    swapHoldSamples = (int) std::lround (sampleRate * kSwapHoldMs * 0.001);
    swapHold = 0;
    settleSamples = (int) std::lround (sampleRate * 0.150);
    settleLeft = 0;
    chain.prepare (sampleRate, kControlBlock);
    output.prepare (sampleRate);
    inGainS.prepare (sampleRate, 20.0f);
    inGainS.snapTo (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));
    dry.setSize (2, samplesPerBlock);
    for (auto& l : lfos) l.reset();
    env.reset();
    keyEnv.reset();
    drift.reset();
    strikeFlash = 0.0f;
    shatterRamp = 0.0f;
    lastOutPeak = 0.0f;
    hostResetPending = false;
    clearPending = clearFadeIn = wasPlaying = false;

    // Prime every engine with the current settings so nothing glides from zero.
    dsp::Transport t;
    t.sampleRate = sampleRate;
    t.bpm = cur[(size_t) idx (P::tempo)];
    runControl (kControlBlock, 0.0f, 0.0f, t);
}

void VesselProcessor::reset()
{
    // Hosts call this on stop, seek and loop restarts (VST3 setProcessing, CLAP
    // reset), often while the tails are still sounding and from any thread.
    // 1.0.2 cleared every buffer here: a hard cut, heard as static. Now the audio
    // thread decides at its next block (see processBlock): a clean reset from
    // silence; under sound the tails ring on, or fade out with Clear on Stop.
    hostResetPending.store (true, std::memory_order_release);
}

// ---------------------------------------------------------------------------
// Patch data
void VesselProcessor::ensureStateStructure()
{
    auto m = apvts.state.getChildWithName (kMatrixType);
    if (! m.isValid()) { m = ValueTree (kMatrixType); apvts.state.appendChild (m, nullptr); }
    while (m.getNumChildren() < kMatrixSlots)
    {
        ValueTree s (kSlotType);
        s.setProperty (kSrcProp, 0, nullptr);
        s.setProperty (kDstProp, "", nullptr);
        s.setProperty (kAmtProp, 0.0f, nullptr);
        m.appendChild (s, nullptr);
    }
}

ValueTree VesselProcessor::matrixTree() const { return apvts.state.getChildWithName (kMatrixType); }

void VesselProcessor::refreshFrom (const ValueTree& st)
{
    const auto m = st.getChildWithName (kMatrixType);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto s = m.getChild (i);
        auto& a = slotsA[(size_t) i];
        const int dst = s.isValid() ? findParam (s.getProperty (kDstProp).toString()) : -1;
        a.src.store (s.isValid() ? jlimit (0, kNumSources - 1, (int) s.getProperty (kSrcProp)) : 0);
        a.dst.store (dst >= 0 && def (dst).modulatable ? dst : -1);
        a.amount.store (s.isValid() ? jlimit (-1.0f, 1.0f, (float) s.getProperty (kAmtProp)) : 0.0f);
    }
}

MatrixSlot VesselProcessor::getSlot (int i) const
{
    MatrixSlot s;
    const auto t = matrixTree().getChild (i);
    if (! t.isValid()) return s;
    s.src = (Src) jlimit (0, kNumSources - 1, (int) t.getProperty (kSrcProp));
    s.dst = findParam (t.getProperty (kDstProp).toString());
    s.amount = (float) t.getProperty (kAmtProp);
    return s;
}

void VesselProcessor::setSlot (int i, const MatrixSlot& s)
{
    auto t = matrixTree().getChild (i);
    if (! t.isValid()) return;
    t.setProperty (kSrcProp, (int) s.src, &undo);
    t.setProperty (kDstProp, s.dst >= 0 ? String (def (s.dst).id) : String(), &undo);
    t.setProperty (kAmtProp, jlimit (-1.0f, 1.0f, s.amount), &undo);
}

void VesselProcessor::clearMatrix()
{
    for (int i = 0; i < kMatrixSlots; ++i) setSlot (i, {});
}

int VesselProcessor::addRoute (Src src, int dst, float amount)
{
    if (dst < 0 || ! def (dst).modulatable) return -1;
    for (int i = 0; i < kMatrixSlots; ++i)   // reuse a route with the same source and destination
    {
        const auto s = getSlot (i);
        if (s.src == src && s.dst == dst) { setSlot (i, { src, dst, amount }); return i; }
    }
    for (int i = 0; i < kMatrixSlots; ++i)
        if (! getSlot (i).isActive()) { setSlot (i, { src, dst, amount }); return i; }
    return -1;
}

void VesselProcessor::removeRoutesTo (int dst)
{
    for (int i = 0; i < kMatrixSlots; ++i)
        if (getSlot (i).dst == dst) setSlot (i, {});
}

Array<int> VesselProcessor::routesTo (int dst) const
{
    Array<int> r;
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto& a = slotsA[(size_t) i];
        if (a.dst.load() == dst && a.src.load() != 0 && a.amount.load() != 0.0f) r.add (i);
    }
    return r;
}

void VesselProcessor::setParamReal (int i, float real)
{
    if (auto* p = apvts.getParameter (def (i).id))
    {
        const float n = p->convertTo0to1 (real);
        if (std::abs (p->getValue() - n) < 1.0e-7f) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (n);
        p->endChangeGesture();
    }
}

ValueTree VesselProcessor::getPatchState() const
{
    return stateGuard.getState();   // safe from any thread (a host may save off the message thread)
}

void VesselProcessor::applyPatchState (const ValueTree& src, bool notifyHost)
{
    if (! src.hasType (stateGuard.stateType())) return;
    lowkei::SoundChangeGate::Scope change (soundGate);   // a new sound: fade, swap, fade

    if (! notifyHost)
    {
        // Parameters now; the tree on the message thread (see stateGuard hooks).
        stateGuard.setState (src);
        return;
    }

    // Through the host-notifying path, so automation and undo stay in sync.
    for (int i = 0; i < kNumParams; ++i)
    {
        if (isSetting (i)) continue;   // a setting, not part of a sound: presets, Pour Me and A/B keep it
        const auto child = src.getChildWithProperty ("id", def (i).id);
        setParamReal (i, child.isValid() ? (float) child.getProperty ("value") : def (i).def);
    }
    auto& st = apvts.state;
    if (src.hasProperty (kPresetNameProp)) st.setProperty (kPresetNameProp, src.getProperty (kPresetNameProp), &undo);

    auto from = src.getChildWithName (kMatrixType);
    auto to = st.getChildWithName (kMatrixType);
    if (from.isValid() && to.isValid()) to.copyPropertiesAndChildrenFrom (from, &undo);
    ensureStateStructure();
    refreshFromState();
}

namespace
{
// A saved state must survive save -> load -> save byte for byte (hosts and
// clap-validator compare them). Loading turns each value into the parameter's
// 0..1 position and back, which on skewed ranges can move a value by a few
// millionths, so each value is saved as the point that conversion maps to itself.
void makeParamValuesReloadStable (ValueTree& state, AudioProcessorValueTreeState& apvts)
{
    for (auto child : state)
    {
        if (! child.hasType ("PARAM")) continue;
        auto* p = apvts.getParameter (child.getProperty ("id").toString());
        if (p == nullptr) continue;
        auto v = (float) (double) child.getProperty ("value");
        for (int k = 0; k < 8; ++k)   // converges in one or two steps
        {
            const float next = p->convertFrom0to1 (p->convertTo0to1 (v));
            if (next == v) break;
            v = next;
        }
        child.setProperty ("value", v, nullptr);
    }
}
} // namespace

void VesselProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = getPatchState();
    makeParamValuesReloadStable (state, apvts);
    // 1.1 session state: the MIDI map, the pads' notes and the other A/B slot (for Morph).
    midiLearn.writeState (state);
    midiPads.writeState (state);
    presets.writeCompare (state);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VesselProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (stateGuard.stateType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            // Session state first, then out of the patch: it is not part of the sound.
            midiLearn.readState (tree);
            midiPads.readState (tree);
            const auto compare = tree.getChildWithName ("COMPARE").createCopy();
            for (const auto& tag : { lowkei::MidiLearn::kMidiMap, MidiPads::kNode, Identifier ("COMPARE") })
                tree.removeChild (tree.getChildWithName (tag), nullptr);
            {
                // One sound change: the patch and Morph's other slot swap together.
                lowkei::SoundChangeGate::Scope change (soundGate);
                applyPatchState (tree, false);
                if (MessageManager::getInstanceWithoutCreating() == nullptr || MessageManager::existsAndIsCurrentThread())
                    presets.readCompare (compare);
                else
                {
                    // The PresetManager lives on the message thread. Until it reads the saved
                    // slot, Morph must not lean towards the previous project's.
                    hasOther.store (false);
                    MessageManager::callAsync ([safe = WeakReference<VesselProcessor> (this), compare]
                    {
                        if (safe != nullptr) safe->presets.readCompare (compare);
                    });
                }
            }
            updateHostDisplay (ChangeDetails().withProgramChanged (true));
            MessageManager::callAsync ([safe = WeakReference<VesselProcessor> (this)]
            {
                if (safe != nullptr) safe->presets.restoreSelectionFromState();
            });
        }
}

AudioProcessorEditor* VesselProcessor::createEditor() { return new VesselEditor (*this); }

// ---------------------------------------------------------------------------
// Sound changes (Serato static report, Nov 2026; same pattern as Starfire 1.0.4).
void VesselProcessor::takeSound() noexcept
{
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto& a = slotsA[(size_t) i];
        slotCur[(size_t) i] = { a.src.load (std::memory_order_relaxed), a.dst.load (std::memory_order_relaxed),
                                a.amount.load (std::memory_order_relaxed) };
    }

    // 1.1 A/B Morph: at the active slot's end nothing changes (the loop is skipped, so the
    // sound is exactly the knobs'); otherwise every continuous knob moves towards the
    // other slot. Switches and lists stay with the slot you picked.
    const float morph = cur[(size_t) idx (P::abMorph)];
    const float towards = ! hasOther.load() ? 0.0f : activeIsB.load() ? 1.0f - morph : morph;
    if (towards > 0.0f)
        for (int i = 0; i < kNumParams; ++i)
        {
            if (def (i).kind != Kind::flt || isSetting (i) || i == idx (P::tempo)) continue;
            const float n = ranges[(size_t) i].convertTo0to1 (cur[(size_t) i]);
            const float o = otherNorm[(size_t) i].load (std::memory_order_relaxed);
            if (n != o) cur[(size_t) i] = ranges[(size_t) i].convertFrom0to1 (dsp::clamp01 (n + (o - n) * towards));
        }
}

void VesselProcessor::updateSound() noexcept
{
    // A preset, Pour Me, A/B or project load started or finished since the last swap:
    // keep the old settings and fade first, rather than letting a block play half-old,
    // half-new settings or retune a ringing body in one sample.
    const auto change = soundGate.current();
    if (! holdingSound && (change != seenSoundChange || clearPending))
    {
        holdingSound = true;
        transitionTarget = 1.0f;
    }
    if (! holdingSound) { takeSound(); return; }

    if (! soundGate.busy() && transition >= 1.0f && swapHold >= swapHoldSamples)
    {
        // Fully dry, the effect's input silent for 10 ms and every value written: take
        // the whole new sound at once. Tails are kept on purpose (Starfire measured that
        // clearing them clicks on the way back in); the gain stages snap, unheard.
        seenSoundChange = change;
        holdingSound = false;
        if (clearPending)
        {
            // Kill / Clear on Stop: empty every ring, echo and tail while fully dry,
            // then come back in more gently (60 ms) so the plain input never ticks.
            chain.reset();
            output.reset();
            clearPending = false;
            clearFadeIn = true;
        }
        takeSound();
        inGainS.snapTo (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));
        output.snapOnNextParams();
        chain.bodyE.beginSoundChange();
        chain.echoE.jumpOnNextParams();
        chain.spaceE.jumpOnNextParams();
        transitionTarget = 0.0f;
    }
}

// One sample of the sound-change crossfade. Returns the S-curve amount (0 = sound,
// 1 = dry). An S-curve, not a straight line: a linear fade's corners are a small tick.
float VesselProcessor::advanceTransition() noexcept
{
    if (transition != transitionTarget)
        transition = transitionTarget > transition ? std::min (transitionTarget, transition + transitionOut)
                                                   : std::max (transitionTarget, transition - (clearFadeIn ? 0.5f * transitionIn : transitionIn));
    if (transition <= 0.0f && transitionTarget <= 0.0f) clearFadeIn = false;
    swapHold = transition >= 1.0f ? std::min (swapHold + 1, swapHoldSamples) : 0;
    return transition * transition * (3.0f - 2.0f * transition);
}

// ---------------------------------------------------------------------------
// Control block: sources -> matrix -> Shatter -> effective values -> engines.
void VesselProcessor::runControl (int len, float inPeak, float keyPeak, const dsp::Transport& t)
{
    const auto seed = (std::uint32_t) cur[(size_t) idx (P::seed)];

    for (int i = 0; i < kNumParams; ++i)
        norm[(size_t) i] = ranges[(size_t) i].convertTo0to1 (cur[(size_t) i]);

    // Sources (LFO / Drift rates use last block's modulated values).
    for (int l = 0; l < 2; ++l)
    {
        const int base = idx (P::lfo1Shape) + l * 4;
        dsp::LfoParams lp;
        lp.shape = (dsp::LfoShape) (int) cur[(size_t) base];
        lp.rateHz = eff[(size_t) base + 1] > 0.0f ? eff[(size_t) base + 1] : cur[(size_t) base + 1];
        lp.sync = cur[(size_t) base + 2] > 0.5f;
        lp.division = (int) cur[(size_t) base + 3];
        srcVal[(int) Src::lfo1 + l] = lfos[l].advance (lp, t, len, seed);
    }
    {
        dsp::EnvParams ep { cur[(size_t) idx (P::envAttack)], cur[(size_t) idx (P::envRelease)],
                            cur[(size_t) idx (P::envGain)] };
        // 1.1: the Envelope listens to what rings the vessel (Ring From), when a Key is connected.
        const int ring = keyLive ? (int) cur[(size_t) idx (P::ringFrom)] : 0;
        const float listen = ring == 1 ? keyPeak : ring == 2 ? std::max (inPeak, keyPeak) : inPeak;
        srcVal[(int) Src::env] = env.advance (ep, listen, len, sampleRateHz);
        srcVal[(int) Src::key] = keyEnv.advance (ep, keyPeak, len, sampleRateHz);
    }
    {
        const float rate = eff[(size_t) idx (P::driftRate)] > 0.0f ? eff[(size_t) idx (P::driftRate)] : cur[(size_t) idx (P::driftRate)];
        dsp::ChaosParams cp { rate, cur[(size_t) idx (P::driftSmooth)] };
        srcVal[(int) Src::drift] = drift.advance (cp, len, sampleRateHz, seed);
    }
    for (int k = 0; k < kNumMacros; ++k)
        srcVal[(int) Src::macro1 + k] = norm[(size_t) idx (P::macro1) + (size_t) k];

    // Matrix.
    for (const auto& s : slotCur)
    {
        if (s.dst < 0 || s.src == 0) continue;
        norm[(size_t) s.dst] += s.amount * srcVal[s.src];
    }

    // Shatter: a smooth ramp in (Shatter Time), a quick fall back out.
    const bool shatterOn = cur[(size_t) idx (P::shatter)] > 0.5f || midiPads.active (MidiPads::shatter);
    const float sTime = std::max (0.02f, cur[(size_t) idx (P::shatterTime)]);
    const float step = (float) len / (float) sampleRateHz;
    shatterRamp = shatterOn ? std::min (1.0f, shatterRamp + step / sTime)
                            : std::max (0.0f, shatterRamp - step / std::min (sTime, 0.3f));
    const float sr = shatterRamp * shatterRamp * (3.0f - 2.0f * shatterRamp);   // smoothstep
    const float sh = sr * cur[(size_t) idx (P::shatterDepth)];
    if (sh > 0.0f)
        for (const auto& m : kShatter) norm[(size_t) idx (m.p)] += sh * m.amount;
    uiShatter.store (sr, std::memory_order_relaxed);

    // Real values.
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = def (i);
        if (d.kind == Kind::flt)
        {
            norm[(size_t) i] = dsp::clamp01 (norm[(size_t) i]);
            eff[(size_t) i] = ranges[(size_t) i].convertFrom0to1 (norm[(size_t) i]);
        }
        else
        {
            eff[(size_t) i] = cur[(size_t) i];
            norm[(size_t) i] = ranges[(size_t) i].convertTo0to1 (eff[(size_t) i]);
        }
    }

    // Shatter brings Fracture (and Echo) in from silence when they are off.
    auto forceIn = [&] (P onP, P mixP, float mixWhenOff)
    {
        if (eff[(size_t) idx (onP)] > 0.5f || sh <= 1.0e-4f) return;
        eff[(size_t) idx (onP)] = 1.0f;
        eff[(size_t) idx (mixP)] = mixWhenOff;
        norm[(size_t) idx (mixP)] = mixWhenOff;
    };
    forceIn (P::frOn, P::frMix, sh);
    forceIn (P::ecOn, P::ecMix, 0.35f * sh);
    if (cur[(size_t) idx (P::frOn)] > 0.5f)
    {
        auto& fm = eff[(size_t) idx (P::frMix)];
        fm = fm + sh * (1.0f - fm);
        norm[(size_t) idx (P::frMix)] = fm;
    }

    for (int i = 0; i < kNumParams; ++i) uiNorm[(size_t) i].store (norm[(size_t) i], std::memory_order_relaxed);
    for (int l = 0; l < 2; ++l) uiLfo[l].store (srcVal[(int) Src::lfo1 + l], std::memory_order_relaxed);
    uiEnv.store (srcVal[(int) Src::env], std::memory_order_relaxed);
    uiDrift.store (srcVal[(int) Src::drift], std::memory_order_relaxed);
    uiKeyLevel.store (keyPeak, std::memory_order_relaxed);

    pushEngineParams (t, len);
}

void VesselProcessor::pushEngineParams (const dsp::Transport& t, int len)
{
    auto v = [this] (P p) { return eff[(size_t) idx (p)]; };
    auto i = [this] (P p) { return (int) std::lround (eff[(size_t) idx (p)]); };
    auto b = [this] (P p) { return eff[(size_t) idx (p)] > 0.5f; };
    const auto seed = (std::uint32_t) i (P::seed);

    dsp::ChainParams cp;
    for (int s = 0; s < kNumStages; ++s) cp.on[(size_t) s] = b (kStages[s].on);
    cp.fracturePreBody = i (P::frPos) == 1;
    cp.echoReturn = v (P::ecReturn);
    cp.echoFeedback = v (P::ecFeedback);
    cp.liquidRateHz = v (P::lqRate);
    cp.liquidSync = b (P::lqSync);
    cp.liquidDivision = i (P::lqDiv);
    chain.setParams (cp);
    for (int s = 0; s < kNumStages; ++s) uiStageOn[(size_t) s].store (cp.on[(size_t) s], std::memory_order_relaxed);

    float phase = 0.0f, inc = 0.0f;
    chain.clock (t, len, phase, inc);
    uiSloshPhase.store (phase, std::memory_order_relaxed);

    dsp::PourParams po;
    po.drive = v (P::poDrive); po.strike = v (P::poStrike); po.tilt = v (P::poTilt); po.lowCutHz = v (P::poLowCut);
    chain.pourE.setParams (po);

    const bool liquidOn = cp.on[dsp::liquid];
    dsp::BodyParams bd;
    bd.material = i (P::bdMaterial);
    bd.tune = (dsp::TuneMode) i (P::bdTune);
    bd.pitchHz = v (P::bdPitch); bd.root = i (P::bdRoot); bd.octave = i (P::bdOctave); bd.chord = i (P::bdChord);
    bd.fineCents = v (P::bdFine); bd.decaySec = v (P::bdDecay); bd.damping = v (P::bdDamping);
    bd.brightness = v (P::bdBright); bd.inharm = v (P::bdInharm); bd.spread = v (P::bdSpread);
    bd.modes = i (P::bdModes); bd.excite = (dsp::ExciteMode) i (P::bdExcite); bd.glideMs = v (P::bdGlide);
    bd.fill = v (P::fill);
    bd.slosh = liquidOn ? v (P::lqSlosh) : 0.0f;
    bd.turbulence = v (P::lqTurb);
    bd.sloshPhase = phase;
    const bool sealOn = b (P::seal) || midiPads.active (MidiPads::seal);
    bd.seal = sealOn ? 1.0f : 0.0f;
    bd.mix = v (P::bdMix);
    bd.seed = seed;

    // 1.1 MIDI Tune: once you have played, the notes tune the vessel instead of the knobs.
    int tunedNote = -1;
    const int midiTune = i (P::midiTune);
    if (midiTune == 1 && midiNotes.hasNote())
    {
        // Follow: the last note is the pitch (Free becomes Note), or the root of the chord.
        tunedNote = midiNotes.lastNote();
        if (bd.tune == dsp::TuneMode::free) bd.tune = dsp::TuneMode::note;
    }
    else if (midiTune == 2 && midiNotes.hasNote())
    {
        // Chord: the notes you played together are the modes.
        tunedNote = midiNotes.lowestNote();
        bd.tune = dsp::TuneMode::chord;
        bd.played = midiNotes.playedChord();
    }
    if (tunedNote >= 0)
    {
        bd.root = tunedNote % 12;
        bd.octave = jlimit (0, 8, tunedNote / 12 - 1);
    }
    uiTunedNote.store (tunedNote, std::memory_order_relaxed);
    bd.ringFrom = keyLive ? i (P::ringFrom) : 0;
    chain.bodyE.setParams (bd, len);

    // Strikes: MIDI notes (with velocity), the STRIKE pad's note, and the on-screen pad.
    const bool padDown = b (P::strikePad);
    float strikes = midiNotes.takeStrikes() + midiPads.takeStrikes() + (padDown && ! strikePadWasDown ? 1.0f : 0.0f);
    strikePadWasDown = padDown;
    if (strikes > 0.0f && v (P::noteStrike) > 0.0f && cp.on[dsp::body])
    {
        chain.bodyE.strike (strikes * v (P::noteStrike));
        strikeFlash = 1.0f;
        uiStrikes.fetch_add (1, std::memory_order_relaxed);
    }
    strikeFlash *= std::exp (-(float) len / (0.25f * (float) sampleRateHz));
    uiStrike.store (strikeFlash, std::memory_order_relaxed);

    dsp::FractureParams fr;
    fr.crack = v (P::frCrack); fr.grit = v (P::frGrit); fr.fold = v (P::frFold); fr.shard = v (P::frShard);
    fr.tone = v (P::frTone); fr.mix = v (P::frMix); fr.seed = seed;
    fr.shardHz = chain.bodyE.fundamentalHz();
    chain.fractureE.setParams (fr);

    dsp::LiquidParams lq;
    lq.ripple = v (P::lqRipple); lq.turbulence = v (P::lqTurb); lq.mix = v (P::lqMix);
    lq.phase = phase; lq.phaseInc = inc; lq.seed = seed;
    chain.liquidE.setParams (lq);

    dsp::EchoParams ec;
    ec.timeMs = b (P::ecSync) ? (float) std::min (2000.0, 60000.0 / t.bpm * dsp::divisionBeats (i (P::ecDiv))) : v (P::ecTime);
    ec.feedback = v (P::ecFeedback); ec.pingPong = b (P::ecPingPong); ec.toneHz = v (P::ecTone);
    ec.wobble = v (P::ecWobble); ec.mix = v (P::ecMix);
    chain.echoE.setParams (ec);

    dsp::ReverbParams sp;
    sp.mode = (dsp::ReverbMode) i (P::spMode);
    sp.size = v (P::spSize); sp.decaySec = v (P::spDecay); sp.predelayMs = v (P::spPredelay); sp.dampHz = v (P::spDamp);
    sp.lowCutHz = v (P::spLowCut); sp.shimmer = v (P::spShimmer); sp.modulation = v (P::spMod);
    sp.freeze = sealOn && b (P::sealSpace);
    sp.mix = v (P::spMix);
    chain.spaceE.setParams (sp);

    dsp::OutputParams op;
    op.width = v (P::width); op.bassMonoHz = v (P::bassMono); op.mix = v (P::mix);
    op.delta = b (P::delta); op.outGain = Decibels::decibelsToGain (v (P::outGain)); op.limiter = b (P::limiter);
    output.setParams (op);
}

// ---------------------------------------------------------------------------
void VesselProcessor::handleMidi (const MidiMessage& m) noexcept
{
    if (m.isController() && ! m.isAllNotesOff() && ! m.isAllSoundOff())
    {
        midiLearn.handleCc (m.getControllerNumber(), m.getControllerValue());
        return;
    }
    if (midiPads.handle (m)) return;   // a pad's note (or another channel)
    if (m.isNoteOn()) midiNotes.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) midiNotes.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) midiNotes.allOff();
}

void VesselProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    midiPads.syncMode();
    auto nextMidi = midi.cbegin();
    // Everything up to (not including) `before` acts now, so a note lands within 0.7 ms.
    auto takeMidi = [&] (int before)
    {
        for (; nextMidi != midi.cend() && (*nextMidi).samplePosition < before; ++nextMidi) handleMidi ((*nextMidi).getMessage());
    };
    // 1.1: the main bus only (the Key bus is read separately, below).
    const int numIn = getMainBusNumInputChannels(), numOut = getMainBusNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (n == 0 || numOut == 0) { takeMidi (std::numeric_limits<int>::max()); midi.clear(); return; }
    // Kill, host resets and Clear on Stop. From silence a clear is instant (nothing to
    // click); under sound it rides the sound-change fade: dry, clear, back in.
    {
        const bool silent = lastOutPeak <= kSilence;
        const bool clearOnStop = raw[(size_t) idx (P::clearStop)]->load (std::memory_order_relaxed) > 0.5f;
        auto clear = [&] { if (silent) { chain.reset(); output.reset(); } else clearPending = true; };
        if (killRequested.exchange (false)) clear();
        if (hostResetPending.exchange (false, std::memory_order_acq_rel) && (silent || clearOnStop)) clear();
    }

    // Tempo and position. When the host is stopped (or sends nothing, as in
    // the standalone app) a free-running clock keeps synced effects moving.
    double bpm = cur[(size_t) idx (P::tempo)];
    bool playing = false;
    double hostPpq = 0.0;
    bool hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bp = pos->getBpm()) bpm = *bp;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hasPpq = true; }
        }
    bpm = jlimit (20.0, 999.0, bpm);
    uiBpm.store ((float) bpm, std::memory_order_relaxed);

    dsp::Transport t;
    t.bpm = bpm;
    t.sampleRate = sampleRateHz;
    t.playing = playing && hasPpq;
    t.ppq = t.playing ? hostPpq : freePpq;

    // Clear on Stop also covers hosts that stop without calling reset().
    if (wasPlaying && ! t.playing && lastOutPeak > kSilence
        && raw[(size_t) idx (P::clearStop)]->load (std::memory_order_relaxed) > 0.5f)
        clearPending = true;
    wasPlaying = t.playing;

    // Playhead jumps: a loop wrapping round, a locate, or play starting somewhere other
    // than where the clock was heading (the free clock keeps running while stopped).
    // More than ~1.3 ms away is a real jump; host rounding and tempo ramps stay far
    // below that. Over sound, synced LFOs and the slosh ease onto the new position
    // instead of snapping (heard as a click on every loop in Serato). From silence they
    // land exactly on the grid, so playback still matches a bounce.
    if (t.playing && std::abs (t.ppq - freePpq) > 64.0 * t.beatsPerSample() && lastOutPeak > 1.0e-4f)
    {
        for (auto& l : lfos) l.armGlide();
        chain.armGlide();
    }

    // Mono runs as dual-mono through the second scratch channel.
    if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);   // host exceeded its block size
    float* L = buffer.getWritePointer (0);
    float* R = numOut >= 2 ? buffer.getWritePointer (1) : nullptr;

    // 1.1: the Key (sidechain) input, when the host has one connected.
    const float* key[2] = { nullptr, nullptr };
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            const auto kb = getBusBuffer (buffer, true, 1);
            for (int ch = 0; ch < std::min (2, kb.getNumChannels()); ++ch) key[ch] = kb.getReadPointer (ch);
            if (key[1] == nullptr) key[1] = key[0];
        }
    keyLive = key[0] != nullptr;
    uiKeyConnected.store (keyLive, std::memory_order_relaxed);

    float inPeakBlock = 0.0f, outPeak = 0.0f, grMin = 1.0f;

    for (int start = 0; start < n; start += kControlBlock)
    {
        const int len = std::min (kControlBlock, n - start);
        float monoR[kControlBlock];
        float* l = L + start;
        float* r = R != nullptr ? R + start : monoR;
        if (R == nullptr) std::copy (l, l + len, monoR);

        takeMidi (start + len);
        updateSound();
        inGainS.setTarget (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));

        // Sound-change crossfade for this control block (all zeros when none is running).
        float fade[kControlBlock], inL[kControlBlock], inR[kControlBlock];
        bool fading = false;
        for (int k = 0; k < len; ++k)
        {
            fade[k] = advanceTransition();
            fading = fading || fade[k] > 0.0f;
        }

        // Input gain, then keep the dry reference for Mix / Delta. During a sound change
        // the effect's input fades with the output, so the swap happens on silence and
        // no delay line or reverb records the jump (it would replay it later).
        float pk = 0.0f;
        float* dl = dry.getWritePointer (0, start);
        float* dr = dry.getWritePointer (1, start);
        for (int k = 0; k < len; ++k)
        {
            inL[k] = l[k]; inR[k] = r[k];
            const float g = inGainS.next();
            l[k] *= g; r[k] *= g;
            dl[k] = l[k]; dr[k] = r[k];
            pk = std::max ({ pk, std::abs (l[k]), std::abs (r[k]) });
            if (fading) { const float feed = 1.0f - fade[k]; l[k] *= feed; r[k] *= feed; }
        }
        inPeakBlock = std::max (inPeakBlock, pk);

        // 1.1: the Key input at Key Gain, faded with the input during a sound change.
        float keyL[kControlBlock], keyR[kControlBlock], kpk = 0.0f;
        if (keyLive)
        {
            const float kg = Decibels::decibelsToGain (cur[(size_t) idx (P::keyGain)]);
            for (int k = 0; k < len; ++k)
            {
                const float feed = fading ? kg * (1.0f - fade[k]) : kg;
                keyL[k] = key[0][start + k] * feed;
                keyR[k] = key[1][start + k] * feed;
                kpk = std::max ({ kpk, std::abs (keyL[k]), std::abs (keyR[k]) });
            }
            chain.bodyE.setKeyInput (keyL, keyR, 1.0f);
        }
        else
            chain.bodyE.setKeyInput (nullptr, nullptr, 0.0f);

        runControl (len, pk, kpk, t);
        // Detectors: hold while fading out; from the swap, rise-only through the fade-in
        // and 150 ms beyond it, while the new settings' own smoothers are still gliding
        // (a level still rising after the fade read as a hit, Nov 2026).
        if (transition > 0.0f && ! holdingSound) settleLeft = settleSamples;
        else if (settleLeft > 0) settleLeft = std::max (0, settleLeft - len);
        chain.setDetectorMode (holdingSound ? 1 : (transition > 0.0f || settleLeft > 0) ? 2 : 0);
        chain.process (l, r, len, t);
        chain.bodyE.setKeyInput (nullptr, nullptr, 0.0f);
        output.process (dl, dr, l, r, len);
        if (fading)
            for (int k = 0; k < len; ++k)
            {
                l[k] += (inL[k] - l[k]) * fade[k];
                r[k] += (inR[k] - r[k]) * fade[k];
            }
        grMin = std::min (grMin, output.gainReduction());
        t.ppq += t.beatsPerSample() * len;

        for (int k = 0; k < len; ++k) outPeak = std::max ({ outPeak, std::abs (l[k]), std::abs (r[k]) });
        if (R == nullptr)
            for (int k = 0; k < len; ++k) l[k] = 0.5f * (l[k] + r[k]);
    }
    freePpq = t.ppq;
    lastOutPeak = outPeak;

    uiInPeak.store (inPeakBlock, std::memory_order_relaxed);
    uiOutPeak.store (outPeak, std::memory_order_relaxed);
    uiGainReduction.store (grMin, std::memory_order_relaxed);
    uiSeal.store (std::max (eff[(size_t) idx (P::seal)], midiPads.active (MidiPads::seal) ? 1.0f : 0.0f), std::memory_order_relaxed);
    uiBodyLevel.store (chain.bodyE.level(), std::memory_order_relaxed);
    uiFundamental.store (chain.bodyE.fundamentalHz(), std::memory_order_relaxed);
    for (int k = 0; k < dsp::kMaxModes; ++k)
    {
        uiModeHz[(size_t) k].store (chain.bodyE.modeHz (k), std::memory_order_relaxed);
        uiModeLevel[(size_t) k].store (chain.bodyE.modeLevel (k), std::memory_order_relaxed);
    }
}

} // namespace vessel

// Plugin entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new vessel::VesselProcessor();
}
