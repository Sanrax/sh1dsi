#include "map_layout.h"
#include "map_discovery.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>

bool arenaCleared(void) { return false; }
int sinLerp(int a) { return lround(4096*sin(a*6.283185307179586/32768)); }
int cosLerp(int a) { return sinLerp(a+8192); }

static void verifyVisits(void)
{
    FILE *f = fopen("interactions.dat","rb");
    uint16_t points;
    uint32_t count;
    assert(f && !fseek(f, 6, SEEK_SET) && fread(&points, 2, 1, f) == 1);
    assert(fread(&count, 4, 1, f) == 1 && count == 28);
    long start = 12+points*12;
    assert(!fseek(f, start, SEEK_SET) && mapLoadVisits(f, count) && fgetc(f) == EOF);
    for (unsigned i=0; i<count; i++) {
        struct {int x,z; uint16_t required,flag; uint8_t map,trigger,w,h;} v;
        assert(!fseek(f, start+i*16, SEEK_SET) && fread(&v, 16, 1, f) == 1);
        const RoomId rooms[] = {[0]=OpeningStreet,[4]=MusicRoom,[5]=OtherworldCourtyard,[6]=SchoolRooftop,[10]=SchoolStreet};
        GameState state = {.room = rooms[v.map], .x=v.x, .z=v.z};
        if (v.required) gameSetEvent(&state, v.required, true);
        for (int tick=0; tick<3; tick++) mapDiscover(&state);
        assert(gameEvent(&state, v.flag));
    }
    fclose(f);
    GameState visit = {.room=MusicRoom, .x=-408780+12*1024+1, .z=83968};
    mapDiscover(&visit);
    assert(!gameEvent(&visit,1270));
    visit.x--;
    mapDiscover(&visit);
    assert(gameEvent(&visit,1270) && !gameEvent(&visit,1268));
    visit.schoolFlags = GordonDoorUnlocked | DrawbridgeLowered | GordonAddressMarked;
    visit.campaignFlags = ChurchMarked;
    mapStoryMarks(&visit);
    assert(gameEvent(&visit,914) && gameEvent(&visit,926) && gameEvent(&visit,932) &&
           !gameEvent(&visit,923) && !gameEvent(&visit,924));
    gameSetEvent(&visit,922,true);
    mapStoryMarks(&visit);
    assert(gameEvent(&visit,923) && gameEvent(&visit,924));
}

int main(void)
{
    verifyVisits();
    FILE *file = fopen("papermap.dat","rb");
    MapLayout layout;
    assert(mapLayoutRead(file, &layout));
    MapArt original, marked;
    GameState state={0};
    unsigned layers=0;
    for (int i=1;i<PaperLimit;i++) {
        PageInfo *page = &layout.pages[i];
        if (!page->sheet) continue;
        assert(mapReadSheet(file, page, &state, &original));
        uint32_t count;
        assert(!fseek(file,page->marks+4,SEEK_SET) && fread(&count,4,1,file)==1);
        for (unsigned j=0; j<count; j++) {
            struct {uint16_t flag; int8_t x,y; uint8_t u,v,w,h;} mark;
            assert(!fseek(file,page->marks+8+j*8,SEEK_SET) && fread(&mark,8,1,file)==1);
            gameSetEvent(&state,mark.flag,true);
            assert(mapReadSheet(file,page,&state,&marked));
            unsigned changes=0;
            for (int y=0;y<MapRows;y++) for (int x=0;x<MapColumns;x++) {
                if (original.pixels[y][x] == marked.pixels[y][x]) continue;
                int col=x-160-2*mark.x, row=(2*y+1)*240/MapRows-240-2*mark.y;
                assert(col>=0 && col<mark.w && row>=0 && row<mark.h && marked.pixels[y][x]<MapColors);
                changes++;
            }
            assert(changes);
            gameSetEvent(&state,mark.flag,false);
            layers++;
        }
        assert(mapReadSheet(file,page,&state,&marked) && !memcmp(original.pixels,marked.pixels,sizeof marked.pixels));
        // Live additions must never darken the same mark twice.
        for (unsigned j=0; j<original.count; j++) {
            gameSetEvent(&state,original.pending[j].flag,true);
            assert(mapApplyMarks(&marked,&state));
            assert(!mapApplyMarks(&marked,&state));
            assert(marked.count == original.count-1-j);
        }
        assert(mapReadSheet(file,page,&state,&original));
        assert(!memcmp(original.pixels,marked.pixels,sizeof marked.pixels));
        memset(state.eventFlags,0,sizeof state.eventFlags);
    }
    assert(layers==193);
    fclose(file);
    printf("Verified %u isolated stamps and 28 discovery triggers.\n",layers);
}
