// Zufallstempo: reine Logik ohne Win32, damit sie einzeln testbar ist.
#pragma once

static const int kTempoMin = 1, kTempoMax = 30;   // Klicks/s je Folge

struct TempoRange { long lo, hi; };

static inline long ClampTempo(long v) { return v < kTempoMin ? kTempoMin : (v > kTempoMax ? kTempoMax : v); }
// Ein Griff schiebt den anderen mit, damit lo <= hi bleibt.
static inline void SetLo(TempoRange& r, long v) { r.lo = ClampTempo(v); if (r.hi < r.lo) r.hi = r.lo; }
static inline void SetHi(TempoRange& r, long v) { r.hi = ClampTempo(v); if (r.lo > r.hi) r.lo = r.hi; }
// Ganzen Bereich um d verschieben; am Rand bleibt er unveraendert (Breite bleibt erhalten).
static inline void Shift(TempoRange& r, long d) {
    if (r.lo + d >= kTempoMin && r.hi + d <= kTempoMax) { r.lo += d; r.hi += d; }
}

static inline unsigned NextRandom(unsigned& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

// Haelt ein gleichverteiltes Tempo aus dem Bereich 5 bis 10 s. Zeiten in Ticks, tps = Ticks je Sekunde.
struct TempoRoller {
    long long changeAt = 0;
    long tempo = 0;
    long Update(long long now, long long tps, TempoRange r, bool force, unsigned& rng) {
        if (force || !tempo || now >= changeAt) {
            long span = r.hi > r.lo ? r.hi - r.lo + 1 : 1;
            tempo = r.lo + (long)(NextRandom(rng) % (unsigned)span);
            changeAt = now + tps * (5000 + (long long)(NextRandom(rng) % 5001u)) / 1000;
        }
        return tempo;
    }
};
