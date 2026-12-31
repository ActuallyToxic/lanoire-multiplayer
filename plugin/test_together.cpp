// Runs the real two-PC code on two made-up PCs.
#include "test_two.h"

static int game_wants;      // 1: the game's own following is on until 0.3 s after he is held, and sends him after you. 2: something sends him off once. 3: every frame
static DWORD held_since[2];
static void GameWalks(int c, float) {
    if (c) return;
    if (!held[c]) held_since[c] = t_now;
    bool follows = game_wants == 1 && t_now - held_since[c] < 300;
    if (game_wants == 1) *(BYTE*)(body[c][1] + 0x1005) = follows ? 3 : 0;
    if (!follows && game_wants < 2) return;
    if (game_wants == 2) game_wants = 0;
    who = c;
    memcpy(to[c], At(c, 0), 12);
    walking[c] = true;
    speed[c] = WALK;
    ratio[c] = 1;
    Going_(P(c, 1) + 0xE40, true);
}

static const float kPi = 3.14159265f;
static float worst_turn;
static struct { int frames, bad, legs, jerks; float me[3], they[3], face; bool any; } watched;
static void Head(float pace, float way) { Walk(0, pace * sinf(way), pace * cosf(way)); FaceTo(0, 0, way); }
static void Watch(int c) {
    if (!c) return;
    auto& w = watched;
    float *a = At(1, 1), *b = At(0, 0), step = Flat(a, w.me), theirs = Flat(b, w.they);
    static int steady;
    steady = w.any && fabsf(theirs - sqrtf(vel[0][0] * vel[0][0] + vel[0][1] * vel[0][1]) / 60) < 0.002f && theirs > 0.01f ? steady + 1 : 0;
    static float way[2];
    if (way[0] != vel[0][0] || way[1] != vel[0][1]) { way[0] = vel[0][0]; way[1] = vel[0][1]; steady = 0; }
    if (steady > 40) {
        w.frames++;
        w.bad += step < 0.4f * theirs || step > 2 * theirs;
        w.legs += sp[1] > 0.4f * theirs * 60;
    }
    if (w.any) w.jerks += fabsf(Turn(w.face, Facing(1, 1))) > 0.35f;
    memcpy(w.me, a, 12); memcpy(w.they, b, 12); w.face = Facing(1, 1); w.any = true;
}

