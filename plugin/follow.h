// Puts the partner where the messages say the other player is, every frame, and lets him make the same jumps and climbs.
// The F2 mirror and the two-PC plugin both use it.
#pragma once
#include "mirror.h"
#include "place.h"
#include "walk.h"

bool Following(DWORD partner);                       // is the game's own "follow you" behaviour still on?
bool GettingOut(DWORD person);
Body BodyOf(DWORD player, DWORD count, DWORD now);   // what to send about this player
inline bool Lies(BYTE state) { return state == FALLEN || state == DEAD; }
void PutOn(const Game& g, DWORD player, DWORD partner, const float* spot);   // a spot the other player walked over

// For the F7 copy of a walk. Tries one cure after another when they should walk but do not move. Call Run 5 times a second.
struct Cure {
    int stage, put;        // the last cure tried; how often they had to be put on the path
    float from[3];
    Stuck stuck;
    void Run(const Game& g, const Legs& l, DWORD player, DWORD partner, const float* at, const float* want, DWORD now);
};

struct Follow {
    Game game;
    Legs legs;
    const char* who;       // "you are" or "your friend is", for the log
    DWORD say;             // milliseconds between lines in the log
    DWORD partner;         // who is being steered, 0: nobody
    Mirror mirror;         // give it every message, also while nobody is steered
    Doing doing;           // their jumps and climbs
    struct { double sum; int n; float worst; } off[3];   // the other player standing, walking, running
    int jumps, own, carried;           // jumps made with them, made without being told, and jumps he could not make: he waits and is put on the other side
    int climbs, unclimbed;             // ladders climbed with them, and those he could not get on
    int knocked;                       // times he was knocked down or fell while they stood
    double jump_off, climb_off;        // how far off he was during those, added up
    int falls, deaths, raised;         // times he fell with them, times they died, times he had to be put on his feet
    double turned; int turns;          // how far his face was turned away from theirs, added up
    struct { double own, they; } steps[4];
    double Own() const { return steps[0].own + steps[1].own + steps[2].own + steps[3].own; }
    double Way() const { return steps[0].they + steps[1].they + steps[2].they + steps[3].they; }
    bool no_stick;
    float trim[3];
    int sprints, guessed, odd, aside;
    int asked, by_hand;
    int acts;                          // small scenes that were stopped because they walked on
    int walked_on;
    int orders, begins, failed, far_;  // failed: orders the game found no way for. far_: too far off, so put there in one go
    bool distant;                      // they are so far away that he cannot walk there: he is moved along, once a second
    float reach, gone_far;             // how far away he may be moved; the furthest he was
    int bare, moved;                   // times there was no ground under him there; times he was moved along
    void Vanished(DWORD now);          // call it when the game took him away
    double pushed, went;               // metres he was moved by us, and metres they went
    void Clear(const Game& g, const Legs& l, const char* who, DWORD say);
    void Begin(DWORD partner, DWORD now);
    bool TakeTrick(const BYTE* data, int size);        // false: not a message about a jump or a climb
    const char* Step(DWORD player, DWORD now);       // once a frame. 0: fine, else why it has to end. Then call End
    void End(bool touch);                            // touch false: the partner is gone, so only let go
    void Numbers();
private:
    DWORD t0, tick, frame, said, moved_at, lost_at;
    float moved_to[3];
    bool Far(DWORD player, const float* at, DWORD now);
    int was, off_foot;
    bool jumping, told, endless, quiet, on_ladder;     // told: we started this jump. endless: it did not end in 4 seconds, so he is moved again
    int tries; DWORD tried_at;         // how often he tried to get on for this climb of theirs, and when last
    bool behind; Trick over; float stand[3];   // behind: they jumped over something and he could not. over: that jump. stand: where he waits
    bool Behind(DWORD player, const float* want, DWORD t);   // true: he waits in front of it, move him no other way
    DWORD jump_at, climb_at, climb_seen, fell;       // fell: since when he is down, 0: he is not
    BYTE climb_n;
    DWORD knock_at;
    bool with, limp, dead;             // dead: this fall of theirs is already counted as a death
    DWORD fall_step; int fall_lines;
    bool have_spot, same_fall;
    float pace, going[2], spot[3];
    int gait;
    bool by_stick, led;
    DWORD gait_at, drift_at, aside_at, path_at, fails;
    bool drifts, strays;
    struct { float own, they; } lately;
    bool ByStick(BYTE state, bool lost, DWORD t, DWORD now);
    const char* Frame(DWORD player, DWORD ms, DWORD now);
    float put[3], lag[3];
    DWORD glide_at;
    struct { float to[3], way[2], ratio; DWORD at; } sent;
    float asked_face[2]; DWORD asked_at, off_since;
    void Face(BYTE state, DWORD ms, DWORD now, bool often);
    void Legwork(DWORD ms);
    float face[2];
    bool Lying(const float* want, BYTE state, bool lost, DWORD player, DWORD ms, DWORD now);
    Doing::Step step;      // the last thing they did on the ladder
    float worst, climb_from, last[3];
    bool have_last;
    bool getting, hold;    // getting: they are getting on a ladder. hold: he waits meanwhile where they stood
    BYTE ledge_n;
    float ledge[3];        // where they stood when they began to get on: there is ground there
    Ahead look;
    bool Ladder(DWORD player, DWORD t, DWORD st, const float* want, bool lost, DWORD ms, DWORD now);   // true: busy with it, move him no other way
    bool Jump(DWORD t, DWORD st, const float* want, DWORD now);
    void Force(DWORD player, const float* want, BYTE state, DWORD ms, DWORD now);
    void Walk(DWORD player, const float* want, BYTE state, bool lost, DWORD t, DWORD now);
    void Stop(DWORD now);
    DWORD stopped;
};
