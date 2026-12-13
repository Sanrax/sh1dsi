// SPDX-License-Identifier: GPL-3.0-only
// Adapted from USA 1.1 item_screens_3.c, Gfx_Inventory_HealthStatusDraw.
// Copyright (C) 2026 shdecompilations
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "field_audio.h"
#include "firearm.h"
#include "inventory_ui.h"
#include "menu_screen.h"

enum { Tiles = 5, TileWidth = 48, Strip = 69, Bottom = 175, Condition = MenuCustom, Frame = MenuCustom+1 };
typedef struct {
    uint8_t id, pad[3];
    char name[32], description[96];
    uint8_t icon[30][40];
} Tile;

typedef struct {
    char magic[4];
    uint32_t count;
    uint16_t palette[MenuWhite];
    uint8_t portrait[48][44];
    Tile tiles[];
} Art;
_Static_assert(sizeof(Art) == 2504 && sizeof(Tile) == 1332, "inventory package layout");

static MenuScreen *screen;
static Art *art;
static bool active, visible, dirty, examining;
static unsigned selection, command;
static const char *feedback;

static const Tile *tile(ItemId id)
{
    for (unsigned i = 0; i < art->count; i++)
        if (art->tiles[i].id == id) return &art->tiles[i];
    return NULL;
}

static bool loadArt(const char *dir)
{
    char path[64];
    snprintf(path, sizeof path, "%s/inventory.dat", dir);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    Art header;
    bool ok = fread(&header, sizeof header, 1, file) == 1 && !memcmp(header.magic, "SHUI", 4) &&
              header.count && header.count <= 128;
    size_t bytes = ok ? header.count*sizeof(Tile) : 0;
    art = ok ? malloc(sizeof header+bytes) : NULL;
    ok = art && fread(art->tiles, bytes, 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok) return false;
    *art = header;
    for (unsigned i = 0; i < art->count; i++) {
        const Tile *t = &art->tiles[i];
        if (!inventoryItemKind(t->id) || (i && t->id <= art->tiles[i-1].id) ||
            !memchr(t->name, 0, sizeof t->name) || !memchr(t->description, 0, sizeof t->description))
            return false;
    }
    for (unsigned i = 1; i <= UINT8_MAX; i++)
        if (inventoryItemKind(i) && !tile(i)) return false;
    return true;
}

bool inventoryUiActive(void) { return active; }

void inventoryUiHide(void)
{
    active = visible = false;
    if (screen) menuClose(screen);
    else setBrightness(2, -16);
    screen = NULL;
    free(art);
    art = NULL;
}

void inventoryUiResult(const char *message, bool reopen)
{
    active |= reopen;
    feedback = message;
    command = 0;
    examining = false;
    dirty = true;
}

static unsigned commands(const InventoryView *view, ItemId item, InventoryAction list[3])
{
    if (!item) return 0;
    unsigned n = 0;
    switch (inventoryItemKind(item)) {
    case ItemKey: case ItemMedicine: list[n++] = InventoryUse; break;
    case ItemSwitch:
        if (item == ItemPocketRadio) list[n++] = view->radioOn ? InventoryTurnOff : InventoryTurnOn;
        else if (view->flashlightAllowed) list[n++] = view->flashlightOn ? InventoryTurnOff : InventoryTurnOn;
        break;
    case ItemWeapon: list[n++] = InventoryEquip; break;
    default: break;
    }
    if (firearmCanReload(firearmForItem(item))) list[n++] = InventoryReload;
    list[n++] = InventoryLook;
    return n;
}

static void bar(int x, int y, int w, int h)
{
    for (int i = 0; i < 16; i++) {
        int start = w*i/16, end = w*(i+1)/16;
        menuBar(screen, x+start, y, end-start, h, MenuGradient+15-i);
    }
}

static void frame(int x, int y, int w, int h, unsigned color)
{
    menuBar(screen, x, y, w, 1, color);
    menuBar(screen, x, y+h-1, w, 1, color);
    menuBar(screen, x, y, 1, h, color);
    menuBar(screen, x+w-1, y, 1, h, color);
}

static void icon(const Tile *entry, int x, int y)
{
    for (int row = 0; row < 30; row++)
        memcpy(screen->pixels+(row+y)*256+x, entry->icon[row], 40);
}

