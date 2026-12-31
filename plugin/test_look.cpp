// Tests look.cpp with made-up people and stand-ins for the game's two functions.
#include "look.h"
#include "place.h"
#include <stdio.h>
#include <string.h>

static int g_failed;
static void Check(const char* what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); g_failed += !ok; }

static DWORD person[2][0x800], actor[2][0x200], head[2][0x60], outfit[2][0x20], hat[2][0x20], part[4], table[64], manager[4], links_ptr;
static Looks g;
static DWORD D(void* p) { return (DWORD)p; }
static WORD& Slot(DWORD at) { return *(WORD*)at; }
extern "C" { DWORD l_calls, l_refresh, l_hat[2]; void FakeLink(); }

// The same register rules as the real one: edi link, edx object. Spoils eax, ecx, edx.
extern "C" void __cdecl DoLink(WORD* slot, DWORD object) {
    l_calls++;
    if (*slot != 0xFFFF) table[*slot * 2]--;
    *slot = 0xFFFF;
    for (WORD i = 0; object && i < 32; i++)
        if (table[i * 2 + 1] == object) { *slot = i; table[i * 2]++; }
}
__asm__(".intel_syntax noprefix\n.globl _FakeLink\n_FakeLink:\n push edx\n push edi\n call _DoLink\n add esp, 8\n"
        "mov eax, 0x55555555\n mov ecx, eax\n mov edx, eax\n ret\n.att_syntax prefix\n");
// Like the real one: overrides win, then the person's own.
static void __stdcall FakeRefresh(DWORD p, DWORD hat_on) {
    l_refresh++;
    DWORD a = Read(p + 0xC8);
    int i = p == D(person[1]);
    l_hat[i] = hat_on;
    WORD o = Slot(a + 0x14E) != 0xFFFF ? Slot(a + 0x14E) : Slot(a + 0x150), h = Slot(a + 0x14C) != 0xFFFF ? Slot(a + 0x14C) : Slot(a + 0x14A);
    DoLink((WORD*)(p + 0x600), o == 0xFFFF ? 0 : table[o * 2 + 1]);
    DoLink((WORD*)(p + 0x602), h == 0xFFFF ? 0 : table[h * 2 + 1]);
    *(DWORD*)(p + 0x164) = (*(DWORD*)(p + 0x164) & ~1u) | (hat_on & 1);
}
static void Fresh() {
    memset(person, 0, sizeof person); memset(actor, 0, sizeof actor); memset(head, 0, sizeof head); memset(table, 0, sizeof table);
    g = {D(&links_ptr), 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, D((void*)FakeLink), D((void*)FakeRefresh)};
    links_ptr = D(manager); manager[2] = D(table);
    for (int i = 0; i < 2; i++) {
        person[i][0] = g.person; actor[i][0] = g.actor; head[i][0] = g.head; outfit[i][0] = g.outfit; hat[i][0] = g.hat;
        person[i][0xC8 / 4] = D(actor[i]); actor[i][0x1B4 / 4] = D(person[i]);
        head[i][0xD0 / 4] = D(&part[i]); head[i][0xD8 / 4] = 1;
        DWORD o[3] = {D(head[i]), D(outfit[i]), D(hat[i])};
        for (int k = 0; k < 3; k++) { table[(i * 3 + k) * 2] = 5; table[(i * 3 + k) * 2 + 1] = o[k]; }
        DWORD a = D(actor[i]), p = D(person[i]);
        Slot(a + 0x148) = i * 3; Slot(a + 0x14A) = Slot(p + 0x602) = i * 3 + 2; Slot(a + 0x150) = Slot(p + 0x600) = i * 3 + 1;
        Slot(a + 0x14C) = Slot(a + 0x14E) = Slot(a + 0x152) = 0xFFFF;
        person[i][0x164 / 4] = 1;
    }
    ((BYTE*)head[1])[0xD7] = 1;
    l_calls = l_refresh = 0;
}

