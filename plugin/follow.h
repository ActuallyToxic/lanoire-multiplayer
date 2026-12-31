// Makes the partner walk where the messages say the other player is. The F2 mirror and the two-PC plugin both use it.
#pragma once
#include "mirror.h"
#include "place.h"
#include "walk.h"

bool Following(DWORD partner);                       // is the game's own "follow you" behaviour still on?
Body BodyOf(DWORD player, DWORD count, DWORD now);   // what to send about this player
void PutOn(const Game& g, DWORD player, DWORD partner, const float* spot);   // a spot the other player walked over

// Tries one cure after another when they should walk but do not move. Call Run 5 times a second.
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
    struct { double sum; int n; float worst; } off[3];   // the other player standing, walking, running
    int jumps, climbs;     // by the partner, after the other player
    int crossed, helped, turned;   // fences the other player jumped: the partner got over alone, was put over, or they jumped back before he was
    int orders, begins, failed, slow;   // failed, slow: orders the game found no way for, or was still working on at the next one
    DWORD far_;
    int sunk;              // how often the partner stayed up while the other player sank into the ground
    float fastest;
    bool distant;
    float reach, gone_far;
    int bare, moved;
    void Vanished(DWORD now);
    struct { int n, quick; double after, off; } starts;   // runs: how many, how many got up to speed within 3 s, after how long, worst distance
    Cure cure;

    void Clear(const Game& g, const Legs& l, const char* who, DWORD say);
    void Begin(DWORD partner, DWORD now);
    const char* Step(DWORD player, DWORD now);       // once a frame. 0: fine, else why it has to end. Then call End
    void End(bool touch);                            // touch false: the partner is gone, so only let go
    void Numbers();
private:
    DWORD t0, tick, said, spoke;
    DWORD moved_at, lost_at;
    float moved_to[3];
    bool Far(DWORD player, const float* at, DWORD now);
    int was, off_foot;
    Hop hop;
    bool climbing;
    bool crossing, again, roomy;       // on the way over a fence; asked a second time; just over one, so further behind than usual
    DWORD cross_at, cross_ms, roomy_at, hops;
    int cross_jumps;
    bool Cross(DWORD player, const float* at, float d, float fast, DWORD now);   // true: busy with a fence, give no other orders
    DWORD climb_at;
    float climb_from;
    int no_way;                        // orders in a row without a way, while the other player is lower
    float low;                         // how low they were, and since when they are about there
    DWORD low_at;
    bool waiting;
    float before[3], sent[3];
    Ahead look;
    DWORD run_at, run_quick;
    float run_off;
    bool running, timing;              // timing: in the first 3 seconds of a run
    bool have, quiet;
    void RunStart(float fast, float going, float d, DWORD now);
};
