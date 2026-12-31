#pragma once
#include "invite.h"

typedef void(__cdecl* ResultFn)(SteamEvent* e, unsigned long long call);
void TryLobby(void* lobbies, ResultFn wait);
