// Midnight Zero, browser edition - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A thin C interface around the plugin's own engine (Source/ in the MidnightZero repo), for an AudioWorklet.
// It follows MidnightZeroProcessor::processBlock: the same smoothing, 64-sample steps, effects order and output stage.
#include "dsp/DrumEngine.h"
#include "dsp/DxSysex.h"
#include "seq/Sequencer.h"
#include <cstdlib>
using namespace mz;
#define API(name) extern "C" __attribute__ ((export_name (#name)))

// The engine never throws; these keep the C++ exception runtime out of the build.
extern "C" void* __cxa_allocate_exception (unsigned long) { abort(); }
extern "C" void __cxa_throw (void*, void*, void* (*) (void*)) { abort(); }

namespace
{
    constexpr int kMax = 128, kScope = 512;
    float target[kNumParams], live[kNumParams]; bool glides[kNumParams];
    float L[kMax], R[kMax], sL[kMax], sR[kMax], scope[kScope]; int scopePos = 0; float peak = 0;
    FmEngine synth; DrumEngine drums; FxRack fxSynth, fxDrums; bool drumMode = false; uint32_t noise = 1;
    decu::Sequencer seq; bool playing = false, freeRunning = false, rec = false; double ppq = 0, rate = 48000, lateness = 0; uint32_t mutes = 0, hits = 0;
    int recorded[4]; int numRecorded = 0;
    uint8_t file[1 << 20]; std::vector<DxVoice> dxVoices;
    void smooth (bool snap) { for (int i = 0; i < kNumParams; ++i) live[i] = snap || ! glides[i] ? target[i] : live[i] + (target[i] - live[i]) * .35f; }
    void trigger (int pad, float vel, float semis) { drums.trigger (pad, vel, semis); hits |= 1u << pad; }
    /** REC. A player hears the beat late by the audio output's delay, so a hit is matched to what was sounding then. */
    void record (int track, int vel)
    {
        const double at = ppq * 4, heard = at - lateness * target[G_TEMPO] / 60.0 * 4; const auto n = (int64_t) std::llround (at), n1 = (int64_t) std::llround (heard); int slot = seq.playingSlot();
        if (slot < 0 || n1 < 0) return;
        int64_t local = n1; if (seq.songMode.load()) { const int pos = seq.songEntryAt (n1, local); if (pos < 0) return; slot = seq.song[(size_t) pos].load(); }
        auto& p = seq.patterns[(size_t) slot]; const int step = (int) (local % std::max (1, (int) p.length[track].load()));
        if (n1 != n) p.velocity[track][step] = (uint8_t) vel;   // already past, so nothing to hold back
        else if (! seq.recordHit (track, 0, (uint8_t) vel)) return;   // also keeps a step still to come from sounding twice
        recorded[0] = slot; recorded[1] = track; recorded[2] = step; recorded[3] = vel; ++numRecorded;
    }
    // WebAssembly can't flush denormals to zero, so fading tails would get slow. Noise at -360 dB keeps them away.
    void floorNoise (float* a, float* b, int n) { for (int i = 0; i < n; ++i) { noise = noise * 1664525u + 1013904223u; const float x = (noise >> 31) ? 1e-18f : -1e-18f; a[i] += x; b[i] -= x; } }
}

API (init) void init (double sampleRate)
{
    rate = sampleRate;
    for (int i = 0; i < kNumParams; ++i) { const auto& s = specs()[(size_t) i]; target[i] = s.def; glides[i] = ! (s.unit == Unit::Integer || s.unit == Unit::Toggle || s.unit == Unit::Choice); }
    smooth (true); synth.prepare (rate, live); drums.prepare (rate, live); fxSynth.prepare (rate); fxDrums.prepare (rate);
}
API (params) float* params() { return target; }
API (snap) void snap() { smooth (true); }
API (outL) float* outL() { return L; }
API (outR) float* outR() { return R; }
API (setMode) void setMode (int d) { if ((d != 0) == drumMode) return; drumMode = d != 0; synth.reset(); drums.reset(); fxSynth.clear(); fxDrums.clear(); playing = false; seq.rollHeld = 0; }
API (noteOn) void noteOn (int n, int v) { synth.noteOn (n, v); }
API (noteOff) void noteOff (int n) { synth.noteOff (n); }
API (hit) void hit (int pad, float vel, float semis) 
{
    if (pad < 0 || pad >= kPads) return;
    trigger (pad, vel, semis); if (rec && freeRunning) record (pad, std::clamp ((int) std::lround (vel * 127), 1, 127));
}
// ---- step sequencer: the plugin's own class, on its own clock
API (seqPlay) void seqPlay (int on) { if (on && ! playing) freeRunning = false; playing = on != 0; }   // always from the top
API (seqRec) void seqRec (int on) { rec = on != 0; }
API (seqLateness) void seqLateness (double seconds) { lateness = std::clamp (seconds, 0.0, 0.4); }
API (seqMute) void seqMute (int mask) { mutes = (uint32_t) mask; }
API (seqSlot) void seqSlot (int s) { seq.selectedSlot = std::clamp (s, 0, decu::kPatternSlots - 1); }
API (seqRoll) void seqRoll (int track, int on)
{
    const uint32_t bit = 1u << (track & 15); if (on) { seq.rollHeld = seq.rollHeld.load() | bit; if (! freeRunning) trigger (track & 15, .8f, 0); } else seq.rollHeld = seq.rollHeld.load() & ~bit;
}
API (seqRollRate) void seqRollRate (int r) { seq.rollRate = std::clamp (r, 0, decu::kLiveRollRates - 1); }
API (seqClear) void seqClear (int slot) { seq.patterns[(size_t) (slot & 15)].clear(); }
API (seqSet) void seqSet (int slot, int field, int t, int s, int v)
{
    auto& p = seq.patterns[(size_t) (slot & 15)]; t &= 15; s &= 63;
    switch (field)
    {
        case 0: p.velocity[t][s] = (uint8_t) std::clamp (v, 0, 127); break;
        case 1: p.probability[t][s] = (uint8_t) std::clamp (v, 0, 100); break;
        case 2: p.roll[t][s] = (uint8_t) std::clamp (v, 0, decu::kRollOptions - 1); break;
        case 3: p.shift[t][s] = (int8_t) std::clamp (v, -decu::kMaxShift, decu::kMaxShift); break;
        case 4: p.length[t] = (uint8_t) std::clamp (v, 1, decu::kSeqSteps); break;
        case 5: p.swing[t] = v != 0; break;
        case 6: p.shuffle = (uint8_t) std::clamp (v, 0, 127); break;
    }
}
API (seqSong) void seqSong (int pos, int entry) { seq.song[(size_t) (pos & 63)] = (int8_t) std::clamp (entry, -2, decu::kPatternSlots - 1); }
API (seqSongMode) void seqSongMode (int on) { seq.songMode = on != 0; }
API (seqPlaying) int seqPlaying() { return playing; }
API (seqNow) int seqNow() { return seq.uiPlayingSlot.load(); }
API (seqStep) int seqStep (int t) { return seq.uiStep[(size_t) (t & 15)].load(); }
API (seqSongPos) int seqSongPos() { return seq.uiSongPos.load(); }
API (takeHits) int takeHits() { const auto h = hits; hits = 0; return (int) h; }
API (recCount) int recCount() { return numRecorded; }
API (recPtr) int* recPtr() { return recorded; }
 void bend (float b) { synth.setBend (b); }
