// Vessel 1.1 engine tests: Note Strike, the Key input (Ring From), a played chord
// (MIDI Tune: Chord), the Steel and Stone materials, and how a far retune at a sound
// change treats a ringing tail.

#include "TestUtil.h"
#include "dsp/BodyEngine.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace testutil;
using Catch::Approx;

namespace
{
BodyParams body (int material = 8, int octave = 3)
{
    BodyParams p;
    p.material = material;     // 8 = Steel
    p.tune = TuneMode::note;
    p.root = 9;                // A
    p.octave = octave;         // A3 = 220 Hz
    p.mix = 1.0f;
    p.spread = 0.0f;
    p.glideMs = 0.0f;
    p.decaySec = 2.0f;
    return p;
}

// Renders in 32-sample control blocks, with an optional Key input and a strike at the start.
void run (BodyEngine& b, const BodyParams& p, Stereo& s, const Stereo* key = nullptr, float strikeAtStart = 0.0f)
{
    Transport t;
    t.sampleRate = kFs;
    for (size_t i = 0; i < s.size(); i += 32)
    {
        const int n = (int) std::min<size_t> (32, s.size() - i);
        b.setParams (p, n);
        if (i == 0 && strikeAtStart > 0.0f) b.strike (strikeAtStart);
        b.setKeyInput (key != nullptr ? &key->l[i] : nullptr, key != nullptr ? &key->r[i] : nullptr, 1.0f);
        b.process (&s.l[i], &s.r[i], n, t);
    }
    b.setKeyInput (nullptr, nullptr, 0.0f);
}
} // namespace

TEST_CASE ("Strike: from silence it rings the vessel at its tuning, starting smoothly")
{
    BodyEngine b;
    b.prepare (kFs, 32);
    const auto p = body();
    Stereo y (48000);
    run (b, p, y, nullptr, 1.0f);
    REQUIRE (allFinite (y));
    const float pk = peak (y);
    REQUIRE (pk > 0.08f);
    REQUIRE (pk < 0.6f);                                     // well under the ceiling at full velocity
    REQUIRE (std::abs (y.l[0]) < 0.02f * pk);                // each ring starts from zero, through a soft mallet: no click
    REQUIRE (maxStep (y.l) < 0.25f * pk);
    REQUIRE (toneLevel (y.l, 220.0, 2400, 26400) > 4.0f * toneLevel (y.l, 300.0, 2400, 26400));   // at the note
}

TEST_CASE ("Strike: rings at the same level whatever played before (auto level)")
{
    float level[2] {};
    for (int q = 0; q < 2; ++q)
    {
        BodyEngine b;
        b.prepare (kFs, 32);
        const auto p = body (8);
        Stereo pre = music (2.0, q == 0 ? 0.01f : 0.3f);     // quiet and loud before: the auto level differs
        run (b, p, pre);
        Stereo quiet (144000);                                // 3 s: let that ring away (Decay 2 s)
        run (b, p, quiet);
        Stereo hit (24000);
        run (b, p, hit, nullptr, 1.0f);
        level[q] = toneLevel (hit.l, 220.0, 1200, 13200);
    }
    INFO ("after quiet " << db (level[0]) << " dB, after loud " << db (level[1]) << " dB");
    REQUIRE (db (level[0]) == Approx (db (level[1])).margin (3.0));
}

TEST_CASE ("Strike: a zero amount, and strikes in one block, stay within bounds")
{
    BodyEngine b;
    b.prepare (kFs, 32);
    const auto p = body (2);   // Bronze
    Stereo none (9600);
    run (b, p, none, nullptr, 0.0f);
    REQUIRE (peak (none) == 0.0f);
    Stereo many (48000);
    Transport t;
    t.sampleRate = kFs;
    for (size_t i = 0; i < many.size(); i += 32)
    {
        b.setParams (p, 32);
        if (i == 0) for (int k = 0; k < 20; ++k) b.strike (1.0f);   // a flam of 20 notes: capped
        b.process (&many.l[i], &many.r[i], 32, t);
    }
    REQUIRE (allFinite (many));
    REQUIRE (peak (many) < 1.25f);   // under the body's soft ceiling
}

