#ifndef SH1_CINEMATIC_H
#define SH1_CINEMATIC_H

#include "camera.h"
#include "glyph.h"

// A page is identified by its first glyph for the lifetime of the scene.
typedef struct { const Glyph *page; unsigned drawn; } Caption;
void captionDraw(Caption *caption, int bg, const Glyph *page, const uint16_t *palette, unsigned count);

// Event_ScreenFadeCmd type 2 adjusts the lens. Type 3 keeps the scripted lens.
typedef enum { BorderNone, BorderFade, BorderForce, BorderTrackFade, BorderTrackForce } SceneBorder;
void cinematicBorderStart(SceneBorder mode);
void cinematicBorderEnd(void);
void cinematicBorderReset(void);
bool cinematicBorderTick(void);
unsigned cinematicBorderShade(void);
bool cinematicBorderZoom(void);

// Times are ticks on the field's NTSC clock. The voice can precede or
// follow the subtitle. A zero voice tick denotes a silent page.
typedef struct { uint16_t begin, end, voice; } SceneCue;
typedef struct {
    const char *asset; // NULL for a scene without dialogue.
    const SceneCue *cues; // NULL for pages advanced by cinematicPrompt.
    unsigned count, duration, skipFrom, skipUntil, reveal;
    bool (*advance)(unsigned age);
    CameraPose (*view)(void);
    unsigned hidePlayerFrom; // Zero keeps the player visible throughout.
    unsigned viewUntil; // Zero keeps the scripted camera until the end.
    int (*projection)(void);
    void (*finish)(bool skipped);
    void (*release)(void);
    void (*draw)(int bg); // Replace the caption layer for a scripted screen.
    SceneBorder border;
    bool holdBorder; // Keep the bars across a movie or a chained event.
    bool inspection; // Freeze input while leaving field shortcuts visible.
    bool (*complete)(void); // For scenes that return control on a gameplay condition.
    bool (*prepare)(void); // Run before starting the dialogue clock.
    const CameraVector *streamCenter; // Alternate close-range chunk origin during the scene.
    unsigned buttons; // Override the default dialogue and skip bindings.
    unsigned prompts; // Manual pages before the first timed cue, if any.
    // A full-screen inspection can composite the caption over its image.
    void (*picture)(int bg, const Glyph *text, const uint16_t *palette, unsigned count);
} Cinematic;

typedef FILE *(*SceneOpen)(const char *name);
bool cinematicStart(const Cinematic *scene, SceneOpen open);
bool cinematicMessage(FILE *file);
bool cinematicReading(void);
unsigned cinematicButtons(void);
bool cinematicPrompt(unsigned page);
bool cinematicReadLine(void);
void cinematicDismissPrompt(void);
bool cinematicInspecting(void);
bool cinematicActive(void);
bool cinematicOwnsCamera(void);
bool cinematicHidesPlayer(void);
bool cinematicPlaying(const Cinematic *scene);
unsigned cinematicAge(void);
// Repeat the current scene tick while an actor is following a path.
void cinematicHoldClock(void);
// In prepare(), pass through the movement tick and suppress the scene's
// redraw on an idle half-step. The field still updates weather and fades.
bool cinematicPrepareStep(bool advanced);
const CameraVector *cinematicStreamCenter(void);
CameraPose cinematicView(void);
int cinematicProjection(void);
void cinematicDraw(int bg);
typedef enum { SceneHeld, SceneChanged, SceneFinished, SceneError } SceneStep;
unsigned cinematicPressed(void);
SceneStep cinematicTick(unsigned pressed);
// Unload without applying the final story state.
void cinematicCancel(void);

typedef struct { int at, x, z; } SceneWaypoint;
void cinematicPosition(const SceneWaypoint *path, unsigned count, int age, int *x, int *z);
typedef struct { unsigned at, first, last, rate; bool loop; } SceneClip;
// The returned frame and the rate use Q12. The next key wraps within the clip.
unsigned cinematicFrame(const SceneClip *clips, unsigned count, unsigned age, unsigned *next);

// USA DMS tracks share a clock and segment boundaries. A script can
// pause before the end of a cut, including between two whole frames.
typedef struct { uint16_t at, first, last, rate; unsigned holdQ12; } SceneCut;
typedef struct { unsigned first, next; int fraction; } SceneKeys;
typedef struct { int16_t x, y, z, yaw; } SceneActor;
SceneKeys cinematicKeys(const SceneCut *cuts, unsigned count, unsigned age);
SceneActor cinematicActor(SceneActor a, SceneActor b, int fraction);
static inline int cinematicLerp(int a, int b, int fraction)
{
    return a+(((b-a)*fraction)>>12);
}

#endif
