#ifndef SH1_INVENTORY_H
#define SH1_INVENTORY_H
#include <stdbool.h>
#include <stdint.h>

// USA 1.1 e_InvItemId values.
typedef enum {
    ItemNone = 0,
    ItemHealthDrink = 32, ItemFirstAidKit = 33, ItemAmpoule = 34,
    ItemLibraryReserveKey = 69, ItemClassroomKey = 70, ItemGordonKey = 71,
    ItemDrawbridgeKey = 72, ItemPictureCard = 85,
    ItemChemical = 96, ItemGoldMedallion = 97, ItemSilverMedallion = 98,
    ItemRubberBall = 99, ItemFlauros = 100, ItemHandgun = 160, ItemShotgun = 162,
    ItemHandgunBullets = 192, ItemShotgunShells = 194, ItemPocketRadio = 225
} ItemId;

enum { InventorySlots = 40 };
typedef struct { uint8_t id, count; } ItemStack;
typedef struct { ItemStack slots[InventorySlots]; } Inventory;
typedef enum { ItemInspect, ItemMedicine, ItemKey, ItemWeapon, ItemAmmo, ItemSwitch } ItemKind;
typedef struct {
    const char *name, *description;
    ItemKind kind;
} ItemInfo;

const ItemInfo *inventoryItemInfo(ItemId id);
unsigned inventoryAmount(ItemId id);
unsigned inventoryStoredAmount(const Inventory *items, ItemId id);
bool inventoryAdd(ItemId id, unsigned count);
bool inventoryCollect(ItemStack item, unsigned multiplier, bool easy);
bool inventoryRemove(ItemId id, unsigned count);
const Inventory *inventoryCurrent(void);
void inventoryRestore(const Inventory *items);
bool inventoryValid(const Inventory *items);

#endif
