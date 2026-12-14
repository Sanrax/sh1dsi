// Link field_event.c with function sections and the field_input.h host stub.
#include <assert.h>
#include "field_door.h"
#include "map_discovery.h"
#include "drawbridge.h"
#include "statue.h"
#include "field_audio.h"

static RoomId room;
static TowerPoint facing;
static bool near, accept;
static ItemId used;

RoomId roomCurrent(void) { return room; }
const char *roomAssetName(RoomId id) { return id ? "room" : NULL; }
bool playerFacingMapEdge(int x, int z, unsigned axis, unsigned width)
{
    (void)x; (void)z; (void)axis; (void)width;
    return near;
}
TowerPoint playerFacingTower(void) { return near ? facing : NoTowerPoint; }
bool towerCanPlace(TowerPoint point)
{
    return (point == GoldenSun && inventoryAmount(ItemGoldMedallion)) ||
           (point == SilverMoon && inventoryAmount(ItemSilverMedallion));
}
unsigned towerPlace(const char *dir, TowerPoint point, void (*play)(bool))
{
    (void)dir; (void)play;
    used = point == GoldenSun ? ItemGoldMedallion : ItemSilverMedallion;
    return accept ? 57 : 0;
}
bool fieldDoorUseKey(FieldEventAsset open, ItemId key, FieldInteraction *result)
{
    (void)open; (void)key; (void)result; return false;
}
bool statueStart(void) { used = ItemChemical; return accept; }
bool slotUnlocked(void) { return false; }
bool slotStart(const char *dir) { (void)dir; used = ItemPictureCard; return accept; }
bool drawbridgeStart(bool key) { assert(key); used = ItemDrawbridgeKey; return accept; }
bool roofDrainCanPlug(DrainPoint point) { return point == RubberBallDrain; }
unsigned roofDrainFlags(void) { return 0; }
bool roofDrainStart(const char *dir, DrainPoint point, bool plug)
{
    (void)dir;
    assert(point == RubberBallDrain && plug);
    used = ItemRubberBall;
    return accept;
}
void fieldAudioPlay(int id) { (void)id; }

int main(void)
{
    FILE *file = fopen("interactions.dat", "rb");
    assert(file && fieldEventLoadInteractions(file));
    fclose(file);
    static const struct { RoomId room; ItemId item; TowerPoint tower; } cases[] = {
        {ChemistryLab, ItemChemical, NoTowerPoint}, {OtherworldReception, ItemPictureCard, NoTowerPoint},
        {SchoolRooftop, ItemRubberBall, NoTowerPoint}, {BridgeControl, ItemDrawbridgeKey, NoTowerPoint},
        {Courtyard, ItemGoldMedallion, GoldenSun}, {Courtyard, ItemSilverMedallion, SilverMoon}
    };
    for (unsigned i=0; i<sizeof cases/sizeof cases[0]; i++) {
        room = cases[i].room;
        facing = cases[i].tower;
        ItemId item = cases[i].item;
        ItemId wrong = item == ItemGoldMedallion ? ItemSilverMedallion : ItemGoldMedallion;
        inventoryRestore(&(Inventory){0});
        assert(inventoryAdd(item,1) && inventoryAdd(wrong,1));
        used = ItemNone;
        near = false;
        accept = true;
        assert(!fieldEventUse(".", NULL, item).handled);
        near = true;
        assert(!fieldEventUse(".", NULL, wrong).handled);
        assert(!used && inventoryAmount(item));
        accept = false;
        FieldInteraction failure = fieldEventUse(".", NULL, item);
        assert(used == item && (!failure.handled || failure.error) && inventoryAmount(item));
        accept = true;
        assert(fieldEventUse(".", NULL, item).changed);
        assert(!inventoryAmount(item) && inventoryAmount(wrong));
        assert(!fieldEventUse(".", NULL, item).handled);
        assert(inventoryAdd(item,1) && fieldEventUse(".", NULL, ItemNone).changed);
        assert(!inventoryAmount(item) && inventoryAmount(wrong));
    }
    puts("Verified six puzzle uses, shortcut parity, failed loads, wrong locations and wrong items.");
}
