#ifndef SH1_INSPECTION_H
#define SH1_INSPECTION_H
#include "glyph.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t palette[256];
    uint8_t pixels[256*192];
} Background;

// Shared Bank A stills for field cinematics and item inspection.
Background *inspectionLoadPicture(FILE *file);
void inspectionPicture(const Background *image, unsigned gamma, const Glyph *text,
                       const uint16_t *palette, unsigned count);
// Use the second bitmap only while bank D is free of scenery textures.
void inspectionTransition(const Background *from, const Background *to, unsigned step);
void inspectionHidePicture(void);
typedef struct InspectionChoice InspectionChoice;
InspectionChoice *inspectionLoadChoice(FILE *file);
bool inspectionChoiceTick(InspectionChoice *choice, unsigned pressed, bool *accepted);
void inspectionChoiceDraw(const InspectionChoice *choice, const Background *image);

unsigned scoreInspect(const char *dir);
unsigned pianoInspect(const char *dir, const Background *image, bool solved, bool *check);

struct CameraPose;

typedef enum { NoTowerPoint, TowerDoor, GoldenSun, SilverMoon } TowerPoint;

// Returns the final room fade length in VBlanks, or zero on an asset error.
unsigned towerInspect(const char *dir, TowerPoint point);
bool towerCanPlace(TowerPoint point);
unsigned towerPlace(const char *dir, TowerPoint point, void (*playSound)(bool chime));
unsigned towerFlags(void);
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
void lockerRestore(void);
void lockerSetFlags(unsigned flags);

enum { SlotRevealVBlanks = 24 };
unsigned slotInspect(const char *dir);
extern const struct CameraPose slotView;
bool slotStart(const char *dir);
bool slotActive(void);
void slotCancel(void);
bool slotUnlocked(void);
bool slotTick(unsigned pressed, void (*playSound)(bool unlocked));
void slotDrawPrompt(int bg);

typedef enum { NoDrainPoint, HangingKeyDrain, RubberBallDrain } DrainPoint;
enum { RoofDrainRevealVBlanks = 27 };
unsigned roofDrainFlags(void);
void roofDrainSetFlags(unsigned flags);
bool roofDrainCanPlug(DrainPoint point);
bool roofDrainStart(const char *dir, DrainPoint point, bool plug);
bool roofDrainActive(void);
void roofDrainCancel(void);
bool roofDrainTick(bool *revealRoom, void (*playSound)(void));

#endif
