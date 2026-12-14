#include <assert.h>
#include <stdio.h>
#include "inventory.h"

int main(void)
{
    unsigned known = 0, included = 0;
    for (unsigned i = 0; i <= 255; i++) {
        known += inventoryItemKind(i) != ItemInvalid;
        included += inventoryPackaged(i);
        if (!inventoryPackaged(i)) assert(!inventoryAdd(i,1));
    }
    assert(known == 75 && included >= 19);
    assert(!inventoryItemKind(ItemEmpty) && !inventoryItemKind(ItemCutsceneBaby));
    assert(!inventoryItemKind(86) && !inventoryItemKind(111) && !inventoryItemKind(131));
    assert(inventoryItemKind(ItemReceipt) == ItemInspect);
    assert(inventoryItemKind(ItemSteelPipe) == ItemWeapon);
    assert(inventoryItemKind(ItemRifleShells) == ItemAmmo);
    assert(inventoryItemKind(ItemKeyOfAratron) == ItemKey);

    const Inventory unsorted = {.slots = {
        {ItemLibraryReserveKey,1}, {ItemPocketRadio,1}, {ItemFirstAidKit,1}, {ItemHandgunBullets,175}
    }};
    inventoryRestore(&unsorted);
    assert(inventoryAdd(ItemClassroomKey, 1) && inventoryAdd(ItemHandgun, 1));
    assert(inventoryAdd(ItemHandgun, 1) && inventoryAmount(ItemHandgun) == 1);
    assert(inventoryCollect((ItemStack){ItemHandgunBullets, 15}, 6, false));
    assert(inventoryAmount(ItemHandgunBullets) == 200);
    assert(inventoryAdd(ItemFirstAidKit, 100) && inventoryAmount(ItemFirstAidKit) == 100);
    assert(inventoryRemove(ItemHandgunBullets, 200));
    assert(inventoryAdd(ItemFlashlight, 1));
    const ItemId expected[] = {ItemFirstAidKit, ItemHandgun, ItemFlashlight, ItemPocketRadio,
                               ItemClassroomKey, ItemLibraryReserveKey, ItemNone};
    for (unsigned i = 0; i < sizeof expected/sizeof expected[0]; i++)
        assert(inventoryCurrent()->slots[i].id == expected[i]);
    Inventory invalid = *inventoryCurrent();
    assert(inventoryValid(&invalid));
    invalid.slots[1].count = 2;
    assert(!inventoryValid(&invalid));
    invalid.slots[1] = (ItemStack){ItemHandgunBullets, 201};
    assert(!inventoryValid(&invalid));
    assert(!inventoryAdd(ItemNone, 1) && !inventoryRemove(ItemNone, 1));
    puts("Verified menu order after restore, collection, removal, stack caps and invalid slots.");
}
