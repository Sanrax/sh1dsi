// Run in an empty directory against production checkpoint.c and inventory.c.
#include "checkpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void writePrefix(const char *name, const uint8_t *data, unsigned bytes)
{
    FILE *file = fopen(name, "wb");
    assert(file && fwrite(data, 1, bytes, file) == bytes && !fclose(file));
}

int main(void)
{
    Settings out, fresh = settingsDefaults(0);
    assert(settingsRead(".", &out) == SlotEmpty && !memcmp(&fresh, &out, sizeof out));
    assert(fresh.autoAim && !fresh.weaponSwitch && fresh.brightness==3 && !fresh.autoLoad);
    assert(fresh.bgm==16 && fresh.se==16 && fresh.bulletMultiplier==1 && fresh.blood==BloodNormal);
    assert(settingsWrite(".", &fresh));
    Settings changed = {.brightness=7,.controller=2,.autoLoad=1,.mono=1,.bgm=8,.se=0,
        .weaponSwitch=1,.blood=BloodViolet,.reverseView=1,.reverseRetreat=1,.reverseRun=1,
        .autoAim=0,.selfView=1,.bulletMultiplier=6,.endings=31};
    assert(settingsWrite(".", &changed));
    assert(settingsRead(".", &out)==SlotReady && !memcmp(&out,&changed,sizeof out));
    FILE *file = fopen("optionsb.sav","rb");
    uint8_t data[33];
    assert(file && fread(data,1,sizeof data,file)==32 && !fclose(file));
    assert(!memcmp(data,"SHOP",4));
    data[32]=0;
    for (unsigned n=0; n<=33; n++) {
        if (n==32) continue;
        writePrefix("optionsb.sav",data,n);
        assert(settingsRead(".", &out)==SlotReady && !memcmp(&out,&fresh,sizeof out));
    }
    for (unsigned n=0; n<32; n++) {
        data[n]^=1;
        writePrefix("optionsb.sav",data,32);
        assert(settingsRead(".", &out)==SlotReady && !memcmp(&out,&fresh,sizeof out));
        data[n]^=1;
    }
    writePrefix("optionsa.sav",data,1);
    assert(settingsRead(".", &out)==SlotDamaged && !memcmp(&fresh,&out,sizeof out));
    for (unsigned i=0; i<sizeof fresh; i++) {
        Settings bad = fresh;
        ((uint8_t *)&bad)[i]=255;
        assert(!settingsWrite(".", &bad));
    }
    for (unsigned mask=0; mask<32; mask++) {
        Settings current = settingsDefaults(mask);
        unsigned limit = 1;
        for (unsigned i=0; i<5; i++) limit += !!(mask & (1u<<i));
        assert(current.endings==mask && settingsBulletLimit(mask)==limit);
        for (unsigned view=0; view<=1; view++) for (unsigned mult=0; mult<=7; mult++) {
            current.selfView = view;
            current.bulletMultiplier = mult;
            bool permitted = (!view || mask) && mult && mult<=limit;
            assert(settingsWrite(".", &current)==permitted);
            if (permitted)
                assert(settingsRead(".",&out)==SlotReady && !memcmp(&out,&current,sizeof out));
        }
    }
    GameState untouched;
    for (unsigned i=0; i<SaveSlots; i++) assert(checkpointRead(".",i,&untouched)==SlotEmpty);
    puts("Verified settings recovery, defaults, invalid fields and all 32 ending masks.");
}