static void status(const InventoryView *view)
{
    bar(0, 0, 73, 14);
    bar(75, 0, 101, 14);
    bar(178, 0, 78, 14);
    menuCenter(screen, 36, 2, MenuWhite, "Status");
    menuCenter(screen, 125, 2, MenuWhite, "Equipment");
    menuCenter(screen, 217, 2, MenuWhite, "Command");
    unsigned hp = view->healthPercent;
    uint16_t color = hp < 39 ? RGB15(31,0,0) : hp < 65 ? RGB15(31,20,0) :
                     hp < 85 ? RGB15(20,31,0) : RGB15(0,31,0);
    screen->palette[Condition] = color;
    frame(12, 15, 48, 52, Condition);
    for (int row = 0; row < 48; row++)
        memcpy(screen->pixels+(row+17)*256+14, art->portrait[row], 44);
    ItemId weapon = view->equippedWeapon;
    if (weapon) {
        const Tile *entry = tile(weapon);
        icon(entry, 105, 14);
        menuCenter(screen, 125, 43, MenuWhite, entry->name);
        char ammo[20];
        snprintf(ammo, sizeof ammo, "%u / %u", firearmLoaded(weapon),
                 inventoryStoredAmount(view->items, firearmAmmunition(weapon)));
        menuCenter(screen, 125, 55, MenuWhite, ammo);
    } else menuCenter(screen, 125, 34, MenuWhite, "Nothing");
}

static unsigned firstTile(unsigned count)
{
    unsigned first = selection > Tiles/2 ? selection-Tiles/2 : 0;
    if (first+Tiles <= count) return first;
    return count > Tiles ? count-Tiles : 0;
}

static void itemStrip(const InventoryView *view, unsigned count)
{
    unsigned first = firstTile(count);
    if (first) menuText(screen, 0, Strip+13, MenuWhite, "<");
    if (first+Tiles < count) menuText(screen, 248, Strip+13, MenuWhite, ">");
    for (unsigned i = first; i < count && i < first+Tiles; i++) {
        const ItemStack *item = &view->items->slots[i];
        int x = 8+(i-first)*TileWidth;
        icon(tile(item->id), x+4, Strip+2);
        if (item->count > 1 || inventoryItemKind(item->id) == ItemAmmo) {
            char qty[4];
            snprintf(qty, sizeof qty, "%u", item->count);
            int w = menuWidth(screen, qty);
            menuBar(screen, x+42-w, Strip+26, w+3, 11, 0);
            menuText(screen, x+43-w, Strip+26, MenuWhite, qty);
        }
        frame(x, Strip, 47, 40, selection == i ? Frame : MenuGradient+4);
    }
}

static void draw(const InventoryView *view, unsigned count, ItemId item,
                 const InventoryAction *list, unsigned n)
{
    static const char *labels[] = {"", "Use", "Equip", "Reload", "On", "Off", "Look"};
    memset(screen->pixels, 0, sizeof screen->pixels);
    status(view);
    for (unsigned i = 0; i < n; i++) {
        int y = 16+i*17;
        if (command == i) bar(178, y, 78, 16);
        const char *name = labels[list[i]];
        if (list[i] == InventoryEquip && view->equippedWeapon == item) name = "Unequip";
        menuCenter(screen, 217, y+2, MenuWhite, name);
    }
    if (item) {
        const Tile *entry = tile(item);
        if (examining) {
            // Magnify just the selected model without touching the main 3D engine.
            menuBar(screen, 0, 14, 256, 96, 0);
            for (int y = 0; y < 90; y++)
                for (int x = 0; x < 120; x++)
                    screen->pixels[256*(17+y)+68+x] = entry->icon[y/3][x/3];
        } else itemStrip(view, count);
        char index[16];
        snprintf(index, sizeof index, "No. %u", selection+1);
        bar(0, 111, 62, 14);
        bar(64, 111, 192, 14);
        menuText(screen, 6, 113, MenuWhite, index);
        menuText(screen, 68, 113, MenuWhite, "Name:");
        menuText(screen, 112, 113, MenuWhite, entry->name);
        menuText(screen, 8, 131, MenuWhite, feedback ? feedback : entry->description);
    } else menuCenter(screen, 128, 104, MenuWhite, "No items");
    bar(0, Bottom, 84, 17);
    bar(86, Bottom, 84, 17);
    bar(172, Bottom, 84, 17);
    menuCenter(screen, 42, Bottom+3, MenuWhite, "Option");
    menuCenter(screen, 128, Bottom+3, MenuWhite, examining ? "Back" : "Exit");
    menuCenter(screen, 214, Bottom+3, MenuWhite, "Map");
}

