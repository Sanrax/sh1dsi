#ifndef SH1_PICKUP_H
#define SH1_PICKUP_H
#include "player.h"

typedef enum { SilverMedallion, HealthDrink, FirstAidKit, Chemical, GoldMedallion,
               LobbyKit, LobbyBullets, PictureCard, RubberBall, ClassroomKey, LibraryReserveKey,
               BasementAmpoule, BasementShells, BasementSpareShells, RestroomShotgun, GordonKey,
               Flauros, DrawbridgeKey, FieldPickup } PickupItem;
typedef enum { PickupQuiet, PickupMove, PickupCancel, PickupConfirm,
               PickupBoilerSwitch, PickupBoilerStart } PickupSound;

bool latchLoad(FILE *file);
bool westLatchLoad(FILE *file);
bool westLatchStart(bool unlock);
typedef enum { DoorLockedMessage, DoorUnlatchedMessage, LibraryKeyMessage, ClassroomKeyMessage,
               GordonKeyMessage, SchoolFinishedMessage, DoorJammedMessage, DoorMessageCount } DoorMessage;
bool schoolDoorLoad(FILE *file, bool classroom);
bool jammedDoorMessageLoad(FILE *file);
bool gordonDoorLoad(FILE *file);
bool schoolDoorStart(DoorMessage message, unsigned flag);
unsigned schoolDoorFlags(void);
bool westLatchUnlocked(void);
bool towerDoorLoad(FILE *file);
bool lobbyFanLoad(FILE *file);
void lobbyFanStart(void);
void towerDoorStart(void);
bool boilerLoad(FILE *file);
void boilerStart(void);
bool boilerPowered(void);
bool boilerGlow(void);
unsigned boilerVolume(void);
bool pickupLoadEmptyShelf(FILE *file);
bool pickupLoadEmptyHand(FILE *file);
bool pickupLoadScatteredCards(FILE *file);
bool latchStart(void);
bool pickupGordonKeyTaken(void);
bool pickupLoadChurchItems(FILE *file);
bool latchUnlocked(void);
bool pickupLoad(FILE *file, PickupItem item, unsigned textureOffset, unsigned palette);
bool pickupLoadField(FILE *file, GameState *state);
void pickupUnloadField(void);
bool pickupPreviewMap(FILE *(*open)(const char *));
bool pickupFieldVisible(unsigned slot);
void pickupStart(void);
bool pickupActive(void);
void pickupCancel(void);
PlayerAction pickupAction(void);
PickupSound pickupTick(unsigned pressed);
bool pickupHidden(PickupItem item);
void pickupDrawItem(void);
void pickupDrawPrompt(int bg);
#endif