int main() {
    DWORD a = D(person[0]), b = D(person[1]);
    Swap s = {};
    Look l;
    Fresh();
    Check("a look is read", !ReadLook(g, a, &l) && l.head == D(head[0]) && l.outfit == D(outfit[0]) && l.hat == D(hat[0]) && l.hat_on);
    static DWORD before_a[2][0x200], before_p[2][0x800], before_t[64], before_h[2][0x60];
    memcpy(before_a, actor, sizeof actor); memcpy(before_p, person, sizeof person); memcpy(before_t, table, sizeof table); memcpy(before_h, head, sizeof head);
    Check("swap works", !SwapLooks(g, a, b, &s) && StillSwapped(g, s) && l_refresh == 2);
    ReadLook(g, a, &l);
    Check("player wears the partner's look", l.head == D(head[1]) && l.outfit == D(outfit[1]) && l.hat == D(hat[1]));
    ReadLook(g, b, &l);
    Check("partner wears the player's look", l.head == D(head[0]) && l.outfit == D(outfit[0]) && l.hat == D(hat[0]));
    Check("own clothes slots are not touched", Slot(D(actor[0]) + 0x150) == 1 && Slot(D(actor[1]) + 0x150) == 4);
    Check("the head count follows the head", ((BYTE*)head[0])[0xD7] == 1 && ((BYTE*)head[1])[0xD7] == 0);
    Check("undo works", UndoLooks(g, &s) && !s.actor[0]);
    Check("after undo everything is byte for byte as before", !memcmp(before_a, actor, sizeof actor) && !memcmp(before_p, person, sizeof person) &&
          !memcmp(before_t, table, sizeof table) && !memcmp(before_h, head, sizeof head));
    for (int i = 0; i < 10000; i++) { SwapLooks(g, a, b, &s); UndoLooks(g, &s); }
    Check("10000 times: counts and data still the same", !memcmp(before_t, table, sizeof table) && !memcmp(before_a, actor, sizeof actor) && !memcmp(before_h, head, sizeof head));

    Fresh(); person[0][0x164 / 4] = 0; SwapLooks(g, a, b, &s);
    Check("hat on or off goes with the look", l_hat[0] == 1 && l_hat[1] == 0);
    UndoLooks(g, &s); Check("and back", l_hat[0] == 0 && l_hat[1] == 1);
    Fresh(); Slot(a + 0x602) = Slot(D(actor[0]) + 0x14A) = 0xFFFF; person[0][0x164 / 4] = 0;
    Check("no hat at all is fine", !SwapLooks(g, a, b, &s)); UndoLooks(g, &s);
    Fresh(); DoLink(&Slot(D(actor[1]) + 0x14E), D(outfit[0])); SwapLooks(g, a, b, &s); UndoLooks(g, &s);
    Check("an override that was there comes back", Linked(g, D(actor[1]) + 0x14E) == D(outfit[0]));

    Fresh(); l_calls = 0; head[1][0] = 0;
    Check("bad head: refused, nothing changed", SwapLooks(g, a, b, &s) && !l_calls && !l_refresh);
    Fresh(); outfit[0][0] = 0; Check("bad outfit: refused", SwapLooks(g, a, b, &s) && !l_calls);
    Fresh(); hat[0][0] = 0; Check("bad hat: refused", SwapLooks(g, a, b, &s) && !l_calls);
    Fresh(); head[1][0xD8 / 4] = 0; Check("other body kind: refused", SwapLooks(g, a, b, &s) && !l_calls);
    Fresh(); actor[1][0x1B4 / 4] = 0; Check("broken person: refused", SwapLooks(g, a, b, &s) && !l_calls);
    Fresh(); links_ptr = 0; Check("no link table: refused", SwapLooks(g, a, b, &s) && !l_calls);

    Fresh(); SwapLooks(g, a, b, &s); actor[1][0] = 0;
    Check("partner gone: no longer swapped, undo still fixes the player", !StillSwapped(g, s) && !UndoLooks(g, &s) && !ReadLook(g, a, &l) &&
          l.head == D(head[0]) && l.outfit == D(outfit[0]));
    Fresh(); SwapLooks(g, a, b, &s); actor[1][0x1B4 / 4] = 0; l_refresh = 0;
    Check("partner not in the world: links go back, no refresh for them", UndoLooks(g, &s) && l_refresh == 1 && Slot(D(actor[1]) + 0x148) == 3);
    // A load: the clothes are each one's own again, the heads stay swapped. Or everything is.
    for (int all = 0; all < 2; all++) {
        Fresh();
        memcpy(before_a, actor, sizeof actor); memcpy(before_p, person, sizeof person); memcpy(before_t, table, sizeof table); memcpy(before_h, head, sizeof head);
        SwapLooks(g, a, b, &s);
        for (int i = 0; i < 2; i++) {
            DoLink(&Slot(D(actor[i]) + 0x14E), 0); DoLink(&Slot(D(actor[i]) + 0x14C), 0);
            if (all) DoLink(&Slot(D(actor[i]) + 0x148), D(head[i]));
            FakeRefresh(D(person[i]), 1);
        }
        if (all) { ((BYTE*)head[0])[0xD7] = 0; ((BYTE*)head[1])[0xD7] = 1; }
        bool lost = !StillSwapped(g, s), took = PutAgain(g, &s);
        ReadLook(g, a, &l);
        Check(all ? "after a load that puts everything back: swapped again" : "after a load that puts the clothes back: swapped again", lost && took && l.head == D(head[1]) && l.outfit == D(outfit[1]) && l.hat == D(hat[1]));
        for (int i = 0; i < 1000; i++) PutAgain(g, &s);
        UndoLooks(g, &s);
        Check("  and undo still gives back everything, byte for byte", !memcmp(before_a, actor, sizeof actor) && !memcmp(before_p, person, sizeof person) && !memcmp(before_t, table, sizeof table) && !memcmp(before_h, head, sizeof head));
    }
    Fresh(); SwapLooks(g, a, b, &s); outfit[1][0] = 0; l_calls = 0;
    Check("clothes that are gone are not put on", !PutAgain(g, &s) && !l_calls);
    const char* text = "patrolmandunn"; char name[30];
    head[0][3] = D((void*)text); NameOf(D(head[0]), name, sizeof name); Check("names are read", !strcmp(name, text));
    head[0][3] = 7; NameOf(D(head[0]), name, sizeof name); Check("a bad name is safe", !strcmp(name, "?"));
    printf("%d failed\n", g_failed);
    return g_failed != 0;
}