API (wheel) void wheel (float w) { synth.setWheel (w); }
API (pressure) void pressure (float p) { synth.setPressure (p); }
API (sustain) void sustain (int s) { synth.setSustain (s != 0); }
API (allOff) void allOff() { synth.allNotesOff(); }
API (panic) void panic() { synth.reset(); drums.reset(); fxSynth.clear(); fxDrums.clear(); playing = false; seq.rollHeld = 0; }
API (voices) int voices() { return synth.activeVoices(); }
API (opLevel) float opLevel (int o) { return synth.opLevel (o & 7); }
API (arpLed) int arpLed() { return synth.led().load(); }
API (scopePtr) float* scopePtr() { return scope; }
API (scopeAt) int scopeAt() { return scopePos; }
API (takePeak) float takePeak() { const float p = peak; peak = 0; return p; }

API (process) void process (int n)
{
    n = n > kMax ? kMax : n; for (int i = 0; i < n; ++i) L[i] = R[i] = sL[i] = sR[i] = 0;
    const double bpm = target[G_TEMPO]; synth.setHq (target[G_HQ] > .5f); synth.setTuning (target[G_TUNE]);
    if (! drumMode) for (int i = 0; i < n; i += 64)
    {
        const int c = n - i < 64 ? n - i : 64; smooth (false);
        synth.render (L + i, R + i, c, bpm, -1.0); floorNoise (L + i, R + i, c); fxSynth.process (L + i, R + i, L + i, R + i, c, live + kSynthFx, bpm);
    }
    else
    {
        decu::Sequencer::Transport tr; tr.ppqPerSample = bpm / 60.0 / rate;
        if (playing) { if (! freeRunning) ppq = 0; tr.playing = tr.freeRunning = tr.playSelected = true; tr.ppq = ppq; ppq += n * tr.ppqPerSample; }
        freeRunning = playing; seq.beginBlock (tr, n, decu::Sequencer::SourceBoth, mutes);
        // audio is rendered up to each hit first, so steps land on their exact sample
        int at = 0;
        auto render = [&] (int to) { while (at < to) { const int c = std::min (64, to - at); smooth (false); drums.render (L + at, R + at, sL + at, sR + at, c); floorNoise (sL + at, sR + at, c); fxDrums.process (L + at, R + at, sL + at, sR + at, c, live + kDrumFx, bpm); at += c; } };
        seq.run (0, n, [&] (int s, int track, uint8_t vel) { render (std::clamp (s, at, n)); trigger (track, (float) vel / 127.f, 0); });
        render (n);
        if (seq.songFinished.exchange (false)) playing = false;
    }
    const float vol = live[G_VOLUME] * live[G_VOLUME] * 1.78f;
    for (int i = 0; i < n; ++i)
    {
        L[i] = softClip (L[i] * vol); R[i] = softClip (R[i] * vol); peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
        if ((i & 3) == 0) { scope[scopePos] = (L[i] + R[i]) * .5f; scopePos = (scopePos + 1) % kScope; }
    }
}

// ---- DX7 files: copy the bytes to filePtr(), call dxParse(size), then dxName(i) / dxLoad(i) (writes into params())
API (filePtr) uint8_t* filePtr() { return file; }
API (fileMax) int fileMax() { return (int) sizeof (file); }
API (dxParse) int dxParse (int size) { dxVoices = dx::parse (file, (size_t) size); return (int) dxVoices.size(); }
API (dxName) const char* dxName (int i) { return dxVoices[(size_t) i].name.c_str(); }
API (dxLoad) void dxLoad (int i) { dx::toParams (dxVoices[(size_t) i], target); }