int main(int, char** a) {
    srand(5);
    if (a[1]) stick_game = true;
    t_now = 0xFFFE0000;   // the clock wraps to 0 on the way
    Both(10);
    Check("both start walking together, and each holds its own partner", t[0].follow.partner == P(0, 1) && t[1].follow.partner == P(1, 1) && held[0] == P(0, 1) && held[1] == P(1, 1));
    Check("the name belongs to the partner on both PCs", t[0].body == P(0, 1) && t[1].body == P(1, 1));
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
    // Jumps and ladders, both ways, with 3 of 100 messages lost: 10 each.
    alignas(16) static BYTE system[0x180];
    for (int c = 0; c < 2; c++) {
        int before = t[!c].follow.jumps, put = places[!c], wrong = 0;
        float worst = 0;
        for (int i = 0; i < 10; i++) {
            float dir = i & 1 ? -1 : 1;                         // there and back: over 50 m apart they let go, and that is right
            Walk(c, 0, 2.8f * dir); Go(1.5f + i * 0.007f);
            float* p = At(c, 0), y = p[1], z = p[2];
            memset(system, 0, sizeof system);
            for (int k = 0; k < 4; k++) { float* f = (float*)(system + 0x30 * k); f[2] = k * dir; }   // metres from where they stand
            system[0x120] = 4; *(DWORD*)(system + 0x12C) = (DWORD)m_section;
            Set(c, 0, 0x165C, (DWORD)system); body[c][0][0x1A7C] = 1; Walk(c, 0, 0);
            for (int f = 1; f <= 72; f++) { float k = f / 72.0f; p[1] = y + 8 * k * (1 - k); p[2] = z + 3 * k * dir; Go(0.016f); }
            body[c][0][0x1A7C] = 0; Walk(c, 0, 2.8f * dir); Go(1); Walk(c, 0, 0); Go(1.5f);
            worst = fmaxf(worst, Off(!c)); wrong += fabsf(At(!c, 1)[1] - p[1]) > 0.1f;
        }
        printf("     PC %d jumped 10 fences: his partner on the other PC %d with him, at the end at most %.2f m off\n", c + 1, t[!c].follow.jumps - before, worst);
        Check("  every jump is made on the other PC, nobody is put anywhere", t[!c].follow.jumps - before == 10 && places[!c] == put && !wrong && worst < 0.7f && !m_wrong);
        before = t[!c].follow.climbs;
        for (int i = 0; i < 10; i++) {
            float *p = At(c, 0), *e = (float*)(m_ladder + 0x70), foot = p[1];
            BYTE* l = body[c][0] + 0x16D0;
            memcpy(e, p, 12);
            Set(c, 0, 0x18C, (DWORD)l); *(DWORD*)(l + 0x28) = (DWORD)m_ladder; *(DWORD*)(l + 0x20) = 0x13; *(float*)(l + 0x34) = 0; Go(0.4f);
            *(DWORD*)(l + 0x20) = UP;
            for (float up = 0; up < 5; up += 0.02f) { *(float*)(l + 0x34) = up; p[1] = foot + up; Go(0.016f); }
            *(DWORD*)(l + 0x20) = OFF_TOP; Go(0.4f); p[1] = foot + 5;
            Set(c, 0, 0x18C, P(c, 0) + 0x1A60); Walk(c, i & 1 ? -1 : 1, 0); Go(1); Walk(c, 0, 0); Go(1.5f);
            worst = fmaxf(worst, Off(!c)); wrong += fabsf(At(!c, 1)[1] - p[1]) > 0.1f;
        }
        printf("     and 10 ladders: %d with him, at the end at most %.2f m off\n", t[!c].follow.climbs - before, worst);
        Check("  every ladder is climbed on the other PC, nobody is put anywhere", t[!c].follow.climbs - before == 10 && places[!c] == put && !wrong && worst < 0.7f && !m_wrong && !m_changes);
    }
    look_lost[1] = true; Go(2); int early = again[1]; Go(4);
    Check("the guest's clothes are gone, as after a load: put on again after 3 seconds, one time", !early && again[1] == 1 && Says(1, "now it is put on again"));
    look_lost[1] = look_stuck = true; Go(60);
    Check("  it does not take: tried 10 times, then left alone", again[1] == 10);
    look_lost[1] = look_stuck = false; Go(62); look_lost[1] = true; Go(5);
    Check("  a minute right, then another load: put on again", again[1] == 11 && !look_lost[1]);
    One(0, KEY_END); Go(2);
    Check("host ends it: it lets go, closes, and says PASS", !t[0].role && !held[0] && Says(0, "RESULT: PASS"));
    Check("nobody has a name any more on the host's PC", !t[0].body);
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
    Check("300 m apart from the start: each partner is where the friend is", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    Check("and the guest has the look", dressed[1] == 1);
    At(1, 0)[0] = 25; Go(5);
    Check("they meet: they go on walking together", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    Walk(1, 5.9f, 0); Go(40);
    Check("one runs off to 260 m: the partner runs there too, not let go", held[0] == P(0, 1) && walking[0] && Off(0) < 5 && Flat(At(0, 1), At(0, 0)) > 240 && !Says(0, "moved along"));
    Go(30); int pl_ = places[0]; Go(60);
    printf("     %.0f m away, %.1f m off, moved %d times in a minute\n", Flat(At(0, 1), At(0, 0)), Off(0), places[0] - pl_);
    Check("780 m away: moved along with them, about once a second, no walking orders", held[0] == P(0, 1) && !walking[0] && Off(0) < 13 && places[0] - pl_ > 40 && places[0] - pl_ < 65 && Says(0, "moved along from here on"));
    Walk(1, 0, 0); Go(3); pl_ = places[0]; Go(20);
    Check("they stand still far away: the partner is left alone there", Off(0) < 3 && places[0] == pl_);
    more = [](int c, float) { if (!c && Flat(At(0, 1), At(0, 0)) > 300) At(0, 1)[1] -= 0.15f; }; pl_ = places[0]; Go(20);
    Check("no ground so far out: put back up again and again, said once", held[0] == P(0, 1) && places[0] - pl_ > 10 && fabsf(At(0, 1)[1] - 5) < 12 && Says(0, "no ground under the partner") && lines[0].find("no ground under") == lines[0].rfind("no ground under"));
    frozen[1] = true; pl_ = places[0]; Go(20); bool kept = places[0] - pl_ > 10 && held[0]; frozen[1] = false; Go(3); more = 0;
    Check("their game stands still meanwhile: he is kept up there", kept);
    At(1, 0)[0] = 200; Go(4); Walk(1, -1.7f, 0); Go(8); Walk(1, 0, 0); Go(3);
    Check("they come back to 190 m: the partner walks again", held[0] == P(0, 1) && Off(0) < 2 && Says(0, "the partner walks again") && fabsf(At(0, 1)[1] - 5) < 1);
    At(1, 0)[0] = 1500; Go(4); manager[0][5] = 0; Go(1); bool once = !Says(0, "from now on"); manager[0][5] = P(0, 1); Go(6); bool again_ = held[0] != 0; manager[0][5] = 0; Go(1); manager[0][5] = P(0, 1); Go(8);
    Check("the game takes him away twice when he is so far out: a limit from then on", once && again_ && !held[0] && Says(0, "from now on they are only moved up to") && Says(0, "too far away"));
    At(1, 0)[0] = 700; Go(6);
    Check("within that limit it goes on", held[0] == P(0, 1) && Off(0) < 3);

    Both(10); Set(0, 0, 0x18C, P(0, 0) + 0x1CC4); One(0, KEY_HANDS); Go(1); One(0, KEY_HANDS); Go(5);
    Check("you sit in a car when it starts: the partner is still taken, not left to run after you", held[0] == P(0, 1));

    Both(10); At(1, 0)[0] = 900; Go(4); One(0, KEY_HANDS); Go(1); One(0, KEY_HANDS); Go(5);
    Check("F9 off and on while they are 900 m apart: taken again, not left standing there", held[0] == P(0, 1) && Off(0) < 3);
    Both(10); Set(1, 0, 0x18C, P(1, 0) + 0x1CC4); Walk(1, 0, 3); Go(5);
    Check("friend gets in a car: the partner stands still", held[0] && !walking[0] && Says(0, "your friend is not on foot"));
    Go(20);
    Check("friend drives off in a car you cannot see: the partner goes with it, not back to you", held[0] == P(0, 1) && Off(0) < 32 && !walking[0]);
    Both(10); manager[0][5] = 0; Go(1);
    Check("partner gone, as in a load: let go, not touched", !held[0] && t[0].role);
    Check("  and no name on somebody who is gone", !t[0].body);
    manager[0][5] = P(0, 2); Go(5);
    Check("another partner after it: goes on with that one", held[0] == P(0, 2));
    Both(10); manager[0][5] = 0; Go(1); manager[0][4] = 0xDEAD0000; Go(5);
    Check("your own person is gone too, as in a load: nothing is read from them", !held[0] && t[0].role && Says(0, "no player"));
    manager[0][4] = P(0, 0); manager[0][5] = P(0, 1); Go(5);
    Check("both are back after the load: it goes on", held[0] == P(0, 1));
    Both(10); manager[1][5] = P(1, 2); Go(12);
    Check("guest gets another partner: old look back, then swapped again", undressed[1] == 1 && dressed[1] == 2);

    for (int k = 0; k < 2; k++) {
        Both(10); own_mind = true; legs_halt = k; watched = {}; seen = Watch;
        int before = 0, straight = 0;
        for (int i = 0; i < 6; i++) {
            Head(1.7f, i & 1 ? kPi : 0); Go(2); before = gos[1]; Go(6); straight = gos[1] - before > straight ? gos[1] - before : straight;
            Head(5.9f, i & 1 ? -kPi / 2 : kPi / 2); Go(8);
        }
        Walk(0, 0, 0); Go(3); seen = 0;
        auto& f = t[1].follow;
        printf("     %s: %d of %d frames he stood still or shot ahead while they went on, his legs went %.0f%% of the time, %d orders in 6 s straight on, %.2f m off walking, %.2f running\n",
               k ? "steps that are lost whenever he is moved" : "normal legs", watched.bad, watched.frames, 100.0 * watched.legs / watched.frames, straight, f.off[1].sum / f.off[1].n, f.off[2].sum / f.off[2].n);
        Check("he glides along with them: no stopping and catching up", watched.frames > 5000 && watched.bad * 100 < watched.frames && Off(1) < 0.1f);
        Check("  his legs walk nearly all the time, also after a turn", watched.legs * 100 > 88 * watched.frames);
        Check("  straight on he is not told again and again", straight <= 6 && straight > 0);
        Check("  and he is where they are", f.off[1].sum / f.off[1].n < 0.15 && f.off[2].sum / f.off[2].n < 0.2);
    }
    Both(10); own_mind = true; Head(1.7f, 0); Go(3); Walk(0, 0, 0); Go(1); FaceTo(0, 0, 1.9f); Go(3);
    watched = {}; seen = Watch; Go(30); seen = 0;
    printf("     they stand and look another way than he came: he jerks %d times in 30 s, %.0f degrees off\n", watched.jerks, fabsf(Turn(Facing(1, 1), 1.9f)) * 180 / kPi);
    Check("he stands and looks where they look, without a twitch", !watched.jerks && fabsf(Turn(Facing(1, 1), 1.9f)) < 0.2f);
    for (int i = 0; i < 8; i++) { FaceTo(0, 0, i * 0.8f); Go(4); worst_turn = fmaxf(worst_turn, fabsf(Turn(Facing(1, 1), i * 0.8f))); }
    Check("they turn on the spot, eight times: so does he, within 4 seconds", worst_turn < 0.25f && !m_wrong);
    Both(10); for (int c = 0; c < 2; c++) for (int i = 0; i < 2; i++) { Set(c, i, 0x9DC, 0x42C80000); Set(c, i, 0x9E0, 0x42C80000); Set(c, i, 0x1A64, 7); }
    Set(0, 0, 0x9E0, 0); Go(3); bool lies = Down(P(1, 1)) && !Down(P(0, 1)); Go(6); lies &= Down(P(1, 1)); frozen[0] = true; Go(8); lies &= Down(P(1, 1)); frozen[0] = false;
    Set(0, 0, 0x9E0, 0x42C80000); At(0, 0)[0] += 40; Go(6);
    Check("the host dies: the guest sees him lie there until he lives again, somewhere else", lies && !Down(P(1, 1)) && Off(1) < 1 && t[1].follow.deaths == 1 && held[1] == P(1, 1) && !m_wrong);

    more = GameWalks; game_wants = 1; Both(10); Go(2);
    Check("the game sent him after you before it let go of him, your friend stands still: he does not walk on the spot", held[0] == P(0, 1) && !walking[0] && Off(0) < 0.5f && Says(0, "stopped again"));
    game_wants = 0; int st = stops[0]; Go(20);
    Check("he stands and nothing sends him anywhere: he is left alone", stops[0] == st && !walking[0]);
    game_wants = 2; Go(0.7f);
    Check("something else sends him off while your friend stands: stopped within the second, once", !walking[0] && stops[0] == st + 1);
    Set(1, 0, 0x18C, P(1, 0) + 0x19B0); Go(1); st = stops[0]; game_wants = 2; Go(0.7f);
    Check("the same while your friend reads the notebook", !walking[0] && stops[0] == st + 1);
    st = stops[0]; game_wants = 3; Go(10);
    Check("sent off every frame: stopped again, but not more than 4 times a second", stops[0] - st > 15 && stops[0] - st <= 40);
    Set(1, 0, 0x18C, P(1, 0) + 0x1A60); game_wants = 0; Go(2); Walk(1, 0, 1.7f); Go(5);
    Check("your friend walks on: so does he", walking[0] && Off(0) < 1);
    Walk(1, 0, 0); Go(2); st = t[0].follow.walked_on; who = 0; t[0].follow.Numbers();
    Check("he stands again, and the log says how often it was needed", !walking[0] && st > 15 && Says(0, "he walked although he should stand"));
    game_wants = 0; Both(10); Set(1, 0, 0x18C, P(1, 0) + 0x1CC4); Go(3); st = stops[0]; game_wants = 2; Go(0.7f);
    Check("the same while your friend sits in a car", !walking[0] && stops[0] == st + 1);
    game_wants = 0; Both(10); Go(2); Set(0, 1, 0x18C, P(0, 1) + 0x1860); Set(0, 1, 0x1870, 0); game_wants = 2; stopped_wrong = 0; Go(3);
    Check("he fell and still has a way to go: not touched while he lies there", !stopped_wrong && Down(P(0, 1)));
    Go(5);
    Check("  back on his feet: stopped", !Down(P(0, 1)) && !walking[0] && !stopped_wrong);
    more = 0;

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
    for (int i = 0; i < 2000; i++) { std::string r(i % 2 ? kBodySize : rand() % 1200 + 1, 0); for (char& c : r) c = (char)rand(); if (i % 2) { BYTE b[kBodySize]; Body x = {1, 1, {0, 0, 0}, {0, 1}, 0}; Pack(x, b); memcpy(&r[0], b, 8); } box[0].push_back({t_now, B, r}); }
    Go(3); printf("     right after the rubbish: held %d, not understood %lu, %.1f m from you\n", held[0] != 0, t[0].hello.bad, Flat(At(0, 1), At(0, 0))); Go(8);
    Check("2000 rubbish messages: thrown away, and it goes on", held[0] && t[0].hello.bad > 900 && Flat(At(0, 1), At(0, 0)) < 50);
    // By their stick: the same start, turns and stop on both PCs, so nothing is left to push.
    {
        stick_game = true;
        World(10); pad[0] = pad[1] = STAND; Begin(0, HOST); Begin(1, GUEST); Go(6);
        static const struct { int pace; float way, time; } k[] = {{RUN, 0, 3}, {RUN, 1.57f, 3}, {STAND, 1.57f, 1.5f}, {WALK, 1.57f, 3}, {WALK, 3.1f, 3}, {STAND, 3.1f, 1}, {JOG, -1.57f, 3}, {RUN, -1.57f, 2},
                                                                  {RUN, -2.6f, 1}, {RUN, 2.8f, 1}, {RUN, 1.9f, 2}, {STAND, 1.9f, 2}, {RUN, -1.2f, 0.4f}, {STAND, -1.2f, 1}, {SPRINT, -1.2f, 3}, {STAND, -1.2f, 2}};
        auto& f = t[1].follow;
        double slid = f.pushed, looked = f.turned, turns = f.turns;
        for (int n = 0; n < 4; n++) for (auto& s : k) { Push(0, s.pace, s.way); Go(s.time); }
        slid = f.pushed - slid; looked = (f.turned - looked) / (f.turns - turns) * 180 / kPi;
        for (int i = 0; i < 4; i++) printf("     part %d: his own legs %.0f%% of %.0f m\n", i, f.steps[i].they ? 100 * f.steps[i].own / f.steps[i].they : 0, f.steps[i].they);
        printf("     pushed %.1f of %.0f m, looks %.1f degrees off, trim %.2f %.2f %.2f, %.2f m off\n", slid, f.went, looked, f.trim[0], f.trim[1], f.trim[2], Off(1));
        Check("by their stick his own legs do nearly all of the way", f.Way() > 200 && f.Own() > 0.92 * f.Way() && f.Own() < 1.08 * f.Way() && !f.steps[3].they);
        Check("  also while he sets off", f.steps[0].own > 0.8 * f.steps[0].they && f.steps[0].own < 1.2 * f.steps[0].they);
        Check("  he is hardly pushed, and looks where they look", slid < 0.12 * f.went && looked < 8);
        Check("  and stands where they stand", Off(1) < 0.05f && !f.no_stick && !f.orders);
        worst_turn = 0;
        for (int i = 0; i < 8; i++) { FaceTo(0, 0, i * 0.8f); Go(1.5f); worst_turn = fmaxf(worst_turn, fabsf(Turn(Facing(1, 1), i * 0.8f))); }
        Check("  they turn on the spot, eight times: so does he, within a second and a half", worst_turn < 0.1f && !m_faces);
        Push(1, RUN, 1.57f); Go(3); Push(1, STAND, 0); Go(1);
        Check("  on the other PC too", t[0].follow.Own() > 0.85 * t[0].follow.Way() && Off(0) < 0.05f);
        Going_(P(1, 1) + 0xE40, true); walking[1] = true; memcpy(to[1], At(1, 0), 12); speed[1] = WALK; who = 1;
        Push(0, WALK, 0); Go(4);
        Check("  the game's own order to walk is stopped, and he goes on by the stick", !walking[1] && !f.no_stick && GaitNow(P(1, 1)) == WALK && Off(1) < 0.7f);
        One(1, KEY_HANDS); Go(1);
        Check("  let go: nothing of ours is left in him", *(DWORD*)(body[1][1] + 0xB78) == (DWORD)(free_table + 1));
        One(1, KEY_HANDS); Go(6);
        Check("  and taken again", *(DWORD*)(body[1][1] + 0xB78) != (DWORD)(free_table + 1) && f.partner == P(1, 1));
        World(10); pad[0] = pad[1] = STAND; Begin(0, HOST); Begin(1, GUEST); Go(6);
        slow_legs = 0.85f;
        for (int n = 0; n < 2; n++) for (auto& s : k) { Push(0, s.pace, s.way); Go(s.time); }
        printf("     slower legs: he does %.0f%%, trim %.2f %.2f %.2f\n", 100 * f.Own() / f.Way(), f.trim[0], f.trim[1], f.trim[2]);
        Check("legs that are slower than theirs: they are made faster", f.Own() > 0.92 * f.Way() && f.trim[RUN] > 1.1f && !f.no_stick);
        World(10); pad[0] = pad[1] = STAND; Begin(0, HOST); Begin(1, GUEST); Go(6);
        dead_stick = true;
        Push(0, RUN, 0); Go(9);
        Check("a stick that does nothing: the log says so and he gets orders", Says(1, "their stick does not move him") && f.no_stick && f.orders && f.steps[3].they > 5);
        World(10); Begin(0, HOST); Begin(1, GUEST); Go(6);
        Walk(0, 0, 5.9f); Go(4); Walk(0, 0, 0); Go(2);
        Check("without their stick the pace comes from their speed", f.guessed && !f.no_stick && f.Own() > 0.7 * f.Way() && Off(1) < 0.05f);
        World(10); pad[0] = pad[1] = STAND; Begin(0, HOST); Begin(1, GUEST); Go(6);
        Push(0, STAND, 0);
        for (int i = 0; i < 5; i++) { Walk(0, 0, i % 2 ? -5.9f : 5.9f); Go(3); Walk(0, 0, 0); Go(2); }
        Check("they move although their stick says no: after three times only their speed counts", f.odd == 3 && f.Own() > 0.6 * f.Way() && !f.no_stick);
        stick_game = false;
    }
    printf("%d failed\n", bad);
    return bad;
}
