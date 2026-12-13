#include "inventory.h"
#include <string.h>

static Inventory inventory;

ItemKind inventoryItemKind(ItemId id)
{
    switch (id) {
    case ItemHealthDrink: case ItemFirstAidKit: case ItemAmpoule:
        return ItemMedicine;
    case ItemLibraryReserveKey: case ItemClassroomKey: case ItemGordonKey: case ItemDrawbridgeKey:
    case ItemPictureCard: case ItemChemical: case ItemGoldMedallion: case ItemSilverMedallion: case ItemRubberBall:
        return ItemKey;
    case ItemFlauros:
        return ItemInspect;
    case ItemFlashlight: case ItemPocketRadio:
        return ItemSwitch;
    case ItemHandgun: case ItemShotgun:
        return ItemWeapon;
    case ItemHandgunBullets: case ItemShotgunShells:
        return ItemAmmo;
    default:
        return ItemInvalid;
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
    if (!inventoryItemKind(id) || !count) return false;
    unsigned index = findSlot(&inventory, id);
    if (index == InventorySlots || count > (unsigned)UINT8_MAX-inventory.slots[index].count) return false;
    inventory.slots[index].id = id;
    inventory.slots[index].count += count;
    return true;
}

// Event_CommonItemTake scales only ammunition boxes. Easy grants at least
// twice the base count, independently of how many endings are unlocked.
bool inventoryCollect(ItemStack item, unsigned multiplier, bool easy)
{
    ItemKind kind = inventoryItemKind(item.id);
    if (!kind) return false;
    if (kind != ItemAmmo) return inventoryAdd(item.id, item.count);
    if (easy && multiplier < 2) multiplier = 2;
    return inventoryAdd(item.id, item.count*multiplier);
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
        if (reachedEnd || !inventoryItemKind(item->id) || !item->count || (seen[item->id/32] & mask))
            return false;
        seen[item->id/32] |= mask;
    }
    return true;
}
