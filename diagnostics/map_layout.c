#include "map_layout.h"
#include "room_catalog.h"
#include <assert.h>
#include <limits.h>

static bool restored;
bool arenaCleared(void) { return restored; }

static void check(MapLayout *map, RoomId room, int x, int z, int u, int v, int yaw)
{
    MapPosition marker;
    GameState pose = {.room=room, .x=x, .z=z, .yaw=1024};
    assert(mapProject(map, &pose, &marker));
    assert(marker.x == u && marker.y == v && marker.yaw == yaw);
}

int main(void)
{
    FILE *file = fopen("papermap.dat", "rb");
    MapLayout map;
    assert(mapLayoutRead(file, &map));
    fclose(file);
    assert(map.sheets == 5);
    GameState game = {0};
    assert(!mapOwned(&map, game.paperMapFlags, PaperGround));
    mapCollect(&game, PaperGround);
    assert(!mapOwned(&map, game.paperMapFlags, PaperTown));
    mapCollect(&game, PaperTown);
    assert(game.paperMapFlags == 0x1fe2);
    for (unsigned i=0; i<=PaperLimit; i++) {
        bool shipped = i == PaperTown || (i >= PaperBasement && i <= PaperAltRoof);
        assert(mapOwned(&map, game.paperMapFlags, i) == shipped);
        if (!shipped || i == PaperTown) continue;
        unsigned level = (i-PaperBasement)%4;
        assert(map.pages[i].sheet == 2+level);
        assert(map.pages[i].above == (level < 3 ? i+1 : 0));
        assert(map.pages[i].below == (level ? i-1 : 0));
    }
    for (unsigned i=0; i<roomIdLimit; i++) {
        bool mapped = roomDescription(i) && roomOverlay(i) != Map0S00 && i != ClockTower && i != FarClockTower &&
                      i != TowerPassage && i != SplitHeadArena;
        assert(mapOwned(&map, game.paperMapFlags, mapRoomPage(i)) == mapped);
    }
    assert(mapRoomPage(MusicRoom) == PaperUpper && mapRoomPage(RoofStairs) == PaperAltRoof);
    assert(mapRoomPage(OtherworldBoilerRoom) == PaperAltBasement);
    assert(!mapRoomPage(UINT_MAX));
    check(&map, MusicRoom, -409605,81765,159,202,1024);
    check(&map, BridgeControl, -60*4096,340*4096,276,167,1024);
    check(&map, GordonHouse, 140*4096,300*4096,102,193,1024);
    check(&map, Cafe, 18784,1094800,193,92,1024);
    check(&map, BalkanChurch, 0,0,198,170,3072);
    check(&map, SchoolStreet, -240*4096,20*4096,59,111,1024);
    check(&map, SchoolCorridor, -40*4096,20*4096,132,200,3072);
    check(&map, SchoolCorridor, 0,-20*4096,293,77,1024);
    check(&map, SchoolCorridor, 20*4096,0,225,85,1024);
    restored = true;
    assert(mapRoomPage(BoilerRoom) == PaperBasement && mapRoomPage(FirstFloor) == PaperGround);
    MapPosition marker;
    game.room = MusicRoom;
    game.x = INT_MIN;
    assert(!mapProject(&map, &game, &marker));
    for (size_t n=0; n<=sizeof map; n++) {
        MapLayout partial;
        FILE *tmp = tmpfile();
        assert(tmp && fwrite(&map, 1, n, tmp) == n);
        rewind(tmp);
        assert(mapLayoutRead(tmp, &partial) == (n == sizeof map));
        fclose(tmp);
    }
    puts("Verified map ownership, floor links, hidden areas, cell edges, yaw and truncated map headers.");
}
