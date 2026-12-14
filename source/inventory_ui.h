#ifndef SH1_INVENTORY_UI_H
#define SH1_INVENTORY_UI_H

#include "player_health.h"

typedef enum {
    InventoryIdle, InventoryUse, InventoryEquip, InventoryReload, InventoryTurnOn, InventoryTurnOff,
    InventoryLook, InventoryOptions, InventoryMap, InventoryFailed
} InventoryAction;
typedef struct {
    InventoryAction action;
    ItemId item;
} InventoryIntent;
typedef struct {
    const Inventory *items;
    HealthCondition condition;
    ItemId equippedWeapon;
    bool radioOn, flashlightOn, flashlightAllowed;
    const char *dir;
} InventoryView;

bool inventoryUiActive(void);
InventoryIntent inventoryUiUpdate(const InventoryView *view, unsigned pressed, bool available);
void inventoryUiHide(void);
void inventoryUiResult(const char *message, bool reopen);

#endif