TEST_CASE ("Key: Ring From Key rings the vessel from the Key input alone")
{
    BodyEngine b;
    b.prepare (kFs, 32);
    auto p = body();
    p.ringFrom = 1;
    Stereo y (48000);                          // the track itself is silent
    const Stereo key = sine (220.0, 1.0, 0.3f);
    run (b, p, y, &key);
    REQUIRE (allFinite (y));
    REQUIRE (toneLevel (y.l, 220.0, 12000) > 0.01f);
}

TEST_CASE ("Key: with Ring From Input the Key is never heard, exactly")
{
    BodyEngine b;
    b.prepare (kFs, 32);
    auto p = body();
    p.ringFrom = 0;
    Stereo y (24000);
    const Stereo key = sine (220.0, 0.5, 0.5f);
    run (b, p, y, &key);
    REQUIRE (peak (y) == 0.0f);
}

TEST_CASE ("Key: Ring From Key does not ring from the track, which still passes through")
{
    auto p = body();
    p.mix = 0.5f;
    p.ringFrom = 1;
    const Stereo x = sine (330.0, 0.5, 0.3f);
    Stereo key (x.size());                     // a connected but silent Key
    BodyEngine b;
    b.prepare (kFs, 32);
    Stereo y = x;
    run (b, p, y, &key);
    const float dryG = std::pow (1.0f - 0.5f, 0.6f);
    float worst = 0.0f;
    for (size_t i = 4800; i < y.size(); ++i) worst = std::max (worst, std::abs (y.l[i] - x.l[i] * dryG));
    REQUIRE (worst < 1.0e-6f);
}

TEST_CASE ("Played chord: the modes land on the held notes, stacked above the top note")
{
    PlayedChord pc;
    pc.count = 3;
    pc.semis = { 0, 4, 7 };
    const float expected[] = { 0.0f, 4.0f, 7.0f, 12.0f, 16.0f, 19.0f, 24.0f };
    for (int k = 0; k < 7; ++k)
        REQUIRE (modeRatio (TuneMode::chord, 0, 2, k, &pc) == Approx (std::exp2 (expected[k] / 12.0f)).epsilon (1e-5));

    PlayedChord wide;                          // a spread chord: C and the E above the octave
    wide.count = 2;
    wide.semis = { 0, 16 };
    REQUIRE (modeRatio (TuneMode::chord, 0, 2, 2, &wide) == Approx (4.0f).epsilon (1e-5));   // the next stack starts two octaves up

    PlayedChord none;                          // no chord played: the Chord list, as in 1.0
    for (int k = 0; k < kMaxModes; ++k)
        REQUIRE (modeRatio (TuneMode::chord, 0, 2, k, &none) == modeRatio (TuneMode::chord, 0, 2, k));
}

TEST_CASE ("Materials: Steel and Stone are appended and their fundamentals ring")
{
    REQUIRE (kNumMaterials == 10);
    REQUIRE (std::string (materials()[8].name) == "Steel");
    REQUIRE (std::string (materials()[9].name) == "Stone");
    for (int m : { 8, 9 })
    {
        REQUIRE (materials()[(size_t) m].ratio[0] == 1.0f);
        BodyEngine b;
        b.prepare (kFs, 32);
        Stereo y (48000);
        run (b, body (m), y, nullptr, 1.0f);
        REQUIRE (toneLevel (y.l, 220.0, 0, 9600) > 0.005f);
    }
}

TEST_CASE ("Sound change: a far retune tames the carried tail, a near one keeps it as in 1.0")
{
    // A low tail (A1) ringing, then a sound change that retunes the vessel upwards.
    auto tailAfter = [] (int octavesUp)
    {
        BodyEngine b;
        b.prepare (kFs, 32);
        auto low = body (3, 1);   // Iron, A1
        low.decaySec = 8.0f;
        Stereo hit (24000);
        run (b, low, hit, nullptr, 1.0f);
        const float before = peak (hit, 19200, 24000);
        b.beginSoundChange();
        auto high = low;
        high.octave = 1 + octavesUp;
        Stereo after (4800);
        run (b, high, after);
        // Energy in the modes right after the jump, relative to before (peak of the ring).
        return std::sqrt (rms (after.l, 0, 960) * rms (after.l, 0, 960)) / std::max (1.0e-9f, before);
    };
    const float near = tailAfter (2), far = tailAfter (4);
    REQUIRE (near > 0.2f);          // two octaves up: the tail carries on (as in 1.0)
    REQUIRE (far < 0.35f * near);   // four octaves up: scaled down (by (4/16)^2 per mode)
}
