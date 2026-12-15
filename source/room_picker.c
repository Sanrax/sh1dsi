#include <nds.h>
#include <stdio.h>
#include "room_picker.h"

typedef struct { RoomSelection entry; const char *name; } RoomChoice;

static const RoomChoice rooms[] = {
    {{MusicRoom, SchoolCorridor}, "Music room"},
    {{SchoolCorridor, MusicRoom}, "Music room corridor"},
    {{EastCorridor, SchoolCorridor}, "School 2F east hall"},
    {{UpperNorthHall, EastCorridor}, "School 2F north hall"},
    {{ChemistryLab, UpperNorthHall}, "Chemistry lab"},
    {{EquipmentRoom, UpperNorthHall}, "Equipment room"},
    {{FirstFloor, EastCorridor}, "School 1F stair landing"},
    {{SouthHall, FirstFloor}, "School 1F south hall"},
    {{Infirmary, SouthHall}, "Infirmary / notebook"},
    {{Courtyard, SouthHall}, "School courtyard"},
    {{NorthHall, Courtyard}, "School 1F north hall"},
    {{BasementStair, FirstFloor}, "Basement stairs"},
    {{BoilerRoom, BasementStair}, "Boiler room"},
    {{ClockTower, Courtyard}, "Clock tower"},
    {{TowerPassage, ClockTower}, "Underground passage"},
    {{FarClockTower, TowerPassage}, "Far clock tower"},
    {{OtherworldCourtyard, OtherworldNorthHall}, "OW courtyard (X intro)"},
    {{OtherworldNorthHall, OtherworldCourtyard}, "OW 1F north hall"},
    {{OtherworldLobby, OtherworldNorthHall}, "OW lobby"},
    {{OtherworldSideHall, OtherworldNorthHall}, "OW side hall"},
    {{OtherworldStorage, OtherworldNorthHall}, "OW storage room"},
    {{OtherworldEastHall, OtherworldSideHall}, "OW 1F east hall"},
    {{OtherworldEastLanding, OtherworldUpperEastHall}, "OW 1F east stair landing"},
    {{OtherworldUpperEastHall, OtherworldEastLanding}, "OW 2F east stair hall"},
    {{NorthClassroom, OtherworldEastHall}, "OW north classroom"},
    {{SouthClassroom, NorthClassroom}, "OW south classroom"},
    {{OtherworldSouthHall, OtherworldEastHall}, "OW 1F south hall"},
    {{OtherworldReception, OtherworldSouthHall}, "OW reception"},
    {{OtherworldWestHall, OtherworldReception}, "OW 1F west hall"},
    {{OtherworldRestroom, OtherworldUpperWestHall}, "OW restroom via 2F"},
    {{TeachersSouth, OtherworldWestHall}, "OW south teachers' room"},
    {{TeachersNorth, TeachersSouth}, "OW north teachers' room"},
    {{OtherworldUpperWestHall, OtherworldWestHall}, "OW 2F west hall"},
    {{OtherworldUpperNorthHall, OtherworldUpperWestHall}, "OW 2F north hall"},
    {{OtherworldUpperSouthHall, OtherworldUpperWestHall}, "OW 2F south hall"},
    {{OtherworldLockerRoom, OtherworldUpperSouthHall}, "OW locker room"},
    {{OtherworldWestClassroomNorth, OtherworldUpperWestHall}, "OW 2F west north class"},
    {{OtherworldWestClassroomSouth, OtherworldWestClassroomNorth}, "OW 2F west south class"},
    {{OtherworldUpperRestroom, OtherworldWestHall}, "OW restroom via 1F"},
    {{RoofStairs, OtherworldUpperWestHall}, "OW roof stairs"},
    {{SchoolRooftop, RoofStairs}, "OW rooftop"},
    {{OtherworldLibraryReserve, OtherworldUpperNorthHall}, "OW Library Reserve"},
    {{OtherworldLibrary, OtherworldLibraryReserve}, "OW library"},
    {{OtherworldEastClassroomNorth, OtherworldUpperEastHall}, "OW 2F east north class"},
    {{OtherworldEastClassroomSouth, OtherworldEastClassroomNorth}, "OW 2F east south class"},
    {{OtherworldBasementStair, OtherworldEastLanding}, "OW basement stairs"},
    {{OtherworldBasementStorage, OtherworldBasementStair}, "OW basement storage"},
    {{OtherworldBoilerRoom, OtherworldBasementStair}, "OW boiler room"},
    {{OtherworldMensRestroom, OtherworldWestHall}, "OW men's restroom"},
    {{SplitHeadArena, OtherworldBoilerRoom}, "Split Head arena"},
    {{BoilerRoom, SplitHeadArena}, "Restored boiler (X film)"},
    {{FirstFloor, BasementStair}, "Church bell at 1F stairs"},
    {{SchoolLobby, SouthHall}, "School lobby"},
    {{SchoolStreet, SchoolLobby}, "Old Town school grounds"},
    {{SchoolStreet, SchoolStreet}, "Gordon alley gate"},
    {{GordonYard, SchoolStreet}, "K. Gordon yard"},
    {{GordonHouse, GordonYard}, "K. Gordon house"},
    {{BalkanChurch, SchoolStreet}, "Balkan Church"},
    {{BalkanChurch, BalkanChurch}, "Church dialogue (X film)"},
    {{BridgeControl, SchoolStreet}, "Orridge Bridge controls"},
    {{SchoolEastClassSouth, FirstFloor}, "School 1F SE classroom"},
    {{SchoolEastClassNorth, FirstFloor}, "School 1F NE classroom"},
    {{SchoolLockerRoom, SchoolCorridor}, "School locker room"},
    {{OtherworldInfirmary, OtherworldSouthHall}, "OW infirmary"},
    {{OtherworldEntrance, OtherworldSouthHall}, "OW entrance"},
    {{SchoolUpperEastClassSouth, EastCorridor}, "School 2F SE classroom"},
    {{SchoolUpperEastClassNorth, EastCorridor}, "School 2F NE classroom"},
    {{SchoolLibrary, EastCorridor}, "School library"},
    {{SchoolLibraryReserve, SchoolLibrary}, "School library reserve"},
    {{SchoolUpperWestClassSouth, SchoolUpperWestHall}, "School 2F SW classroom"},
    {{SchoolUpperWestClassNorth, SchoolUpperWestHall}, "School 2F NW classroom"},
    {{SchoolRearHall, NorthHall}, "School rear hall"},
    {{SchoolReception, SouthHall}, "School reception"},
    {{SchoolRestroom, SchoolWestHall}, "School 1F restroom"},
    {{SchoolMensRestroom, SchoolWestHall}, "School 1F men's restroom"},
    {{SchoolUpperRestroom, SchoolUpperWestHall}, "School 2F restroom"},
    {{SchoolUpperMensRestroom, SchoolUpperWestHall}, "School 2F men's restroom"},
    {{SchoolWestHall, NorthHall}, "School 1F west hall"},
    {{SchoolUpperWestHall, UpperNorthHall}, "School 2F west hall"},
    {{OtherworldUpperMensRestroom, OtherworldUpperWestHall}, "OW 2F men's restroom"}
};

