#include "hello.h"
#include <string.h>

static const BYTE kHead[6] = {'L', 'N', 'M', 'P', 1, 4};   // mark, version, kind 4 = hello. Then role and front
void PackHi(const Hi& h, BYTE* out) { memcpy(out, kHead, 6); out[6] = (BYTE)h.role; out[7] = (BYTE)h.front; memcpy(out + 8, &h, 20); }
bool UnpackHi(const BYTE* in, int size, Hi* h) {
    if (size != kHiSize || memcmp(in, kHead, 6) || in[6] > 2 || in[7] > 2) return false;
    memcpy(h, in + 8, 20);
    h->role = in[6];
    h->front = in[7];
    return true;
}

void Hello::Start(const Link& l, DWORD now, LogFn to) {
    memset(this, 0, sizeof *this);
    link = l;
    log = to;
    on = true;
    run = now | 1;
    began = said = frame = now;
    sent = now - 1000;
    asked = now;
    every = 50;
    log("Saying hello. Waiting for your friend");
}
void Hello::Fresh(const Hi& h, DWORD now) {
    their_run = h.run;
    first = last = h.count;
    since = newest = now;
    got = again = silence = trips = slow = worst = ping = 0;
    best = 0xFFFFFFFF;
    trip_sum = 0;
}
double Hello::Lost() const {
    DWORD should = last - first + 1;
    return heard && should > got ? 100.0 * (should - got) / should : 0;
}
void Hello::Numbers(DWORD now) {
    if (!heard) { log("  nothing heard from your friend yet, after %lu s", (now - began) / 1000); return; }
    log("  %lu s since the first message: %lu came, %.2f%% lost, longest silence %.1f s", (newest - since) / 1000, got, Lost(), silence / 1000.0);
    if (trips) log("  there and back: average %.0f ms, best %lu, worst %lu. One way is about half", trip_sum / trips, best, worst);
    if (slow) log("  %lu more took a second or longer, because one of the games stood still", slow);
    if (bad || restarts || link.strangers) log("  not understood %lu, friend restarted %lu times, from strangers %lu", bad, restarts, link.strangers);
    if (frame_gap > 500) log("  the longest time this game itself did not run our code: %.1f s", frame_gap / 1000.0);
}
void Hello::Frame(DWORD now) {
    if (!on) return;
    if (now - frame > frame_gap) frame_gap = now - frame;
    frame = now;
    BYTE b[1200];
    for (int size; (size = Receive(&link, b, sizeof b)) > 0;) {
        Hi h;
        if (!UnpackHi(b, size, &h)) { bad += !(other && other(me, b, size, now)); continue; }
        if (!heard) { heard = true; Fresh(h, now); log("Your friend is there"); }
        else if (h.run != their_run) { restarts++; log("Your friend started again, so the count starts again"); if (!plain) Numbers(now); Fresh(h, now); }
        int ahead = (int)(h.count - last);
        if (ahead < 0 && (int)(h.count - first) < 0) continue;   // from before the first one that counted
        got++;
        if (ahead <= 0) { if (got > 1) again++; }
        else last = h.count;
        if (now - newest > silence) silence = now - newest;
        newest = now;
        if (ahead >= 0) { newest_clock = h.clock; their_role = h.role; their_front = h.front; }
        DWORD trip = now - h.echo - h.held;
        if (h.echo && trip >= 1000 && trip < 600000) slow++;
        else if (h.echo && trip < 1000) {
            trips++;
            ping = ping ? (ping * 3 + trip + 2) / 4 : trip ? trip : 1;
            trip_sum += trip;
            if (trip < best) best = trip;
            if (trip > worst) worst = trip;
        }
    }
    // Until the connection is up one message a second is enough to open it, and Steam keeps it for us.
    if (now - sent >= (open ? every : 1000)) {
        sent = now;
        Hi h = {run, ++count, now, heard ? newest_clock : 0, heard ? now - newest : 0, role, front};
        PackHi(h, b);
        Send(link, b, kHiSize, !open);
    }
    if (now - asked >= 500) {
        asked = now;
        LinkState s = StateOf(link);
        if (s.open != open) log(s.open ? "Steam says: connected%s" : "Steam says: the connection is gone%s", s.open ? s.relay ? ", through Valve's servers" : ", directly" : "");
        if (s.error != error && s.error) log("Steam says: %s", ErrorName(s.error));
        open = s.open;
        error = s.error;
    }
    if (!plain && now - said >= 30000) { said = now; Numbers(now); }
}
void Hello::Stop(DWORD now) {
    if (!on) return;
    on = false;
    Close(link);
    if (plain) return;
    log("Hello ended");
    if (heard && now - newest > silence) silence = now - newest;
    Numbers(now);
    DWORD time = heard ? newest - since : 0;
    if (!heard) log("RESULT: NOT PASSED, your friend was never heard");
    else if (time < 295000) log("RESULT: NOT FINISHED, it needs 5 minutes and had %lu s", time / 1000);
    else if (Lost() >= 2 || !trips) log("RESULT: NOT PASSED, %.2f%% lost, the mark is under 2%%", Lost());
    else if (silence > 2000) log("RESULT: NOT PASSED, nothing came for %.1f s. Keep both games in front", silence / 1000.0);
    else log("RESULT: PASS on this PC. The other PC has its own log");
}
