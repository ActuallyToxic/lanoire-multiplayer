// Runs the real two-PC code on two made-up PCs.
#include "test_two.h"

int main() {
    srand(5);
    t_now = 0xFFFE0000;   // the clock wraps to 0 on the way
    Both(10);
    Check("both start walking together, and each holds its own partner", t[0].follow.partner == P(0, 1) && t[1].follow.partner == P(1, 1) && held[0] == P(0, 1) && held[1] == P(1, 1));
    Check("only the guest gets the partner's look", !dressed[0] && dressed[1] == 1 && t[1].disguise.On());
    // Ten minutes: both walk, run, stop and turn, not at the same time.
    for (int i = 0; i < 10; i++) {
        Walk(0, 0, 1.7f); Go(8); Walk(1, 0, 1.7f); Go(12); Walk(0, 0, 0); Go(4); Walk(1, 1.7f, 0); Go(8);
        Walk(0, 0, -6.2f); Walk(1, 0, 0); Go(4); Walk(0, 0, -1.15f); Go(8); Walk(0, 0, 0); Walk(1, -1.7f, 0); Go(8); Walk(1, 0, -5.44f); Go(5); Walk(1, 0, 0); Go(4);
    }
    for (int c = 0; c < 2; c++) {
        auto& o = t[c].follow.off;
        printf("     PC %d: walking %.2f m off, running %.2f, standing %.2f, %d put on the path, %lu lost of %lu\n", c + 1, o[1].sum / o[1].n, o[2].n ? o[2].sum / o[2].n : 0,
               o[0].sum / o[0].n, places[c], t[c].follow.mirror.lost, t[c].follow.mirror.got);
        Check("  walking under 1.5 m, running under 3 m", o[1].n > 500 && o[2].n > 50 && o[1].sum / o[1].n < 1.5 && o[2].sum / o[2].n < 3);
        Check("  each partner stands where the friend really is", Off(c) < 1.5f);
    }
    One(0, KEY_END); Go(2);
    Check("host ends it: it lets go, closes, and says PASS", !t[0].role && !held[0] && Says(0, "RESULT: PASS"));
    Check("guest: told so, partner let go, own look back, still waiting", t[1].role && !held[1] && undressed[1] == 1 && Says(1, "Your friend ended it"));
    Begin(0, HOST); Go(8);
    Check("host starts again: both go on, the look too", held[0] && held[1] && dressed[1] == 2);
    One(1, KEY_END); One(0, KEY_END); Go(2);
    Check("both end it: everything is put back", !t[0].role && !t[1].role && !held[0] && !held[1] && undressed[1] == 2 && !walking[0] && !walking[1]);
    Check("no Steam ID in the log", !Says(0, "7656") && !Says(1, "7656"));

    Both(10); frozen[1] = true; front[1] = false; Walk(0, 0, 1.7f); int pl = places[0]; Go(20);
    Check("friend alt-tabs and their game stops: the partner stands still", held[0] == P(0, 1) && !walking[0] && places[0] == pl && Says(0, "stands still"));
    Walk(0, 0, 0); frozen[1] = false; front[1] = true; Go(10);
    Check("friend is back: both go on by themselves", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    Check("their log says how long it stood still, and that it was alt-tab", Says(1, "This game stood still for 20.0 s. 20.0 s of that"));
    One(0, KEY_END); One(1, KEY_END); Go(1);
    Check("such a run does not pass on either PC", Says(0, "RESULT: NOT PASSED, your friend was silent") && Says(1, "RESULT: NOT PASSED, this game stood still"));

    Both(10); t[0].follow.off[1] = {30, 10, 4}; One(0, KEY_END); Go(1);
    Check("a short run is not finished, however far off they were", Says(0, "RESULT: NOT FINISHED"));
    Both(10); t[0].follow.off[1] = {900, 300, 4}; One(0, KEY_END); Go(1);
    Check("a minute of walking too far off is not passed", Says(0, "RESULT: NOT PASSED, 3.00 m off"));

    Both(300);
    Check("300 m apart: nobody is held, the log says how far", !held[0] && !held[1] && Says(0, "too far away") && Says(0, "300 m apart"));
    Check("but the guest already has the look", dressed[1] == 1);
    At(1, 0)[0] = At(1, 1)[0] = 25; Go(5);
    Check("they meet: it starts by itself", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    At(1, 0)[0] = At(1, 1)[0] = 90; Go(1);
    Check("one goes over 50 m away: let go, nobody is put anywhere far", !held[0] && !held[1] && Flat(At(0, 1), At(0, 0)) < 50);

    Both(10); Set(1, 0, 0x18C, P(1, 0) + 0x1CC4); Walk(1, 0, 3); Go(5);
    Check("friend gets in a car: the partner stands still", held[0] && !walking[0] && Says(0, "your friend is not on foot"));
    Go(20);
    Check("friend drives off: the partner is let go", !held[0]);
    Both(10); manager[0][5] = 0; Go(1);
    Check("partner gone, as in a load: let go, not touched", !held[0] && t[0].role);
    manager[0][5] = P(0, 2); Go(5);
    Check("another partner after it: goes on with that one", held[0] == P(0, 2));
    Both(10); manager[0][5] = 0; Go(1); manager[0][4] = 0xDEAD0000; Go(5);
    Check("your own person is gone too, as in a load: nothing is read from them", !held[0] && t[0].role && Says(0, "no player"));
    manager[0][4] = P(0, 0); manager[0][5] = P(0, 1); Go(5);
    Check("both are back after the load: it goes on", held[0] == P(0, 1));
    Both(10); manager[1][5] = P(1, 2); Go(12);
    Check("guest gets another partner: old look back, then swapped again", undressed[1] == 1 && dressed[1] == 2);

    Both(10); One(0, KEY_HANDS); Go(3);
    Check("F9 lets go and stays off", !held[0] && held[1]);
    One(0, KEY_HANDS); Go(5);
    Check("F9 again goes on", held[0]);
    One(1, KEY_LOOKS); Go(1); bool off = undressed[1] == 1; One(1, KEY_LOOKS); Go(1);
    Check("F5 gives the guest their own look back, F5 again swaps", off && dressed[1] == 2);

    World(10); Begin(0, HOST); Begin(1, HOST); Go(6);
    Check("both pressed F3: nothing starts, and both are told", !held[0] && !held[1] && !dressed[0] && !dressed[1] && Says(0, "both pressed F3") && Says(1, "both pressed F3"));
    World(10); no_dress = "their bodies are not the same kind"; Begin(0, HOST); Begin(1, GUEST); Go(60);
    size_t n = 0, at = 0; while ((at = lines[1].find("Looks not swapped", at)) != std::string::npos) { n++; at++; }
    Check("the look cannot be swapped: said once, walking still works", n == 1 && held[1]);
    World(10); Begin(0, HOST); Go(5); One(0, KEY_END); Go(2);
    Check("no friend: ends cleanly", !t[0].role && Says(0, "never seen"));

    Both(10); Go(120); n = lines[0].size();
    printf("     the log grows by about %u KB in 10 minutes\n", (unsigned)(n * 5 / 1024));
    for (int i = 0; i < 2000; i++) { std::string r(i % 2 ? 36 : rand() % 1200 + 1, 0); for (char& c : r) c = (char)rand(); if (i % 2) { BYTE b[36]; Body x = {1, 1, {0, 0, 0}, {0, 1}, 0}; Pack(x, b); memcpy(&r[0], b, 8); } box[0].push_back({t_now, B, r}); }
    Go(3); printf("     right after the rubbish: held %d, not understood %lu, %.1f m from you\n", held[0] != 0, t[0].hello.bad, Flat(At(0, 1), At(0, 0))); Go(8);
    Check("2000 rubbish messages: thrown away, and it goes on", held[0] && t[0].hello.bad > 900 && Flat(At(0, 1), At(0, 0)) < 50);
    printf("%d failed\n", bad);
    return bad;
}
