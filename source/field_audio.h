#ifndef SH1_FIELD_AUDIO_H
#define SH1_FIELD_AUDIO_H

#include <stdbool.h>
#include <stdio.h>

// IDs correspond to field_banks in tools/vab.py. Piano keys use 0 through 9.
enum { DoorOpen = 10, DoorClose, HallOpen, HallClose, DoorUnlock,
       PromptMove, PromptCancel, PromptConfirm, InsertMedallion, TowerChime,
       BoilerSwitchSound, BoilerStartSound, BoilerDoorOpen, BoilerDoorClose, BoilerHum, TowerOpening,
       OtherworldDoorOpen, OtherworldDoorClose, SideHallOpen, SideHallClose, CardSlide, CardUnlock, DoorLocked,
       RoofDoorOpen, RoofDoorClose, DrainBallSound, ValveCreakSound, ValveClickSound, ValveWaterSound,
       UseKeySound, LandingDoorOpen, LandingDoorClose, AlleyGateOpen, AlleyGateClose, DoorJammed, FootImpact,
       CherylFootstep, CherylGate, OpeningAmbience, AlleyAmbience, MatchStrike, AlleyRattle, WheelCreak,
       CafeDoor, CafeGlass, CafePane, CafeShards, LockClick, ToneCount };

typedef enum { FxNone, FxKeys, FxMedals, FxBoiler, FxSlot, FxRoof, FxOpening, FxCafe, FxLocks, FxCommon } FieldBank;
typedef FILE *(*FieldAudioOpen)(const char *name);

bool fieldAudioInit(FieldAudioOpen open);
bool fieldAudioSelect(FieldBank bank, FieldAudioOpen open);
void fieldAudioReset(void);
void fieldAudioPlay(int id);
void fieldAudioPlayMixed(unsigned id, unsigned volume, unsigned pan);
unsigned fieldAudioVolume(unsigned id);
int fieldAudioMaintain(int handle, unsigned id, unsigned volume);
int fieldAudioLoop(unsigned id, unsigned volume);

#endif
