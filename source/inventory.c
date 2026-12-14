#include "inventory.h"
#include <string.h>

static Inventory inventory;

typedef struct { uint8_t kind, order, packaged; } ItemInfo;
static const ItemInfo catalog[256] = {
#define ITEM(name, id, kind, order, packaged) [Item##name] = {Item##kind, order, packaged},
#include "item_catalog.def"
#undef ITEM
};

ItemKind inventoryItemKind(ItemId id)
{
    return (unsigned)id <= UINT8_MAX ? catalog[id].kind : ItemInvalid;
}

bool inventoryPackaged(ItemId id)
{
    return (unsigned)id <= UINT8_MAX && catalog[id].packaged;
}

static unsigned limit(ItemId id)
{
    ItemKind kind = inventoryItemKind(id);
    return kind == ItemMedicine ? 100 : kind == ItemAmmo ? 200 : 1;
}

// Keep the original menu order without sorting all 40 slots on each pickup.
static void insert(unsigned index, ItemStack item)
{
    while (index && catalog[inventory.slots[index-1].id].order > catalog[item.id].order) {
        inventory.slots[index] = inventory.slots[index-1];
        index--;
    }
    inventory.slots[index] = item;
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
    if (!inventoryPackaged(id) || !count || count > limit(id)) return false;
    unsigned index = findSlot(&inventory, id);
    if (index == InventorySlots) return false;
    ItemStack *slot = &inventory.slots[index];
    if (slot->id) {
        unsigned total = slot->count+count;
        slot->count = total > limit(id) ? limit(id) : total;
    } else insert(index, (ItemStack){id, count});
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
    if (!multiplier || multiplier > 6) return false;
    unsigned total = item.count*multiplier;
    return inventoryAdd(item.id, total > limit(item.id) ? limit(item.id) : total);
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
void inventoryRestore(const Inventory *items)
{
    inventory = *items;
    for (unsigned i = 1; i < InventorySlots && inventory.slots[i].id; i++)
        insert(i, inventory.slots[i]);
}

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
        if (reachedEnd || !inventoryPackaged(item->id) || !item->count ||
            item->count > limit(item->id) || (seen[item->id/32] & mask))
            return false;
        seen[item->id/32] |= mask;
    }
    return true;
}
