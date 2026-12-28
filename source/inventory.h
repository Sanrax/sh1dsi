#ifndef SH1_INVENTORY_H
#define SH1_INVENTORY_H
#include <stdbool.h>
#include <stdint.h>

// USA 1.1 e_InvItemId values.
typedef enum {
    ItemNone = 0,
#define ITEM(name, id, kind, order, packaged) Item##name = id,
#include "item_catalog.def"
#undef ITEM
    // Scene props cannot occupy an inventory slot.
    ItemCutscenePhone = 164, ItemCutsceneFlauros, ItemCutsceneAglaophotis,
    ItemCutscenePlasticBottle, ItemCutsceneBaby, ItemCutsceneBloodPack,
    ItemEmpty = 255
} ItemId;

enum { InventorySlots = 40 };
typedef struct { uint8_t id, count; } ItemStack;
typedef struct { ItemStack slots[InventorySlots]; } Inventory;
typedef enum { ItemInvalid, ItemInspect, ItemMedicine, ItemKey, ItemWeapon, ItemAmmo, ItemSwitch } ItemKind;
ItemKind inventoryItemKind(ItemId id);
bool inventoryPackaged(ItemId id);
unsigned inventoryAmount(ItemId id);
unsigned inventoryStoredAmount(const Inventory *items, ItemId id);
bool inventoryStackValid(ItemId id, unsigned count);
bool inventoryAdd(ItemId id, unsigned count);
bool inventoryCollect(ItemStack item, unsigned multiplier, bool easy);
bool inventoryRemove(ItemId id, unsigned count);
const Inventory *inventoryCurrent(void);
void inventoryRestore(const Inventory *items);
bool inventoryValid(const Inventory *items);

#endif
