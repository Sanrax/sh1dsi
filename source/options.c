// SPDX-License-Identifier: GPL-3.0-only
// USA 1.1 Settings_RestoreDefaults and Settings_ScreenAndVolUpdate.
// Copyright (C) 2026 shdecompilations
#include "music.h"
#include "options.h"
#include "audio.h"
#include "checkpoint.h"
#include "lighting.h"
#include "particles.h"
#include "field_audio.h"
#include "menu_screen.h"
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Settings preferences;

const Settings *optionsCurrent(void) { return &preferences; }

static void apply(void)
{
    audioMix(preferences.mono, preferences.bgm, preferences.se);
    lightingSetBrightness(preferences.brightness);
    particlesBloodColor(preferences.blood);
}

void optionsUnlockEndings(const char *dir, unsigned endings)
{
    if (!(endings & ~preferences.endings)) return;
    preferences.endings |= endings & EndingMask;
    // The notebook retains the flags even if the card becomes read-only.
    settingsWrite(dir, &preferences);
}

void optionsLoad(const char *dir)
{
    settingsRead(dir, &preferences);
    apply();
}

typedef enum {
    Exit, Brightness, Controller, AutoLoad, Sound, Music, Effects, Defaults, ReturnTitle,
    Weapon, Blood, View, Retreat, Run, AutoAim, ViewMode, Bullets, Count
} Entry;
enum { FirstY = 24, Footer = 172 };

static const char *labels[Count] = {
    "Exit", "Brightness Level", "Controller Config", "Auto Load",
    "Sound", "BGM Volume", "SE Volume", "Restore Defaults", "Return to Title",
    "Weapon Control", "Blood Color", "View Control", "Retreat Turn",
    "Walk/Run Control", "Auto Aiming", "View Mode", "Bullet Adjust"
};
static const uint8_t colors[] = {BloodNormal, BloodGreen, BloodViolet, BloodBlack};

static int bloodIndex(void)
{
    for (int i = 0; i < 4; i++) if (preferences.blood == colors[i]) return i;
    return 0;
}

static const char *value(Entry item, char buf[16])
{
    static const char *blood[] = {"Normal", "Green", "Violet", "Black"};
    static const char *reverse[] = {"Normal", "Reverse"};
    const Settings *s = &preferences;
    switch (item) {
    case Brightness: snprintf(buf, 16, "%u", s->brightness); break;
    case Controller: snprintf(buf, 16, "Type %u", 1+s->controller); break;
    case AutoLoad: return s->autoLoad ? "On" : "Off";
    case Sound: return s->mono ? "Mono" : "Stereo";
    case Weapon: return s->weaponSwitch ? "Switch" : "Press";
    case Blood: return blood[bloodIndex()];
    case View: return reverse[s->reverseView];
    case Retreat: return reverse[s->reverseRetreat];
    case Run: return reverse[s->reverseRun];
    case AutoAim: return s->autoAim ? "On" : "Off";
    case ViewMode: return s->selfView ? "Self View" : "Normal";
    case Bullets: snprintf(buf, 16, "x%u", s->bulletMultiplier); break;
    default: return "";
    }
    return buf;
}

static int clamp(int n, int limit)
{
    return n < 0 ? 0 : n > limit ? limit : n;
}

static void adjust(Entry item, int dir)
{
    Settings *s = &preferences;
    switch (item) {
    case Defaults: *s = settingsDefaults(s->endings); break;
    case Brightness: s->brightness = clamp(s->brightness+dir, 7); break;
    case Controller: s->controller = (s->controller+dir+ControllerPresets)%ControllerPresets; break;
    case AutoLoad: s->autoLoad ^= 1; break;
    case Sound: s->mono ^= 1; break;
    case Music: s->bgm = clamp(s->bgm+dir, VolumeSteps); break;
    case Effects: s->se = clamp(s->se+dir, VolumeSteps); break;
    case Weapon: s->weaponSwitch ^= 1; break;
    case Blood: s->blood = colors[(bloodIndex()+dir+4)%4]; break;
    case View: s->reverseView ^= 1; break;
    case Retreat: s->reverseRetreat ^= 1; break;
    case Run: s->reverseRun ^= 1; break;
    case AutoAim: s->autoAim ^= 1; break;
    case ViewMode: s->selfView ^= 1; break;
    case Bullets: {
        int limit = settingsBulletLimit(s->endings);
        s->bulletMultiplier = 1+(s->bulletMultiplier-1+dir+limit)%limit;
        break;
    }
    default: return;
    }
    apply();
}

static int entryCount(bool extra, bool inGame)
{
    if (extra) return (preferences.endings ? Count : ViewMode)-Weapon;
    return inGame ? Weapon : ReturnTitle;
}

