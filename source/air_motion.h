// SPDX-License-Identifier: GPL-3.0-only
#ifndef SH1_AIR_MOTION_H
#define SH1_AIR_MOTION_H
#include <stdio.h>
#include <stdbool.h>
#include "actor_motion.h"

enum {
    AirStandBite = 1, AirHoverBite, AirGlideScratch, AirStandFall, AirDeath,
    AirStandRecoil, AirHoverRecoil, AirGlideRecoil, AirInjuredBite, AirHoverFall,
    AirGlideFall, AirDeathThroes, AirBiteStart, AirBiteEnd, AirGlideToHover,
    AirLand, AirGlide, AirHoverToGlide, AirHover, AirInjuredFall, AirInjured,
    AirTakeOff, AirIdle, AirLaunch, AirWalk, AirStun, AirHoverLoop
};

typedef struct {
    int16_t local[3];
    uint16_t bone;
} AirAttachment;

typedef struct {
    ActorClip clips[27];
    int32_t speeds[39][2];
    uint8_t flags[524], volume[11], reserved;
    uint16_t ranges[4][2], offsets[2][3][2];
    uint8_t choices[2][6];
    int16_t moving[5][2], stationary[5][2];
    AirAttachment points[16]; // head, jaw pair, two claw pairs and nine body joints
    uint8_t glide[3][4][4];
} AirTracks;

bool airTracksRead(FILE *file, AirTracks *tracks);
void airAnimate(const AirTracks *tracks, ActorMotion *motion, bool control1, int speed,
                int turn, int fall, int height, int health, int dt);
#endif
