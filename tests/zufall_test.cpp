// Konsolentest der Zufallstempo-Logik (keine Maus, keine Klicks).
#include <cstdio>
#include "../src/zufall.h"
static int fails;
#define CHECK(c) do { if (!(c)) { ++fails; printf("FEHLER Zeile %d: %s\n", __LINE__, #c); } } while (0)

int main() {
    TempoRange r{5, 12};
    SetLo(r, 20); CHECK(r.lo == 20 && r.hi == 20);      // Min schiebt Max mit
    SetHi(r, 3);  CHECK(r.lo == 3 && r.hi == 3);        // Max schiebt Min mit
    SetLo(r, -5); CHECK(r.lo == 1);
    SetHi(r, 99); CHECK(r.hi == 30);
    r = {5, 12}; Shift(r, 1);  CHECK(r.lo == 6 && r.hi == 13);
    r = {1, 8};  Shift(r, -1); CHECK(r.lo == 1 && r.hi == 8);     // Breite bleibt am Rand
    r = {25, 30}; Shift(r, 1); CHECK(r.lo == 25 && r.hi == 30);

    const long long f = 1000;                            // 1 Tick = 1 ms
    unsigned rng = 12345;
    TempoRoller t;
    r = {5, 12};
    long long now = 0;
    bool seen[31] = {};
    for (int i = 0; i < 2000; ++i) {
        int v = t.Update(now, f, r, false, rng);
        CHECK(v >= 5 && v <= 12);
        seen[v] = true;
        long long hold = t.changeAt - now;
        CHECK(hold >= 5000 && hold <= 10000);
        CHECK(t.Update(t.changeAt - 1, f, r, false, rng) == v);   // gehalten
        now = t.changeAt;
    }
    for (int v = 5; v <= 12; ++v) CHECK(seen[v]);
    r = {20, 22};
    int v = t.Update(now - 4000, f, r, true, rng);       // erzwungen: sofort neu
    CHECK(v >= 20 && v <= 22);
    r = {7, 7}; CHECK(t.Update(now, f, r, true, rng) == 7);

    printf(fails ? "%d Fehler\n" : "OK\n", fails);
    return fails != 0;
}