static bool redraw(const InventoryView *view, unsigned count, ItemId item,
                   const InventoryAction *list, unsigned n)
{
    if (!screen) {
        screen = menuOpen(view->dir, -1);
        if (!screen) return false;
        for (int i = 0; i < 16; i++) screen->palette[MenuGradient+i] = RGB15(0, 16*i/15, 24*i/15);
        screen->palette[Frame] = RGB15(18,30,31);
    }
    if (active) {
        if (!art && !loadArt(view->dir)) return false;
        memcpy(screen->palette, art->palette, sizeof art->palette);
        draw(view, count, item, list, n);
    } else {
        memset(screen->pixels, 0, sizeof screen->pixels);
        bar(0, Bottom, 96, 17);
        bar(178, Bottom, 78, 17);
        menuCenter(screen, 48, Bottom+3, MenuWhite, "Inventory");
        menuCenter(screen, 217, Bottom+3, MenuWhite, "Map");
    }
    menuPresent(screen);
    if (!active) {
        // Leave only the field shortcuts in sub VRAM.
        free(screen);
        free(art);
        screen = NULL;
        art = NULL;
    }
    visible = true;
    dirty = false;
    return true;
}

InventoryIntent inventoryUiUpdate(const InventoryView *view, unsigned pressed, bool available)
{
    InventoryIntent intent = {0};
    if (!available) {
        if (visible || active) inventoryUiHide();
        return intent;
    }
    if (visible && !dirty && (!pressed || (!active && !(pressed & (KEY_TOUCH|KEY_X))))) return intent;
    int x = -1, y = -1;
    if (pressed & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        x = touch.px;
        y = touch.py;
    }
    if (y >= Bottom && x >= 172) pressed |= KEY_X;
    if (pressed & KEY_X) return (InventoryIntent){InventoryMap, ItemNone};
    if (!active && y >= Bottom && x < 96) inventoryUiResult(NULL, true);
    else if (active) {
        if (y >= Bottom) pressed |= x < 86 ? KEY_START : KEY_B;
        if (pressed & KEY_START) {
            inventoryUiHide();
            inventoryUiResult(NULL, true);
            return (InventoryIntent){InventoryOptions, ItemNone};
        }
        if (examining && (pressed & (KEY_A|KEY_B|KEY_Y|KEY_TOUCH))) {
            inventoryUiResult(NULL, false);
            pressed = 0;
            x = y = -1;
        } else if (pressed & KEY_B) {
            active = false;
            inventoryUiResult(NULL, false);
            fieldAudioPlay(PromptCancel);
        }
    }
    unsigned count = 0;
    while (count < InventorySlots && view->items->slots[count].id) count++;
    if (selection >= count) selection = count ? count-1 : 0;
    if (active && count && !examining) {
        unsigned previous = selection;
        int step = !!(pressed & KEY_RIGHT)-!!(pressed & KEY_LEFT);
        if (y >= Strip && y < Strip+40) {
            if (x < 8 || x >= 248) step = x < 8 ? -1 : 1;
            else {
                unsigned next = firstTile(count)+(x-8)/TileWidth;
                if (next < count) selection = next;
            }
        }
        if (step) selection = (selection+count+step)%count;
        if (selection != previous) {
            inventoryUiResult(NULL, false);
            fieldAudioPlay(PromptMove);
        }
    }
    ItemId item = count ? view->items->slots[selection].id : ItemNone;
    InventoryAction list[3];
    unsigned n = commands(view, item, list);
    if (command >= n) command = 0;
    if (active && n && !examining) {
        int step = !!(pressed & KEY_DOWN)-!!(pressed & KEY_UP);
        if (step) {
            command = (command+n+step)%n;
            fieldAudioPlay(PromptMove);
            dirty = true;
        }
        if (x >= 178 && y >= 16 && y < 16+(int)n*17) {
            command = (y-16)/17;
            pressed |= KEY_A;
        }
        InventoryAction action = pressed & KEY_Y ? InventoryLook :
                                 pressed & KEY_A ? list[command] : InventoryIdle;
        if (action == InventoryLook) {
            examining = true;
            feedback = NULL;
            dirty = true;
        } else if (action) intent = (InventoryIntent){action, item};
    }
    if ((!visible || dirty) && !redraw(view, count, item, list, n)) {
        inventoryUiHide();
        return (InventoryIntent){InventoryFailed, ItemNone};
    }
    return intent;
}
