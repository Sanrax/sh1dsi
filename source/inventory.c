#include "inventory.h"
#include <string.h>

static Inventory inventory;

const ItemInfo *inventoryItemInfo(ItemId id)
{
    static const ItemInfo items[] = {
        [ItemHealthDrink] = {"Health Drink", "Restores 40 HP.", ItemMedicine},
        [ItemFirstAidKit] = {"First Aid Kit", "Restores 80 HP.", ItemMedicine},
        [ItemAmpoule] = {"Ampoule", "Fully heals. Recovery continues\nfor five minutes.", ItemMedicine},
        [ItemLibraryReserveKey] = {"Library Reserve Key", "Opens the Library Reserve.", ItemKey},
        [ItemClassroomKey] = {"Classroom Key", "Opens the upstairs classroom.", ItemKey},
        [ItemGordonKey] = {"K. Gordon Key", "Opens the back door of the\nGordon house.", ItemKey},
        [ItemDrawbridgeKey] = {"Drawbridge Key", "Powers the drawbridge controls.", ItemKey},
        [ItemPictureCard] = {"Picture Card", "A card with a picture of a key.", ItemKey},
        [ItemChemical] = {"Chemical", "A bottle of strong acid.", ItemKey},
        [ItemGoldMedallion] = {"Gold Medallion", "A medallion with a sun design.", ItemKey},
        [ItemSilverMedallion] = {"Silver Medallion", "A medallion with a moon design.", ItemKey},
        [ItemRubberBall] = {"Rubber Ball", "Small enough to plug a drain.", ItemKey},
        [ItemFlauros] = {"Flauros", "A triangular object from Dahlia.", ItemInspect},
        [ItemPocketRadio] = {"Pocket Radio", "Emits static when monsters\nare nearby.", ItemSwitch},
        [ItemHandgun] = {"Handgun", "Holds up to 15 rounds.", ItemWeapon},
        [ItemShotgun] = {"Shotgun", "Holds up to six shells.", ItemWeapon},
        [ItemHandgunBullets] = {"Handgun Bullets", "Ammunition for a handgun.", ItemAmmo},
        [ItemShotgunShells] = {"Shotgun Shells", "Ammunition for the shotgun.", ItemAmmo},
    };
    return (unsigned)id < sizeof items/sizeof items[0] && items[id].name ? &items[id] : NULL;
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
    if (!inventoryItemInfo(id) || !count) return false;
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
    const ItemInfo *info = inventoryItemInfo(item.id);
    if (!info) return false;
    if (info->kind != ItemAmmo) return inventoryAdd(item.id, item.count);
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
        if (reachedEnd || !inventoryItemInfo(item->id) || !item->count || (seen[item->id/32] & mask))
            return false;
        seen[item->id/32] |= mask;
    }
    return true;
}
