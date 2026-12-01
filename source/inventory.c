#include "inventory.h"
#include <string.h>

static Inventory inventory;

static bool knownItem(ItemId id)
{
    switch (id) {
    case ItemHealthDrink: case ItemFirstAidKit: case ItemAmpoule:
    case ItemLibraryReserveKey: case ItemClassroomKey: case ItemGordonKey: case ItemDrawbridgeKey:
    case ItemPictureCard: case ItemChemical: case ItemGoldMedallion: case ItemSilverMedallion:
    case ItemRubberBall: case ItemFlauros: case ItemShotgun: case ItemHandgunBullets: case ItemShotgunShells:
        return true;
    default:
        return false;
    }
}

static unsigned findSlot(const Inventory *items, ItemId id)
{
    unsigned index = 0;
    while (index < InventorySlots && items->slots[index].id &&
           items->slots[index].id != id) index++;
    return index;
}

unsigned inventoryStoredAmount(const Inventory *items, ItemId id)
{
    unsigned index = findSlot(items, id);
    return index < InventorySlots ? items->slots[index].count : 0;
}

unsigned inventoryAmount(ItemId id) { return inventoryStoredAmount(&inventory, id); }

bool inventoryAdd(ItemId id, unsigned count)
{
    if (!knownItem(id) || !count) return false;
    unsigned index = findSlot(&inventory, id);
    if (index == InventorySlots || count > (unsigned)UINT8_MAX-inventory.slots[index].count) return false;
    inventory.slots[index].id = id;
    inventory.slots[index].count += count;
    return true;
}

bool inventoryRemove(ItemId id, unsigned count)
{
    unsigned index = findSlot(&inventory, id);
    if (!count || index == InventorySlots || count > inventory.slots[index].count) return false;
    inventory.slots[index].count -= count;
    if (!inventory.slots[index].count) {
        memmove(inventory.slots+index, inventory.slots+index+1,
                (InventorySlots-index-1)*sizeof inventory.slots[0]);
        inventory.slots[InventorySlots-1] = (ItemStack){0};
    }
    return true;
}

const Inventory *inventoryCurrent(void) { return &inventory; }
void inventoryRestore(const Inventory *items) { inventory = *items; }

bool inventoryValid(const Inventory *items)
{
    uint32_t seen[8] = {0};
    bool reachedEnd = false;
    for (unsigned i = 0; i < InventorySlots; i++) {
        const ItemStack *item = &items->slots[i];
        if (!item->id && !item->count) {
            reachedEnd = true;
            continue;
        }
        uint32_t mask = 1u << (item->id%32);
        if (reachedEnd || !knownItem(item->id) || !item->count || (seen[item->id/32] & mask))
            return false;
        seen[item->id/32] |= mask;
    }
    return true;
}
