// Link with glyph.c, inventory.c, map_layout.c, map_discovery.c, map_marks.c
// and field_event.c, firearm.c, weapon.c and melee.c. Use -DTEST_CINEMATIC -DKEY_A=1 -DKEY_SELECT=4 -DKEY_START=8, section GC and the nds.h stub.
#include <assert.h>
#include <nds.h>
enum { KEY_B=2, KEY_UP=64, KEY_DOWN=128, GL_PROJECTION, GL_MODELVIEW, GL_AMBIENT,
       GL_DIFFUSE, TEXTURE_SIZE_64, TEXTURE_SIZE_128, TEXTURE_SIZE_256,
       GL_TEXTURE_COLOR0_TRANSPARENT, GL_RGB16=3, POLY_FORMAT_LIGHT0 };
#define RGB15(r,g,b) ((r)|((g)<<5)|((b)<<10))
unsigned GFX_TEX_FORMAT, GFX_PAL_FORMAT;
uint16_t BG_PALETTE[256];
void glViewport(int,int,int,int);
void glMatrixMode(int);
void glLoadIdentity(void);
void glFrustumf32(int,int,int,int,int,int);
void glTranslatef32(int,int,int);
void glLight(int,int,int,int,int);
void glMaterialf(int,int);
void glRotateYi(int);
void glRotateXi(int);
void glScalef32(int,int,int);
void glNormal(unsigned);
#include "pickup.c"

static unsigned tiles;
static int targetX, targetZ;
static bool radio;
bool uploadFieldTile(unsigned slot, const void *tile, const void *palette)
{
    assert(slot == tiles++ && slot < FieldTiles && tile && palette);
    return true;
}
RoomId roomCurrent(void) { return Cafe; }
bool playerFacingPoint(int x, int z) { return x==targetX && z==targetZ; }
void playerRestorePose(const GameState *p) { assert(p->x==18784 && p->z==1094800 && p->yaw==1024); }
unsigned towerFlags(void) { return 0; }
bool playerStopped(void) { return true; }
bool playerActionDone(PlayerAction action) { (void)action; return false; }
void radioSetEnabled(bool on) { radio = on; }
void roofDrainSetFlags(unsigned value) { (void)value; assert(false); }
void lockerSetFlags(unsigned value) { (void)value; assert(false); }
int gameDifficulty(void) { return DifficultyNormal; }
const Settings *optionsCurrent(void) { static const Settings s={.bulletMultiplier=1}; return &s; }
static FILE *openMap(const char *name) { assert(!strcmp(name,"papermap")); return fopen("papermap.dat","rb"); }

static void take(unsigned slot, bool accept)
{
    const FieldEntry *entry = &field.entries[slot];
    assert(pickupFieldVisible(slot));
    targetX=entry->x;
    targetZ=entry->z;
    pickupStart();
    assert(pickupActive() && field.selected==slot);
    assert(pickupPreviewMap(openMap));
    for (unsigned i=0;i<120;i++) assert(pickupTick(0)==PickupQuiet);
    assert(!pickupFieldVisible(slot));
    if (entry->page) {
        uint16_t pixels[256*192/2];
        drawMapPreview(pixels);
        for (unsigned i=0;i<sizeof pixels/2;i++) assert((pixels[i]&255)>=64 && (pixels[i]>>8)>=64);
    }
    assert(pickupTick(accept ? KEY_A : KEY_B)==(accept ? PickupConfirm : PickupCancel));
    assert(!pickupActive() && pickupFieldVisible(slot)!=accept);
    assert(gameEvent(field.state,entry->flag)==accept);
}

int main(void)
{
    GameState state = {.room=Cafe};
    FILE *file=fopen("cafeitems.dat","rb");
    assert(file && pickupLoadField(file,&state));
    assert(field.count==6 && field.modelCount==5 && tiles==4);
    take(1,false);
    take(1,true);
    take(3,true);
    take(4,false);
    assert(!state.paperMapFlags);
    take(4,true);
    assert(state.paperMapFlags==2 && !gameEvent(&state,43));
    take(0,true);
    take(2,true);
    assert(gameEvent(&state,43) && inventoryAmount(ItemHealthDrink)==2);
    assert(inventoryAmount(ItemFlashlight)==1 && inventoryAmount(ItemKitchenKnife)==1);
    assert(weaponEquipped()==ItemNone);
    targetX=9420; targetZ=1121894;
    pickupStart();
    assert(!pickupActive() && !radio);
    gameSetEvent(&state,48,true);
    take(5,true);
    assert(radio && inventoryAmount(ItemPocketRadio)==1);
    pickupUnloadField();
    rewind(file);
    tiles=0;
    assert(pickupLoadField(file,&state));
    for (unsigned i=0;i<6;i++) assert(!pickupFieldVisible(i));
    pickupUnloadField();
    fclose(file);
    puts("Verified six pickups, map choice, ambush and radio gates, and restored prop visibility.");
}