enum { RoomCount = sizeof rooms/sizeof rooms[0], Rows = 16 };

bool roomPicker(RoomId current, RoomSelection *selected)
{
    static PrintConsole screen;
    videoSetModeSub(MODE_0_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    consoleInit(&screen, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, false, true);
    consoleSelect(&screen);
    setBrightness(2, 0);
    static unsigned lastEntry;
    unsigned cursor = lastEntry;
    if (rooms[cursor].entry.room != current) {
        for (unsigned i = 0; i < RoomCount; i++) {
            if (rooms[i].entry.room == current) {
                cursor = i;
                break;
            }
        }
    }
    unsigned top = cursor / Rows * Rows;
    bool redraw = true, load = false;
    for (;;) {
        if (redraw) {
            consoleClear();
            printf("Silent Hill room inspector\n");
            printf("Room %u of %u\n\n", cursor+1, RoomCount);
            for (unsigned i = top; i < top+Rows && i < RoomCount; i++)
                printf("%c %s\n", i == cursor ? '>' : ' ', rooms[i].name);
            printf("\x1b[20;0HUp/Down room  L/R page\nA load   B close");
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned pressed = keysDown();
        if (pressed & (KEY_A | KEY_B | KEY_X)) {
            load = pressed & (KEY_A | KEY_X);
            if (load) {
                *selected = rooms[cursor].entry;
                selected->replay = (pressed & KEY_X) != 0;
            }
            break;
        }
        unsigned previous = cursor;
        if (pressed & KEY_UP) cursor = (cursor+RoomCount-1)%RoomCount;
        else if (pressed & KEY_DOWN) cursor = (cursor+1)%RoomCount;
        else if (pressed & KEY_L) cursor = cursor < Rows ? 0 : cursor-Rows;
        else if (pressed & KEY_R) cursor = cursor+Rows < RoomCount ? cursor+Rows : RoomCount-1;
        top = cursor / Rows * Rows;
        redraw = cursor != previous;
    }
    setBrightness(2, -16);
    if (load) lastEntry = cursor;
    return load;
}