static void draw(MenuScreen *screen, const MenuArt *art, bool extra, int cursor, int count, int height)
{
    static const char *controls[] = {"R Ready   L View   X Map", "L Ready   R View   X Map",
                                     "R Ready   L View   Select Map"};
    memcpy(screen->pixels, art->pixels, sizeof art->pixels);
    memcpy(screen->palette, art->palette, sizeof art->palette);
    for (int i = 0; i < 16; i++) {
        menuBar(screen, 0, 2+i, 256, 1, MenuGradient+15-i);
        menuBar(screen, 0, Footer+i, 256, 1, MenuGradient+i);
    }
    menuCenter(screen, 128, 4, MenuWhite, extra ? "EXTRA OPTIONS" : "OPTIONS");
    for (int i = 0; i < count; i++) {
        Entry item = (extra ? Weapon : Exit)+i;
        int y = FirstY+i*height;
        if (i == cursor) {
            for (int j = 0; j < 16; j++)
                menuBar(screen, j*16, y, 16, height, MenuGradient+15-j);
            if (item != Defaults && item != Exit && item != ReturnTitle) {
                menuText(screen, 151, y+3, MenuWhite, "<");
                menuText(screen, 235, y+3, MenuWhite, ">");
            }
        }
        menuText(screen, 14, y+3, MenuWhite, labels[item]);
        if (item == Music || item == Effects) {
            int volume = item == Music ? preferences.bgm : preferences.se;
            for (int j = 0; j < VolumeSteps; j++)
                menuBar(screen, 165+4*j, y+5, 3, 8, j < volume ? MenuWhite+15 : MenuGradient+5);
        } else {
            char buf[16];
            menuCenter(screen, 198, y+3, MenuWhite, value(item, buf));
        }
    }
    if (!extra && cursor == Controller)
        menuCenter(screen, 128, Footer+2, MenuWhite, controls[preferences.controller]);
    else if (!extra && cursor == Brightness) {
        int level = preferences.brightness;
        screen->palette[MenuCustom] = RGB15(level, level, level);
        menuBar(screen, 64, Footer, 128, 16, 0);
        for (int i = 0; i < 16; i++) menuBar(screen, 64+i*8, Footer, 4, 16, MenuCustom);
    } else menuCenter(screen, 128, Footer+2, MenuWhite, extra ? "Back" : "B  Exit");
    menuPresent(screen);
}

static bool confirmTitle(MenuScreen *screen)
{
    bool yes = false;
    for (;;) {
        memset(screen->pixels, 0, sizeof screen->pixels);
        menuCenter(screen, 128, 20, MenuWhite, "Return to Title?");
        menuCenter(screen, 128, 45, MenuWhite, "Unsaved progress will be lost.");
        menuCenter(screen, 128, 80, MenuWhite, yes ? "No" : "[ No ]");
        menuCenter(screen, 128, 102, MenuWhite, yes ? "[ Yes ]" : "Yes");
        menuPresent(screen);
        unsigned keys;
        do { swiWaitForVBlank(); musicUpdate(true); scanKeys(); keys = keysDown(); } while (!keys);
        if (keys & (KEY_B|KEY_START)) return false;
        if (keys & KEY_A) return yes;
        if (keys & (KEY_UP|KEY_DOWN)) yes = !yes;
        if (keys & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            if (touch.py >= 75 && touch.py < 119) return touch.py >= 97;
        }
    }
}

OptionsResult optionsMenu(const char *dir, bool inGame)
{
    MenuArt *art = menuArtRead(dir, "options");
    if (!art) return OptionsFailed;
    MenuScreen *screen = menuOpen(dir, -1);
    if (!screen) { free(art); return OptionsFailed; }
    // Keep the options portrait behind the text at half intensity.
    for (int i = 0; i < MenuWhite; i++) art->palette[i] = (art->palette[i] >> 1) & RGB15(15,15,15);
    keysSetRepeat(20, 4);
    Settings prior = preferences;
    int cursor = 0, standard = 0;
    bool extra = false, dirty = true;
    OptionsResult result = OptionsDone;
    for (;;) {
        int count = entryCount(extra, inGame);
        int height = count > 8 ? 16 : 18;
        if (dirty) draw(screen, art, extra, cursor, count, height);
        dirty = false;
        swiWaitForVBlank();
        musicUpdate(true);
        scanKeys();
        unsigned keys = keysDown();
        unsigned repeat = keysDownRepeat();
        keys |= repeat & (KEY_UP|KEY_DOWN);
        if (!extra && (cursor == Brightness || cursor == Music || cursor == Effects))
            keys |= repeat & (KEY_LEFT|KEY_RIGHT);
        int step = !!(keys & KEY_DOWN) - !!(keys & KEY_UP);
        int delta = !!(keys & KEY_RIGHT) - !!(keys & KEY_LEFT);
        bool confirm = keys & KEY_A;
        if (keys & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            if (touch.py >= Footer) keys |= KEY_B;
            else if (touch.py < FirstY) keys |= KEY_R;
            else {
                int row = (touch.py-FirstY)/height;
                if (row >= count) continue;
                confirm = cursor == row && touch.px < 145;
                cursor = row;
                if (touch.px >= 145) delta = touch.px < 198 ? -1 : 1;
                dirty = true;
            }
        }
        Entry item = (extra ? Weapon : Exit)+cursor;
        if ((!extra && (keys & KEY_B)) || (confirm && item == Exit)) break;
        if (item == ReturnTitle && confirm) {
            if (confirmTitle(screen)) { result = OptionsTitle; break; }
        } else if (keys & (KEY_L | KEY_R | KEY_B)) {
            if (!extra) standard = cursor;
            extra = !extra;
            cursor = extra ? 0 : standard;
        } else if (step) cursor = (cursor+count+step)%count;
        else if (confirm || (delta && item != Defaults && item != Exit && item != ReturnTitle))
            adjust(item, delta ? delta : 1);
        else if (!dirty) continue;
        fieldAudioPlay(confirm ? PromptConfirm : PromptMove);
        dirty = true;
    }
    fieldAudioPlay(PromptCancel);
    if (memcmp(&prior, &preferences, sizeof prior) && !settingsWrite(dir, &preferences)) {
        menuBar(screen, 0, Footer, 256, 20, 0);
        menuCenter(screen, 128, Footer+2, MenuWhite, "Save failed.  A  Continue");
        menuPresent(screen);
        do { swiWaitForVBlank(); musicUpdate(true); scanKeys(); } while (!(keysDown() & (KEY_A|KEY_B|KEY_TOUCH)));
    }
    menuClose(screen);
    free(art);
    return result;
}
