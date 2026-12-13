#ifndef SH1_INVENTORY_UI_H
#define SH1_INVENTORY_UI_H

#include "inventory.h"

typedef enum { InventoryIdle, InventoryUse, InventoryEquip, InventoryReload, InventoryTurnOn, InventoryTurnOff, InventoryOptions } InventoryAction;
typedef struct {
    InventoryAction action;
    ItemId item;
} InventoryIntent;
typedef struct {
    const Inventory *items;
    unsigned healthPercent;
    ItemId equippedWeapon;
    bool radioOn;
} InventoryView;

bool inventoryUiActive(void);
InventoryIntent inventoryUiUpdate(const InventoryView *view, unsigned pressed, bool available);
void inventoryUiHide(void);
void inventoryUiResult(const char *message, bool reopen);

#endif
