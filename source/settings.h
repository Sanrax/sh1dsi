#ifndef SH1_SETTINGS_H
#define SH1_SETTINGS_H
#include <stdbool.h>
#include <stdint.h>

// Numeric identifiers from USA 1.1 options.h.
typedef enum { BloodNormal = 0, BloodGreen = 2, BloodViolet = 5, BloodBlack = 11 } BloodColor;
enum { VolumeSteps = 16, ControllerPresets = 3, EndingMask = 31 };

typedef struct {
    uint8_t brightness, controller, autoLoad, mono, bgm, se;
    uint8_t weaponSwitch, blood, reverseView, reverseRetreat, reverseRun, autoAim;
    uint8_t selfView, bulletMultiplier, endings, reserved;
} Settings;

static inline Settings settingsDefaults(uint8_t endings)
{
    return (Settings){.brightness=3, .bgm=VolumeSteps, .se=VolumeSteps, .autoAim=1,
                      .bulletMultiplier=1, .endings=endings};
}

static inline unsigned settingsBulletLimit(uint8_t endings)
{
    // Each distinct ending unlocks one more step, including the UFO ending.
    return 1 + __builtin_popcount(endings & EndingMask);
}

#endif
