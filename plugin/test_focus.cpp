#include "focus.h"
#include <initializer_list>
#include <stdio.h>
#include <string.h>

static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

static BYTE keyboard[0xB4], mouse[0xB0], pad[0xB0], window[0x30];
static DWORD keyboard_vt, mouse_vt, pad_vt, list[3], items[4], list_ptr, window_ptr;
static BYTE option;

static BYTE* Now(BYTE* d) { return *(BYTE**)(d + 0x14); }
static BYTE* Before(BYTE* d) { return *(BYTE**)(d + 0x18); }
static void Device(BYTE* d, DWORD size, DWORD* vt, bool swapped) {
    memset(d, 0, size);
    *(DWORD**)d = vt;
    *(BYTE**)(d + 0x14) = d + (swapped ? 0x64 : 0x1C);
    *(BYTE**)(d + 0x18) = d + (swapped ? 0x1C : 0x64);
}
static void Fresh(bool swapped) {
    Device(keyboard, sizeof keyboard, &keyboard_vt, swapped);
    Device(mouse, sizeof mouse, &mouse_vt, swapped);
    Device(pad, sizeof pad, &pad_vt, swapped);
    Now(keyboard)[2] = 0x02;
    Now(mouse)[0] = 1;
    *(float*)(Now(mouse) + 0x20) = 640;
    *(float*)(Now(mouse) + 0x28) = 5;
    *(float*)(Now(mouse) + 0x2C) = -3;
    Now(pad)[0] = 7;
    items[0] = (DWORD)pad;
    items[1] = (DWORD)keyboard;
    items[2] = 0;
    items[3] = (DWORD)mouse;
    list[0] = (DWORD)items;
    list[1] = (DWORD)(items + 4);
    list_ptr = (DWORD)list;
    window_ptr = (DWORD)window;
}

int main() {
    Focus f = {(DWORD)&option, (DWORD)&window_ptr, (DWORD)&list_ptr, (DWORD)&keyboard_vt, (DWORD)&mouse_vt};
    for (bool swapped : {false, true}) {
        Fresh(swapped);
        Check("both devices are found, nothing changes while the game is in front",
              LetGoOfKeys(f, false) == 2 && Now(keyboard)[2] == 2 && Now(mouse)[0] == 1);
        LetGoOfKeys(f, true);
        Check("leaving: the held key and button are up", !Now(keyboard)[2] && !Now(mouse)[0]);
        Check("the game can see that they were just let go", Before(keyboard)[2] == 2 && Before(mouse)[0] == 1);
        Check("the camera stops turning", *(float*)(Now(mouse) + 0x28) == 0 && *(float*)(Now(mouse) + 0x2C) == 0);
        Check("the pointer's place stays", *(float*)(Now(mouse) + 0x20) == 640);
        LetGoOfKeys(f, true);
        Check("next frame: nothing is pressed or let go", !Before(keyboard)[2] && !Before(mouse)[0] && *(float*)(Before(mouse) + 0x28) == 0);
        Check("a controller is left alone", Now(pad)[0] == 7);
        LetGoOfKeys(f, false);
        Now(keyboard)[2] = 2;
        LetGoOfKeys(f, false);
        Check("back in the game: keys work again", Now(keyboard)[2] == 2);
        LetGoOfKeys(f, true);
        Check("leaving a second time lets go again", !Now(keyboard)[2] && Before(keyboard)[2] == 2);
        LetGoOfKeys(f, false);
    }
    Fresh(false);
    *(DWORD*)(keyboard + 0x14) = 0x1234;
    Check("a device that looks wrong is left alone", LetGoOfKeys(f, true) == 1);
    LetGoOfKeys(f, false);
    list_ptr = 0;
    Check("no devices yet: nothing happens", LetGoOfKeys(f, true) == 0);
    LetGoOfKeys(f, false);

    option = 1;
    Check("on", KeepRunning(f, true) && option == 3);
    Check("on twice", KeepRunning(f, true) && option == 3);
    Check("off puts it back", !KeepRunning(f, false) && option == 1);
    option = 2;
    Check("someone who started with -ignorefocus keeps it", KeepRunning(f, true) && KeepRunning(f, false) && option == 2);
    Check("window is not fullscreen", !IsFullscreen(f));
    window[0x10] = 1;
    Check("fullscreen is noticed", IsFullscreen(f));

    window[0x10] = 0;
    option = 0;
    Fresh(false);
    Check("not connected: the game may pause, keys are left alone", !Stay(f, false, false) && !option && Now(keyboard)[2] == 2);
    const char* say = Stay(f, true, true);
    Check("connected: it says so once, and the switch is on", say && strstr(say, "keeps running") && option == 2 && !Stay(f, true, true) && Now(keyboard)[2] == 2);
    Stay(f, true, false);
    Check("connected and away: keys are up", !Now(keyboard)[2] && option == 2);
    Stay(f, true, true);
    Now(keyboard)[2] = 2;
    Stay(f, true, true);
    Check("back: keys work", Now(keyboard)[2] == 2);
    Stay(f, true, false);
    Stay(f, false, false);
    Check("the connection ends while away: the game may pause again", !option);
    window[0x10] = 1;
    say = Stay(f, true, true);
    Check("fullscreen: it warns", say && strstr(say, "Fullscreen"));
    Stay(f, false, true);

    static BYTE game[0x200];
    DWORD slide = (DWORD)game - 0x9F1B52;
    DWORD at = 0x1394598 + slide;
    game[0] = 0xF6;
    game[1] = 0x05;
    memcpy(game + 2, &at, 4);
    game[6] = 2;
    Focus g;
    Check("the right code is accepted", FindFocus(slide, &g) && g.option == at);
    game[3] ^= 1;
    Check("another address is refused", !FindFocus(slide, &g));
    printf("%d failed\n", bad);
    return bad;
}
