// SPDX-License-Identifier: GPL-3.0-only
// Map_RoomBgmInit for the playable overlays.
// Copyright (C) 2026 shdecompilations
#include "music.h"
#include "dahlia.h"
#include "drawbridge.h"
#include "field_event.h"
#include "map_discovery.h"
#include "otherworld.h"
#include "phone.h"
#include "radio.h"
#include "room_catalog.h"
#include "split_head.h"

bool fieldMusicSelect(MapOverlay overlay, const GameState *state, FieldAudioOpen open)
{
    if (overlay == Map0S01) {
        if (gameEvent(state,48)) return musicSelectSong(6, open);
        if (gameEvent(state,49)) return musicSelectSong(30, open);
    }
    return musicSelect(overlay, open);
}

void fieldMusicUpdate(const GameState *state, bool piano, bool menu)
{
    enum { Silence = 1, AllLayers = 254, KeepAlive = 256 };
    RoomId room = roomCurrent();
    const RoomDescription *desc = roomDescription(room);
    unsigned mask = musicRoomMask(desc->sharedLayout ? desc->sharedLayout : room);
    unsigned speed = 409; // Q12 per second.
    switch (roomOverlay(room)) {
        case Map0S00: {
            // D_800DF300 indexes the six opening layers by story flag.
            static const uint8_t flags[] = {3, 20, 22, 23, 21, 24};
            mask = KeepAlive;
            if (playerHealth() <= 0 || (gameEvent(state, 23) && !gameEvent(state, 20))) speed = 1228;
            else for (unsigned i = 0; i < sizeof flags; i++)
                if (gameEvent(state, flags[i])) mask |= 2u << i;
            break;
        }
        case Map0S01:
            mask = Silence;
            if (gameEvent(state,48)) speed = 512;
            else if (gameEvent(state,47)) {
                mask = KeepAlive;
                speed = 240*4096;
            } else if (gameEvent(state,49)) speed = 1363;
            else {
                if (gameEvent(state,39)) mask = 2;
                speed = 240*4096;
            }
            break;
        case MapSchoolGround:
            if (room == Courtyard) mask = towerFlags() == TowerFlags ? AllLayers|KeepAlive : 32;
            break;
        case MapOtherworldGround:
        case MapOtherworldUpper:
            if (room == OtherworldCourtyard) {
                if (otherworldIntroActive() || !gameEvent(state, MarkCourtyardQuestion)) mask = Silence;
                else if (!gameEvent(state, MarkCourtyard308) && !gameEvent(state, MarkCourtyardTopArrows)) mask = AllLayers|KeepAlive;
            } else if (room == OtherworldLockerRoom &&
                       (lockerFlags() & (CatLockerOpened|LockerBodyFell)) == CatLockerOpened) {
                mask = Silence;
                speed = 1228;
            } else if (phoneActive()) {
                mask = Silence;
                speed = 240*4096;
            }
            break;
        case MapSchoolBoss:
            mask = splitHeadKilled() ? Silence : splitHeadEnraged() ? 6 : 2;
            break;
        case MapSchoolRestored:
            mask = gameEvent(state, AlessaFilmSeen) ? AllLayers : Silence;
            break;
        case MapOldTown:
            mask = lightingAllowsFlashlight() ? 4 : 2;
            if (room == GordonHouse) mask = lightingAllowsFlashlight() ? 2 : Silence;
            // MAP2_S00 index 33 covers the four approach cells at the bridge.
            if (room == SchoolStreet && state->x >= 160*4096 && state->x < 240*4096 &&
                state->z >= -120*4096 && state->z < -40*4096 && drawbridgeLowered()) mask |= 16;
            break;
        case MapChurch:
            mask = dahliaActive() || (fieldEventChurchFlags() & DahliaSeen) ? AllLayers : Silence;
            speed = 240*4096;
            break;
        default: break;
    }
    unsigned duck = !(mask & KeepAlive) && radioActive() ? 3072 : 0;
    if (piano || playerHealth() <= 0) mask = Silence;
    musicTarget(mask, speed, piano ? 4096 : duck);
    musicUpdate(menu);
}
