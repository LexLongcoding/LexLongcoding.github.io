// Midnight Zero, browser edition - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A thin C interface around the plugin's own engine (Source/ in the MidnightZero repo), for an AudioWorklet.
// It follows MidnightZeroProcessor::processBlock: the same smoothing, 64-sample steps, effects order and output stage.
#include "dsp/DrumEngine.h"
#include "dsp/DxSysex.h"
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
    uint8_t file[1 << 20]; std::vector<DxVoice> dxVoices;
    void smooth (bool snap) { for (int i = 0; i < kNumParams; ++i) live[i] = snap || ! glides[i] ? target[i] : live[i] + (target[i] - live[i]) * .35f; }
    // WebAssembly can't flush denormals to zero, so fading tails would get slow. Noise at -360 dB keeps them away.
    void floorNoise (float* a, float* b, int n) { for (int i = 0; i < n; ++i) { noise = noise * 1664525u + 1013904223u; const float x = (noise >> 31) ? 1e-18f : -1e-18f; a[i] += x; b[i] -= x; } }
}

API (init) void init (double rate)
{
    for (int i = 0; i < kNumParams; ++i) { const auto& s = specs()[(size_t) i]; target[i] = s.def; glides[i] = ! (s.unit == Unit::Integer || s.unit == Unit::Toggle || s.unit == Unit::Choice); }
    smooth (true); synth.prepare (rate, live); drums.prepare (rate, live); fxSynth.prepare (rate); fxDrums.prepare (rate);
}
API (params) float* params() { return target; }
API (snap) void snap() { smooth (true); }
API (outL) float* outL() { return L; }
API (outR) float* outR() { return R; }
API (setMode) void setMode (int d) { if ((d != 0) == drumMode) return; drumMode = d != 0; synth.reset(); drums.reset(); fxSynth.clear(); fxDrums.clear(); }
API (noteOn) void noteOn (int n, int v) { synth.noteOn (n, v); }
API (noteOff) void noteOff (int n) { synth.noteOff (n); }
API (hit) void hit (int pad, float vel, float semis) { drums.trigger (pad, vel, semis); }
API (bend) void bend (float b) { synth.setBend (b); }
API (wheel) void wheel (float w) { synth.setWheel (w); }
API (pressure) void pressure (float p) { synth.setPressure (p); }
API (sustain) void sustain (int s) { synth.setSustain (s != 0); }
API (allOff) void allOff() { synth.allNotesOff(); }
API (panic) void panic() { synth.reset(); drums.reset(); fxSynth.clear(); fxDrums.clear(); }
API (voices) int voices() { return synth.activeVoices(); }
API (arpLed) int arpLed() { return synth.led().load(); }
API (scopePtr) float* scopePtr() { return scope; }
API (scopeAt) int scopeAt() { return scopePos; }
API (takePeak) float takePeak() { const float p = peak; peak = 0; return p; }

API (process) void process (int n)
{
    n = n > kMax ? kMax : n; for (int i = 0; i < n; ++i) L[i] = R[i] = sL[i] = sR[i] = 0;
    const double bpm = target[G_TEMPO]; synth.setHq (target[G_HQ] > .5f); synth.setTuning (target[G_TUNE]);
    for (int i = 0; i < n; i += 64)
    {
        const int c = n - i < 64 ? n - i : 64; smooth (false);
        if (! drumMode) { synth.render (L + i, R + i, c, bpm, -1.0); floorNoise (L + i, R + i, c); fxSynth.process (L + i, R + i, L + i, R + i, c, live + kSynthFx, bpm); }
        else { drums.render (L + i, R + i, sL + i, sR + i, c); floorNoise (sL + i, sR + i, c); fxDrums.process (L + i, R + i, sL + i, sR + i, c, live + kDrumFx, bpm); }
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
