// Midnight Zero, browser edition - Copyright (C) 2026 LexLongcoding. SPDX-License-Identifier: AGPL-3.0-or-later
// Build-time tool: prints the parameter table, factory sounds and drum note map as JSON for the page.
#include "dsp/DrumEngine.h"
#include "seq/NoteMap.h"
#include <cstdio>
#include <map>
#include <sstream>
using namespace mz;
struct Raw { const char* name; const char* category; const char* data; };
static const Raw synthRaw[] = {
#include "FactorySynth.inc"
};
static const Raw kitRaw[] = {
#include "FactoryKits.inc"
};
static const Raw voiceRaw[] = {
#include "FactoryVoices.inc"
};
static std::string q (const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; }
static const char* fields[D_COUNT] = { "model", "tune", "decay", "sweep", "stime", "fm", "ratio", "noise", "tone", "drive", "level", "pan", "send" };
template <size_t N> static void list (const char* key, const Raw (&r)[N], bool voice)
{
    printf (",\n%s:[", q (key).c_str());
    for (size_t k = 0; k < N; ++k)
    {
        std::map<int, float> v; std::stringstream s (r[k].data); std::string t, out;
        while (s >> t)
        {
            const auto e = t.find ('='); const auto id = t.substr (0, e); int i = -1; const float x = std::stof (t.substr (e + 1));
            if (voice) { for (int f = 0; f < D_COUNT; ++f) if (id == fields[f]) i = f; } else i = paramIndex (id);
            if (i < 0) { fprintf (stderr, "unknown parameter %s in %s\n", id.c_str(), r[k].name); exit (1); }
            v[i] = x;
        }
        for (auto& [i, x] : v) { if (! voice && x == specs()[(size_t) i].def) continue; char b[48]; snprintf (b, sizeof b, "%s%d:%.6g", out.empty() ? "" : " ", i, x); out += b; }
        printf ("%s\n[%s,%s,%s]", k ? "," : "", q (r[k].name).c_str(), q (r[k].category).c_str(), q (out).c_str());
    }
    printf ("]");
}
int main()
{
    printf ("{\"params\":["); bool first = true;
    for (auto& s : specs())
    {
        printf ("%s\n[%s,%s,%s,%.6g,%.6g,%.6g,%.6g,%d", first ? "" : ",", q (s.id).c_str(), q (s.name).c_str(), q (s.label).c_str(), s.min, s.max, s.def, s.centre, (int) s.unit); first = false;
        if (s.choices) { printf (",["); for (size_t i = 0; i < s.choices->size(); ++i) printf ("%s%s", i ? "," : "", q ((*s.choices)[i]).c_str()); printf ("]"); }
        printf ("]");
    }
    printf ("],\n\"synthEnd\":%d,\"kitStart\":%d,\"kitEnd\":%d,\"drums\":%d,\"fields\":%d,\"voiceFields\":%d,\n\"pads\":[", kSynthFx + F_COUNT, kDrumFx, kDrumLevel + 1, kDrums, (int) D_COUNT, (int) D_LEVEL);
    for (int p = 0; p < kPads; ++p) printf ("%s%s", p ? "," : "", q (padName (p)).c_str());
    printf ("],\n\"algos\":["); first = true;   // carriers, feedback from / to, then the modulators of each operator
    for (auto& r : algorithms()) { printf ("%s[%d,%d,%d", first ? "" : ",", r.carriers, r.fbSrc, r.fbDst); first = false; for (int m : r.mods) printf (",%d", m); printf ("]"); }
    printf ("],\n\"waves\":[");
    for (int w = 0; w < 8; ++w) { printf ("%s[", w ? "," : ""); for (int i = 0; i <= 64; ++i) printf ("%s%.2f", i ? "," : "", waves().t[w][i * WaveTables::size / 64]); printf ("]"); }
    printf ("],\n\"notes\":["); NoteMap m;
    for (int n = 0; n < 128; ++n) { float s = 0; DrumEngine::gmOffset (n, s); printf ("%s[%d,%g]", n ? "," : "", m.padForNote (n), s); }
    printf ("]"); list ("patches", synthRaw, false); list ("kits", kitRaw, false); list ("voices", voiceRaw, true); printf ("}\n");
}
