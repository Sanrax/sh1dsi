#include "game_state.h"
#include <string.h>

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
    while (index && catalog[activeGame.inventory.slots[index-1].id].order > catalog[item.id].order) {
        activeGame.inventory.slots[index] = activeGame.inventory.slots[index-1];
        index--;
    }
    activeGame.inventory.slots[index] = item;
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

unsigned inventoryAmount(ItemId id) { return inventoryStoredAmount(&activeGame.inventory, id); }

bool inventoryStackValid(ItemId id, unsigned count)
{
    return inventoryPackaged(id) && count && count <= limit(id);
}

bool inventoryAdd(ItemId id, unsigned count)
{
    if (!inventoryStackValid(id, count)) return false;
    unsigned index = findSlot(&activeGame.inventory, id);
    if (index == InventorySlots) return false;
    ItemStack *slot = &activeGame.inventory.slots[index];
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
    unsigned index = findSlot(&activeGame.inventory, id);
    if (!count || index == InventorySlots || count > activeGame.inventory.slots[index].count) return false;
    activeGame.inventory.slots[index].count -= count;
    if (!activeGame.inventory.slots[index].count) {
        memmove(activeGame.inventory.slots+index, activeGame.inventory.slots+index+1,
                (InventorySlots-index-1)*sizeof activeGame.inventory.slots[0]);
        activeGame.inventory.slots[InventorySlots-1] = (ItemStack){0};
    }
    return true;
}

const Inventory *inventoryCurrent(void) { return &activeGame.inventory; }
void inventoryRestore(const Inventory *items)
{
    activeGame.inventory = *items;
    for (unsigned i = 1; i < InventorySlots && activeGame.inventory.slots[i].id; i++)
        insert(i, activeGame.inventory.slots[i]);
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
        if (reachedEnd || !inventoryStackValid(item->id, item->count) || (seen[item->id/32] & mask))
            return false;
        seen[item->id/32] |= mask;
    }
    return true;
}
