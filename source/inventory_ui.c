#include <nds.h>
#include <stdio.h>
#include "firearm.h"
#include "inventory_ui.h"

enum { FirstRow = 4, Rows = 8, PageRow = 15, ActionRow = 18, CloseRow = 22 };
static PrintConsole screen;
static bool initialized, active, visible, dirty, examining;
static unsigned selection;
static const char *feedback;

bool inventoryUiActive(void) { return active; }

void inventoryUiHide(void)
{
    active = visible = false;
    setBrightness(2, -16);
}

void inventoryUiResult(const char *message, bool reopen)
{
    active = reopen || active;
    feedback = message;
    examining = false;
    dirty = true;
}

static const char *useLabel(InventoryAction action, bool equipped)
{
    switch (action) {
    case InventoryTurnOn: return "[On]";
    case InventoryTurnOff: return "[Off]";
    case InventoryUse: return "[Use]";
    case InventoryEquip: return equipped ? "[Unequip]" : "[Equip]";
    case InventoryReload: return "[Reload]";
    default: return "";
    }
}

static void draw(const InventoryView *view, unsigned count, InventoryAction action, bool reload)
{
    PrintConsole *prior = consoleSelect(&screen);
    consoleClear();
    if (!active) {
        printf("\x1b[22;1H[Inventory]");
    } else {
        printf("\x1b[0;1HInventory   HP %u%%", view->healthPercent);
        if (view->equippedWeapon)
            printf("\x1b[1;1H%s ready   %u loaded", inventoryItemInfo(view->equippedWeapon)->name,
                   firearmLoaded(view->equippedWeapon));
        unsigned first = selection / Rows * Rows;
        if (!count) printf("\x1b[4;1HNo items");
        for (unsigned n = first; n < count && n < first+Rows; n++) {
            const ItemStack *item = &view->items->slots[n];
            printf("\x1b[%u;1H%c %-20s %3u", FirstRow+n-first, n == selection ? '>' : ' ',
                   inventoryItemInfo(item->id)->name, item->count);
        }
        if (first) printf("\x1b[15;1H[Previous]");
        if (first+Rows < count) printf("\x1b[15;24H[Next]");
        if (count) {
            const ItemStack *item = &view->items->slots[selection];
            if (feedback) printf("\x1b[12;0H%s", feedback);
            else if (examining) printf("\x1b[12;0H%s", inventoryItemInfo(item->id)->description);
            ItemId weapon = firearmForItem(item->id);
            if (weapon && inventoryStoredAmount(view->items, weapon))
                printf("\x1b[16;1HLoaded %u   Spare %u", firearmLoaded(weapon),
                       inventoryStoredAmount(view->items, firearmAmmunition(weapon)));
            printf("\x1b[18;1H%s\x1b[18;12H[Examine]%s", useLabel(action, view->equippedWeapon == item->id),
                   reload ? "\x1b[18;23H[Reload]" : "");
        }
        printf("\x1b[22;1H[Close]\x1b[22;16H[Start:Option]");
    }
    consoleSelect(prior);
}

InventoryIntent inventoryUiUpdate(const InventoryView *view, unsigned pressed, bool available)
{
    InventoryIntent intent = {0};
    if (!available) {
        if (visible || active) inventoryUiHide();
        return intent;
    }
    if (!active && visible && !(pressed & (KEY_TOUCH|KEY_START))) return intent;
    if (!initialized) {
        videoSetModeSub(MODE_0_2D);
        vramSetBankH(VRAM_H_SUB_BG);
        consoleInit(&screen, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, false, true);
        initialized = true;
    }
    touchPosition touch;
    int row = -1, column = -1;
    if (pressed & KEY_TOUCH) {
        touchRead(&touch);
        row = touch.py/8;
        column = touch.px/8;
    }
    if (!visible || pressed & KEY_TOUCH)
        dirty = true;
    if (!active && ((row >= CloseRow-1 && column < 14) || (pressed & KEY_START))) {
        active = true;
        examining = false;
        feedback = NULL;
    } else if (active && ((pressed & KEY_START) || (row >= CloseRow-1 && column >= 16))) {
        initialized = visible = false;
        dirty = true;
        return (InventoryIntent){InventoryOptions, ItemNone};
    } else if (active && ((pressed & KEY_B) || (row >= CloseRow-1 && column < 10))) {
        active = false;
        dirty = true;
    }
    unsigned count = 0;
    while (count < InventorySlots && view->items->slots[count].id) count++;
    if (selection >= count) selection = count ? count-1 : 0;
    if (active && count) {
        unsigned first = selection/Rows*Rows, previous = selection;
        if ((pressed & KEY_UP) && selection) selection--;
        if ((pressed & KEY_DOWN) && selection+1 < count) selection++;
        if (row >= FirstRow && row < FirstRow+Rows && first+row-FirstRow < count)
            selection = first+row-FirstRow;
        if (row == PageRow && column < 12 && first) selection = first-Rows;
        if (row == PageRow && column >= 22 && first+Rows < count) selection = first+Rows;
        if (selection != previous) {
            feedback = NULL;
            examining = false;
            dirty = true;
        }
    }
    ItemId item = count ? view->items->slots[selection].id : ItemNone;
    const ItemInfo *info = inventoryItemInfo(item);
    InventoryAction action = InventoryIdle;
    bool reload = false;
    if (active && info) {
        bool canReload = firearmCanReload(firearmForItem(item));
        reload = canReload && info->kind == ItemWeapon;
        if (info->kind == ItemMedicine || info->kind == ItemKey) action = InventoryUse;
        if (item == ItemPocketRadio) action = view->radioOn ? InventoryTurnOff : InventoryTurnOn;
        if (info->kind == ItemWeapon) action = InventoryEquip;
        if (info->kind == ItemAmmo && canReload) action = InventoryReload;
        if ((pressed & KEY_Y) || (row == ActionRow && column >= 11 && column <= 21)) {
            examining = true;
            feedback = NULL;
            dirty = true;
        } else if ((pressed & KEY_A) || (row == ActionRow && column <= 9))
            intent = (InventoryIntent){action, item};
        else if (reload && row == ActionRow && column >= 22)
            intent = (InventoryIntent){InventoryReload, item};
    }
    if (dirty) {
        draw(view, count, action, reload);
        setBrightness(2, 0);
        visible = true;
        dirty = false;
    }
    return intent;
}
