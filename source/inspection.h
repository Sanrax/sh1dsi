#ifndef SH1_INSPECTION_H
#define SH1_INSPECTION_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t palette[256];
    uint8_t pixels[256*192];
} Background;

unsigned scoreInspect(const char *dir);
unsigned pianoInspect(const char *dir, const Background *image, bool solved, bool *check);

struct CameraPose;

typedef enum { NoTowerPoint, TowerDoor, GoldenSun, SilverMoon } TowerPoint;

// Returns the final room fade length in VBlanks, or zero on an asset error.
unsigned towerInspect(const char *dir, TowerPoint point);
bool towerCanPlace(TowerPoint point);
unsigned towerPlace(const char *dir, TowerPoint point, void (*playSound)(bool chime));
unsigned towerFlags(void);
void towerRestore(unsigned flags);
unsigned handInspect(const char *dir);
unsigned teacherDirectoryInspect(const char *dir, bool hasKey);

enum { LockerRevealVBlanks = 26 };
bool lockerActive(void);
void lockerCancel(void);
bool lockerStart(const char *dir);
bool lockerTick(unsigned pressed);
bool lockerView(struct CameraPose *out);
int lockerAngle(void);
unsigned lockerFlags(void);
void lockerRestore(unsigned flags);
void lockerSetFlags(unsigned flags);

enum { SlotRevealVBlanks = 24 };
unsigned slotInspect(const char *dir);
bool slotStart(const char *dir);
bool slotActive(void);
void slotCancel(void);
bool slotUnlocked(void);
bool slotInspected(void);
void slotRestore(bool inspected, bool unlocked);
bool slotTick(unsigned pressed, void (*playSound)(bool unlocked));
void slotDrawPrompt(int bg);

typedef enum { NoDrainPoint, HangingKeyDrain, RubberBallDrain } DrainPoint;
enum { RoofDrainRevealVBlanks = 27 };
unsigned roofDrainFlags(void);
void roofDrainRestore(unsigned flags);
void roofDrainSetFlags(unsigned flags);
bool roofDrainCanPlug(DrainPoint point);
bool roofDrainStart(const char *dir, DrainPoint point, bool plug);
bool roofDrainActive(void);
void roofDrainCancel(void);
bool roofDrainTick(bool *revealRoom, void (*playSound)(void));

#endif
