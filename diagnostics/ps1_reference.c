// Read the USA 1.1 game's render-buffer index once per emulated VBlank.
// Link to the software Beetle PSX libretro core. See diagnostics/README.md.
#include <libretro.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SysWork = 0xb9fc0, GameWork = 0xbc728, ActiveBuffer = 0xb9fb8,
    UncappedVBlanks = 0xb5c38, MenuState = 0xa9a74, MenuEntry = 0xa9a78,
    EventParam = 0xa9a14, PianoCursorX = 0xdd588, PianoMatched = 0xdd590
};

static const char *systemDir, *saveDir;
static uint16_t buttons;
static enum retro_pixel_format pixelFormat;
static const char *captureName;

static void logMessage(enum retro_log_level level, const char *format, ...)
{
    (void)level;
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
}

static bool environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *var = data;
        if (strcmp(var->key, "beetle_psx_cd_access_method") || !getenv("SH_PSX_PRECACHE"))
            return false;
        var->value = "precache";
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *(const char **)data = systemDir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = saveDir;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = logMessage;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        pixelFormat = *(enum retro_pixel_format *)data;
        return true;
    default:
        return false;
    }
}

static void video(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!captureName || !data) return;
    FILE *f = fopen(captureName, "wb");
    if (!f) { perror(captureName); exit(1); }
    fprintf(f, "P6\n%u %u\n255\n", width, height);
    for (unsigned y = 0; y < height; y++) {
        const uint8_t *row = (const uint8_t *)data + pitch*y;
        for (unsigned x = 0; x < width; x++) {
            uint8_t rgb[3];
            if (pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888) {
                uint32_t c;
                memcpy(&c, row + x*4, 4);
                rgb[0] = c >> 16;
                rgb[1] = c >> 8;
                rgb[2] = c;
            } else {
                uint16_t c;
                memcpy(&c, row + x*2, 2);
                bool six = pixelFormat == RETRO_PIXEL_FORMAT_RGB565;
                rgb[0] = ((c >> (six ? 11 : 10)) & 31) * 255 / 31;
                rgb[1] = ((c >> 5) & (six ? 63 : 31)) * 255 / (six ? 63 : 31);
                rgb[2] = (c & 31) * 255 / 31;
            }
            if (fwrite(rgb, 3, 1, f) != 1) { perror(captureName); exit(1); }
        }
    }
    if (fclose(f)) { perror(captureName); exit(1); }
    captureName = NULL;
}

static void audio(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t batch(const int16_t *data, size_t n) { (void)data; return n; }
static void poll(void) {}
static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    return !port && device == RETRO_DEVICE_JOYPAD && id < 16 && (buttons & (1u << id));
}

static int32_t word(const uint8_t *ram, unsigned offset)
{
    int32_t value;
    memcpy(&value, ram + offset, 4);
    return value;
}

static void sampleCameraRoad(const uint8_t *ram, unsigned frame, unsigned map, unsigned room)
{
    const unsigned vcWork = 0xb9cd0;
    int roads = word(ram, vcWork+4);
    int road = word(ram, vcWork+0x2b8);
    if ((unsigned)roads != 0x800c9948) return;
    int offset = road-roads;
    int index = offset >= 0 && offset < 100*24 && !(offset%24) ? offset/24 : -1;
    fprintf(stderr, "vc %u %u %u %d %d %d %u %d %d %d %d %d %d %d %d %d %d\n",
            frame, map, room, word(ram, vcWork+0x114), word(ram, vcWork+0x11c),
            (int16_t)word(ram, vcWork+0x140), !!word(ram, vcWork+0x2dc), index,
            word(ram, vcWork+0x50), word(ram, vcWork+0x54), word(ram, vcWork+0x58),
            word(ram, vcWork+0x7c), word(ram, vcWork+0x80), word(ram, vcWork+0x84),
            word(ram, vcWork+0x124), word(ram, vcWork+0x120), (int16_t)word(ram, vcWork+0x144));
    fprintf(stderr, "vcm %u %d %d %d %d %d %d %d %d %d %d %d %u\n", frame, index,
            word(ram, vcWork+0x50), word(ram, vcWork+0x54), word(ram, vcWork+0x58),
            word(ram, vcWork+0x44), word(ram, vcWork+0x48), word(ram, vcWork+0x4c),
            word(ram, vcWork+0x60), word(ram, vcWork+0x64), word(ram, vcWork+0x68),
            word(ram, 0xb5cc0), !!ram[vcWork+0x10]);
    fprintf(stderr, "vcp %u %d %d %d %d %d %d %d %d\n", frame,
            word(ram, vcWork+0x8), word(ram, vcWork+0x118), word(ram, vcWork+0x13c),
            (int16_t)word(ram, vcWork+0x142), (int16_t)word(ram, vcWork+0xfe),
            word(ram, vcWork+0x6c), (int16_t)word(ram, vcWork+0x8e),
            (int16_t)word(ram, vcWork+0x90));
    fprintf(stderr, "vca %u %d %d %d %d %d %d\n", frame,
            (int16_t)word(ram, vcWork+0xb8), (int16_t)word(ram, vcWork+0xba),
            (int16_t)word(ram, vcWork+0xc0), (int16_t)word(ram, vcWork+0xc2),
            (int16_t)word(ram, vcWork+0x2e), (int16_t)word(ram, vcWork+0x2c));

    if (getenv("SH_CAMERA_HEAD")) {
        const unsigned player = SysWork+0x4c, head = SysWork+0x890+80*2+36;
        fprintf(stderr, "vch %u %u %d %u %d %d %d %d %d %d", frame, ram[player+4],
                (int16_t)word(ram,player+38), !!word(ram,vcWork+0x2dc), word(ram,vcWork+0x2e0),
                word(ram,vcWork+0x130), word(ram,vcWork+0x134), word(ram,vcWork+0x138),
                (int16_t)word(ram,vcWork+0x8c), (int16_t)word(ram,vcWork+0x92));
        for (unsigned n = 0; n < 9; n++) fprintf(stderr, " %d", (int16_t)word(ram,head+2*n));
        fputc('\n',stderr);
    }
}


static void samplePlayer(const uint8_t *ram, const char *view)
{
    // USA g_SysWork.playerWork / playerBoneCoords and vcWork.
    const unsigned camera = 0xb9cd0, player = SysWork + 0x4c;
    fprintf(stderr, "%s projection %d eye %d %d %d look %d %d %d pose %d %d\n",
            view, (int16_t)word(ram, camera + 0x30),
            word(ram, camera+0x50), word(ram, camera+0x54), word(ram, camera+0x58),
            word(ram, camera+0x7c), word(ram, camera+0x80), word(ram, camera+0x84),
            word(ram, player+8), word(ram, player+0x128+8));
    fprintf(stderr, "%s player XZ %d %d yaw %d\n", view, word(ram, player+0x18),
            word(ram, player+0x20), word(ram, player+0x26) & 4095);
    for (unsigned bone = 0; bone < 18; bone++) {
        unsigned matrix = SysWork + 0x890 + 80*bone + 4;
        fprintf(stderr, "%s bone %u", view, bone);
        for (unsigned i = 0; i < 9; i++)
            fprintf(stderr, " %d", (int16_t)word(ram, matrix + 2*i));
        for (unsigned i = 0; i < 3; i++)
            fprintf(stderr, " %d", word(ram, matrix + 20 + 4*i));
        fputc('\n', stderr);
    }
}

static void seedSchool(uint8_t *ram)
{
    // Private Continue slot only. The game runs its own loader and event code.
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0xa4] = 4;
    slot[0xa5] = 39;
    slot[0x168 + 71/8] |= 1u << (71%8);
    int32_t health = 100 * 4096, x = -100 * 4096, z = 81510;
    int16_t rot = 1024;
    memcpy(slot + 0x240, &health, 4);
    memcpy(slot + 0x244, &x, 4);
    memcpy(slot + 0x248, &rot, 2);
    memcpy(slot + 0x24c, &z, 4);
    ram[MenuEntry] = 1;
}

static void seedObstacle(uint8_t *ram, unsigned number)
{
    static const struct { unsigned room; int32_t x, z; int16_t yaw; } cases[] = {
        {12, 441000, 201113, 3072}, // West double door on the first floor.
        {12, 442000, 253500, 3072}, // Recess on the western wall.
        {13, 599712, 82700, 0},    // North wall lockers in the southern hall.
        {13, 591462, 80600, 2048}, // Infirmary door approach.
    };
    uint8_t *slot = ram + GameWork+0x90;
    slot[0xa4] = 3;
    slot[0xa5] = cases[number].room;
    int32_t health = 100*4096;
    memcpy(slot+0x240,&health,4);
    memcpy(slot+0x244,&cases[number].x,4);
    memcpy(slot+0x248,&cases[number].yaw,2);
    memcpy(slot+0x24c,&cases[number].z,4);
    ram[MenuEntry]=1;
}

static void seedCourtyard(uint8_t *ram)
{
    // Continue in the south hall with the piano and latch already solved.
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0] = 98;
    slot[1] = 1;
    slot[0xa4] = 3;
    slot[0xa5] = 13;
    slot[0xab] = 1;
    slot[0x168+70/8] |= 1u << (70%8);
    slot[0x168+71/8] |= 1u << (71%8);
    slot[0x168+1079/8] |= 1u << (1079%8);
    int32_t health = 100*4096, x = 573440, z = 91800;
    int16_t yaw = 0;
    memcpy(slot+0x240, &health, 4);
    memcpy(slot+0x244, &x, 4);
    memcpy(slot+0x248, &yaw, 2);
    memcpy(slot+0x24c, &z, 4);
    ram[MenuEntry] = 1;
}

static void sampleSchoolEnvironment(const uint8_t *ram)
{
    unsigned env = SysWork+0x2388+0x154;
    fprintf(stderr, "School fog mode %u distance %d RGB %u %u %u light %d\n",
            ram[env+14], word(ram,env+16), ram[env+20],ram[env+21],ram[env+22],
            (int16_t)word(ram,env+6));
    unsigned render = 0xc4168;
    fprintf(stderr, "School render light mode %u fog %u at %d..%d RGB %u %u %u brightness %d light %d\n",
            ram[render], ram[render+1], word(ram,render+12), word(ram,render+16),
            ram[render+28], ram[render+29], ram[render+30], word(ram,render+8), word(ram,render+32));
}

static bool courtyardInput(const uint8_t *ram, unsigned frame)
{
    static unsigned age, outside, returnAge;
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    if (save[0xa4] != 3) return false;
    if (save[0] != 98 || save[1] != 1 || !(save[0x168+1079/8] & (1u << (1079%8)))) exit(1);
    unsigned room = save[0xa5];
    const unsigned p = SysWork+0x4c;
    int x = word(ram,p+24), y = word(ram,p+28), z = word(ram,p+32), yaw = word(ram,p+38)&4095;
    if (room == 13 && !outside) {
        if (++age > 120)
            buttons = z < 93350 ? 1u << RETRO_DEVICE_ID_JOYPAD_UP :
                      frame%30 < 4 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
        return false;
    }
    if (room == 13) {
        if (++returnAge == 1) {
            if (x != 573440 || y || z != 93389 || yaw != 2048) exit(1);
            fprintf(stderr,"Courtyard return %u at frame %u XYZ %d %d %d yaw %d\n",room,frame,x,y,z,yaw);
        }
        if (returnAge == 120) {
            captureName = "reference-courtyard-return.ppm";
            samplePlayer(ram, "courtyard-return");
            sampleSchoolEnvironment(ram);
        }
        if (getenv("SH_SOUTH_HALL_RETURN_WALK")) {
            if (returnAge > 125 && returnAge < 225) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            else if (returnAge >= 230 && returnAge < 280) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
            return returnAge > 340 && captureName == NULL;
        }
        return returnAge > 120 && captureName == NULL;
    }
    outside++;
    if (room != 23) exit(1);
    if (outside == 1) {
        if (x != -80691 || y != -2464 || z != -280576 || yaw) exit(1);
        fprintf(stderr,"Courtyard entry %u at frame %u XYZ %d %d %d yaw %d\n",room,frame,x,y,z,yaw);
    }
    if (outside == 120 || outside == 300) {
        samplePlayer(ram, outside == 120 ? "courtyard-entry" : "courtyard-walk");
        sampleSchoolEnvironment(ram);
        captureName = outside == 120 ? "reference-courtyard-entry.ppm" : "reference-courtyard-walk.ppm";
    }
    if (outside % 30 == 0)
        fprintf(stderr,"Courtyard age %u room %u XYZ %d %d %d yaw %d\n",outside,room,x,y,z,yaw);
    if (outside > 125 && outside <= 275) {
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    } else if (outside > 300) {
        unsigned delta = (2048-yaw)&4095;
        if (delta > 30 && delta < 4066)
            buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
        else if (z > -280650)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        else if (frame%30 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static struct {
    int map, room, endRoom, x, z, yaw, turn;
    unsigned last;
    bool trace, forward, running, handgun, rifle, hyper, schoolEnemy, enemyAudio, enemyShapes, enemyMelee;
    int enemyDifficulty, meleeItem;
    uint32_t enemyMask;
    unsigned padOverride;
} cameraPose = {.map = 3, .room = 13, .endRoom = -1, .x = 586000, .z = 78800, .last = 300};

static struct {
    int map, room, x, z, yaw;
    unsigned unlockFlag;
} doorArrival;

static unsigned roofEvent;
static bool roofValveUnplugged;
static enum { ValvePuzzle, SignBeforeKey, SignAfterFlush } roofSign;

static void seedCameraWall(uint8_t *ram)
{
    seedCourtyard(ram);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0xa4] = cameraPose.map;
    slot[0xa5] = cameraPose.room;
    // MAP1_S06 starts with the post-boss film and boiler scene until both
    // events have completed.
    if (cameraPose.map == 9) {
        slot[0x168+133/8] |= 1u << (133%8);
        if (!getenv("SH_BOILER_RETURN_CAMERA")) slot[0x168+134/8] |= 1u << (134%8);
    }
    if (cameraPose.schoolEnemy) {
        // s_Savegame.mapEnemyStates contains 45 overlay masks. Set alive for a fresh route.
        memset(slot+0xb0, 0xff, 45*sizeof(uint32_t));
        memcpy(slot+0xb0+cameraPose.map*sizeof(uint32_t), &cameraPose.enemyMask, sizeof(uint32_t));
        slot[0x263] = (slot[0x263] & 15) | ((cameraPose.enemyDifficulty & 15)<<4);
    }
    int16_t yaw = cameraPose.yaw;
    memcpy(slot+0x244, &cameraPose.x, 4);
    memcpy(slot+0x248, &yaw, 2);
    memcpy(slot+0x24c, &cameraPose.z, 4);
    if ((cameraPose.map == 9 || cameraPose.map == 10) && getenv("SH_RESTORED_ENTRY")) {
        slot[0x168+133/8] |= 1u << (133%8);
        slot[0x168+134/8] |= 1u << (134%8);
        slot[0x168+146/8] |= 1u << (146%8);
    }
    if (getenv("SH_CHURCH_DIALOGUE") && !getenv("SH_CHURCH_FILM"))
        slot[0x168+181/8] |= 1u << (181%8);
    if (getenv("SH_CHURCH_ALTAR")) {
        slot[0x168+179/8] |= 1u << (179%8);
        slot[0x168+181/8] |= 1u << (181%8);
    }
    if (doorArrival.unlockFlag)
        slot[0x168+doorArrival.unlockFlag/8] |= 1u << (doorArrival.unlockFlag%8);
    if (cameraPose.meleeItem) {
        slot[4] = slot[0xaa] = cameraPose.meleeItem;
        slot[5] = 1;
        slot[0xab] = 2;
    } else if (cameraPose.hyper) {
        slot[4] = slot[0xaa] = 163;
        slot[5] = 1;
        slot[0xab] = 2;
        slot[0x24a] = 1;
        slot[0x24b] = 16;
        slot[0x25c] = 128;
    } else if (cameraPose.handgun || cameraPose.rifle) {
        slot[4] = cameraPose.rifle ? 161 : 160;
        slot[5] = 2;
        slot[8] = cameraPose.rifle ? 193 : 192;
        slot[9] = cameraPose.rifle ? 6 : 18;
        slot[0xaa] = slot[4];
        slot[0xab] = 3;
    }
    if (roofEvent >= 2) {
        slot[4] = 99;
        slot[5] = 1;
        slot[0xab] = 2;
        slot[0x168+110/8] |= 1u << (110%8);
        if (roofEvent == 3 && !roofValveUnplugged)
            slot[0x168+111/8] |= 1u << (111%8);
        if (roofEvent == 3) slot[0x168+112/8] |= 1u << (112%8);
        if (roofSign == SignBeforeKey) slot[0x168+112/8] &= ~(1u << (112%8));
        if (roofSign == SignAfterFlush) slot[0x168+113/8] |= 1u << (113%8);
    }
}

static void seedSplitHeadSearch(uint8_t *ram)
{
    seedCourtyard(ram);
    uint8_t *slot = ram+GameWork+0x90;
    memset(slot+0xb0, 0xff, 0x164-0xb0);
    slot[0x263] = 0x10;
    slot[0xa4] = 8;
    slot[0xa5] = 51;
    slot[2] = 162;
    slot[3] = 2;
    slot[4] = 194;
    slot[5] = 24;
    slot[0xaa] = 162;
    slot[0xab] = 3;
    bool entrance = getenv("SH_ARENA_CAMERA") != NULL;
    int32_t x = entrance ? 80773 : 70656, z = entrance ? -94617 : -70451;
    int16_t yaw = 0;
    memcpy(slot+0x244, &x, 4);
    memcpy(slot+0x248, &yaw, 2);
    memcpy(slot+0x24c, &z, 4);
}

static bool splitHeadSearchInput(const uint8_t *ram)
{
    static unsigned clock, age;
    if (word(ram, GameWork+0x594) != 11) return false;
    bool entrance = getenv("SH_ARENA_CAMERA") != NULL;
    ++clock;
    if (clock > 2400) exit(4);
    if (word(ram, SysWork+8)) {
        if ((!entrance || getenv("SH_ARENA_SKIP")) &&
            word(ram, SysWork+12) >= 3 && clock%21 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        return false;
    }
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 8) return false;
    if (++age < 31) return false;
    const unsigned camera = 0xb9cd0, npc = SysWork+0x1a0;
    fprintf(stderr, "search %u %d %d %d %d %d %d %d %d %d %d %d %d\n", age,
            word(ram, camera+0x8), word(ram, camera+0x114), word(ram, camera+0x118),
            word(ram, camera+0x11c), (int16_t)word(ram, camera+0x144), word(ram, camera+0x2e0),
            word(ram, camera+0x7c), word(ram, camera+0x80), word(ram, camera+0x84),
            word(ram, npc+24), word(ram, npc+28), word(ram, npc+32));
    if (entrance) {
        if (age >= 70 && age < 125) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        if (age >= 135 && age < 180) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
        if (age >= 200 && age < 236) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_L2;
        return age == 350;
    }
    if (age >= 46 && age < 116) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_L2;
    return age == 145;
}

static void enemyMeleeTrace(const uint8_t *ram, unsigned age, unsigned npc, unsigned actor)
{
    const unsigned attack = npc+0x44, target = actor+0xc8;
    unsigned weapon = ram[attack+2];
    int phase = (int16_t)word(ram, attack);
    if ((weapon != 48 && weapon != 49) || !phase) return;

    fprintf(stderr, "melee %u %u %u %d %d %d %d %d %d %d %d %d",
            age, ram[npc+0x40], weapon, phase, word(ram, npc+8),
            word(ram, attack+0x14), word(ram, attack+8),
            (int16_t)word(ram, attack+0xc), (int16_t)word(ram, attack+0xe),
            (int16_t)word(ram, attack+0x10), (int16_t)word(ram, attack+0x12),
            (int8_t)ram[actor+0x41]);
    static const unsigned vectors[] = {0x18, 0x3c, 0x24, 0x30, 0x48, 0x54};
    for (unsigned i = 0; i < sizeof vectors/sizeof vectors[0]; i++) {
        unsigned pos = attack+vectors[i];
        fprintf(stderr, " %d %d %d", word(ram, pos), word(ram, pos+4), word(ram, pos+8));
    }
    fprintf(stderr, " %d %d %d %d %d %d %d %d %d %d\n",
            word(ram, actor+24), word(ram, actor+28), word(ram, actor+32),
            (int16_t)word(ram, target+16), (int16_t)word(ram, target+18),
            (int16_t)word(ram, target), (int16_t)word(ram, target+4),
            (int16_t)word(ram, target+14), word(ram, actor+0xc0), (int16_t)word(ram, npc+0xfe));
}

static bool turnTo(unsigned, unsigned);
static bool moveTo(int,int,unsigned,int,int,int);

static bool boilerGateInput(const uint8_t *view)
{
    static unsigned age, move, promptAge, played, actions, phase;
    static int previous = -1;
    if (word(view, GameWork+0x594) != 11) return false;
    unsigned sys = word(view, SysWork+8), step = word(view, SysWork+12);
    const uint8_t *save = view+GameWork+0x30c;
    if (save[0xa4] != 5) exit(1);
    unsigned room = save[0xa5], p = SysWork+0x4c;
    int x = word(view, p+24), z = word(view, p+32), yaw = word(view, p+38)&4095;
    // MAP1_S02 g_WorldObject_Door1Hi and g_WorldObject_Door2Hi rotations.
    unsigned a = word(view, 0xe58c2)&4095, b = word(view, 0xe5892)&4095;
    const unsigned action=1u<<RETRO_DEVICE_ID_JOYPAD_B, down=1u<<RETRO_DEVICE_ID_JOYPAD_DOWN;
    if (++age>4600) { fprintf(stderr,"Valve timeout phase %u %d %d %d angles %u %u\n",phase,x,z,yaw,a,b); exit(1); }
    if (sys==10 && word(view,EventParam)==18) {
        if ((int)step!=previous) {
            fprintf(stderr,"valve step %u at %u angles %u %u\n",step,age,a,b);
            if (step==7 && !played) samplePlayer(view,"turn");
            if (step==1) promptAge=0;
            if (previous==7 && step==1) played++;
            previous=step;
        }
        if (step==1 && ++promptAge>=130) {
            unsigned option = 0;
            if (phase == 3 && played == 2) option = 1;
            if (played == 3 || (phase == 2 && played == 2)) option = 2;
            if (promptAge>=130 && promptAge<139 && option) buttons=down;
            if (promptAge>=152 && promptAge<161 && option==2) buttons=down;
            if (promptAge>=174 && promptAge%20<4) buttons=action;
        }
        return false;
    }
    if (sys) return false;
    if (room==3 && phase==0) {
        if (age>100 && age%22<4) buttons=action;
        return false;
    }
    if (room!=2) exit(1);
    if (phase==0) {
        fprintf(stderr,"entered boiler angles %u %u\n",a,b);
        phase=1;
        move=0;
    }
    if (phase==1) {
        if (++move<74) return false;
        if (!moveTo(x,z,yaw,249400,-241254,280)) return false;
        if (!turnTo(yaw,3072)) return false;
        phase=2;
        move=0;
    }
    if (phase==2 && played==2) {
        phase=3;
        move=0;
        previous=-1;
    }
    if (phase==3 && played==3) {
        static unsigned returned;
        if (returned++ > 0) {
            static unsigned leg;
            static const struct {int x,z;} path[] = {
                {252000,-250265},{252000,-245760},{234000,-245760},{254400,-245760}
            };
            if (returned < 75) return false;
            if (leg >= sizeof path/sizeof path[0]) return true;
            if (moveTo(x,z,yaw,path[leg].x,path[leg].z,300)) {
                fprintf(stderr,"gate path %u XYZ %d %d yaw %d\n",leg,x,z,yaw);
                leg++;
            }
            return false;
        }
        bool open=(save[0x168+362/8]>>(362%8))&1;
        fprintf(stderr,"final angles %u %u, flag %d, actions %u\n",a,b,open,actions);
        if (!open) exit(1);
        return false;
    }
    if (phase==3 && !actions) {
        if (!moveTo(x,z,yaw,249400,-250265,280)) return false;
        if (!turnTo(yaw,3072)) return false;
        actions=1;
    }
    if (++move%22<4) buttons=action;
    return false;
}

static bool restroomAisleInput(const uint8_t *ram)
{
    static unsigned age, leg;
    static const struct {int x,z;} route[] = {
        {93675,85200}, {87900,85200}, {75000,85200},
        {87900,85200}, {93675,85200}, {93675,81510}
    };
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa5] != 4 || ++age > 1200) exit(1);
    if (age < 120) return false;
    if (leg == sizeof route/sizeof route[0]) return true;
    const unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32), yaw = word(ram, player+38)&4095;
    if (moveTo(x,z,yaw,route[leg].x,route[leg].z,220)) {
        fprintf(stderr, "Restroom aisle leg %u reached %d %d\n", leg, x,z);
        leg++;
    }
    return false;
}

static bool shotgunCameraInput(const uint8_t *ram)
{
    static unsigned age, eventAge, eventId, afterPickup;
    static bool atPickup;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 5 || ++age > 2400) exit(1);

    const unsigned action = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    unsigned sys = word(ram, SysWork+8), event = word(ram, EventParam), step = word(ram, SysWork+12);
    if (sys == 10 && (event == 15 || event == 17)) {
        if (eventId != event) {
            eventId = event;
            eventAge = 0;
        }
        if (++eventAge > 590 && event == 17 && step == 5 && eventAge%24 < 5)
            buttons = action;
        return false;
    }
    if (sys) return false;
    unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32), yaw = word(ram, player+38)&4095;
    if (eventId == 17) {
        static unsigned leg;
        static const struct { int x, z; } route[] = {{88450,245760}, {93389,243302}};
        if (++afterPickup == 1) {
            unsigned shells = 0;
            for (unsigned i = 0; i < save[0xab] && i < 40; i++)
                if (save[4*i] == 162) shells += save[4*i+1];
            fprintf(stderr, "Shotgun acquired with %u shells\n", shells);
            if (shells != 6) exit(1);
        }
        if (afterPickup < 90) return false;
        if (moveTo(x, z, yaw, route[leg].x, route[leg].z, 260)) leg++;
        return leg == sizeof route/sizeof route[0];
    }

    if (save[0x168+96/8] & 1) {
        if (!atPickup) {
            if (!moveTo(x,z,yaw,75100,245760,200)) return false;
            atPickup = true;
        }
        if (!turnTo(yaw,2520)) return false;
    }
    if (age > 105 && age%20 < 5) buttons = action;
    return false;
}

static bool lockerApproachInput(const uint8_t *ram)
{
    static unsigned age, leg;
    static const struct { int x, z; } route[] = {
        {-230195,90500}, {-244900,90500}, {-244900,86500},
        {-247300,86500}, {-242700,86500}, {-244900,90500},
        {-230195,90500}, {-230195,75000}
    };
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 6 || save[0xa5] != 38 || ++age > 1500) exit(1);
    if (age < 120) return false;
    if (leg == sizeof route/sizeof route[0]) return true;
    const unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32), yaw = word(ram, player+38)&4095;
    if (moveTo(x, z, yaw, route[leg].x, route[leg].z, 280)) {
        fprintf(stderr, "Locker approach leg %u at %d %d\n",leg, x, z);
        leg++;
    }
    return false;
}

static bool lockerCameraInput(const uint8_t *ram)
{
    enum { InspectCatLocker = 12, BodyScene, TakeLibraryKey };
    static unsigned idle, event, eventAge, leg;
    const unsigned action = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 6 || save[0xa5] != 38) exit(1);
    unsigned sys = word(ram, SysWork+8), step = word(ram, SysWork+12), current = word(ram, EventParam);
    if (sys == 10 && current >= InspectCatLocker && current <= TakeLibraryKey) {
        if (event != current) {
            event = current;
            eventAge = 0;
        }
        eventAge++;
        if (event == InspectCatLocker && step == 4 && eventAge > 75 && eventAge < 81 &&
            getenv("SH_LOCKER_CAMERA_SKIP"))
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        if (((event == InspectCatLocker && step == 11) || (event == TakeLibraryKey && step == 4)) &&
            eventAge%37 < 3)
            buttons = action;
        return false;
    }
    if (sys) return false;
    if (++idle > 1600) exit(1);
    unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32), yaw = word(ram, player+38)&4095;
    if (event == TakeLibraryKey) {
        bool hasKey = false;
        for (unsigned i = 0; i < save[0xab] && i < 40; i++)
            if (save[4*i] == 69 && save[4*i+1]) hasKey = true;
        if (!hasKey) exit(1);
        static const struct { int x, z; } route[] = {
            {-244908,87700}, {-244908,90600}, {-230200,90500}, {-230200,74500}
        };
        if (moveTo(x, z, yaw, route[leg].x, route[leg].z, 250)) {
            fprintf(stderr, "Locker exit leg %u reached %d %d\n", leg, x, z);
            leg++;
        }
        return leg == sizeof route/sizeof route[0];
    }
    if (event == BodyScene) {
        if (moveTo(x, z, yaw, -245050, 81700, 480) && turnTo(yaw, 3760) && idle%24 < 4)
            buttons = action;
    } else if (event == InspectCatLocker) {
        if (turnTo(yaw,0)) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    } else if (idle > 100 && idle%24 < 4) buttons = action;
    return false;
}

static bool bellCameraInput(const uint8_t *ram)
{
    static unsigned start, eventAge, after;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned sys = word(ram, SysWork+8), step = word(ram, SysWork+12);
    if (sys == 10 && word(ram, EventParam) == 6) {
        ++eventAge;
        if (getenv("SH_BELL_SKIP") && step == 2 && eventAge%22 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        if (step == 11 && eventAge%29 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (sys) return false;
    if (save[0xa5] == 3) {
        if (++start > 400) exit(1);
        if (start > 100) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        return false;
    }
    enum { ChurchMarkedOnMap = 136 };
    if (save[0xa5] != 12) exit(1);
    if (save[0xa4] == 9) {
        if (!eventAge) return false;
        if (!(save[0x168+ChurchMarkedOnMap/8] & (1u << (ChurchMarkedOnMap%8)))) exit(1);
    }
    if (++after < 65) return false;
    int yaw = word(ram, SysWork+0x4c+38)&4095;
    if (turnTo(yaw, 0)) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    return after > 260;
}

static bool boilerReturnCameraInput(const uint8_t *ram)
{
    static unsigned after, eventAge;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned sys = word(ram, SysWork+8), step = word(ram, SysWork+12);
    if (sys == 10 && word(ram, EventParam) == 4) {
        ++eventAge;
        if (getenv("SH_BOILER_RETURN_SKIP") && step == 3 && eventAge%29 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        if (step == 11 && eventAge%29 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (sys || !eventAge) return false;
    if (save[0xa4] != 9 || save[0xa5] != 2 || !(save[0x168+134/8] & (1u << (134%8)))) exit(1);
    if (++after > 55 && after < 125)
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (after >= 125 && after < 225)
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    return after > 285;
}

static bool churchAltarInput(const uint8_t *ram)
{
    static unsigned age, hold;
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32);
    unsigned yaw = word(ram, player+38)&4095;
    bool scripted = (word(ram, 0xb9cd0+8)&3) == 3;
    if (++age > 1200) exit(1);
    if (age < 65) return false;
    if (!hold) {
        if (moveTo(x, z, yaw, 81920, 96580, 240)) {
            if (!scripted) exit(1);
            hold++;
            fprintf(stderr,"Altar close-up at XZ %d %d\n",x,z);
        }
        return false;
    }
    if (hold < 55) {
        hold++;
        return false;
    }
    if (moveTo(x,z,yaw,81920,86800,300)) {
        if (scripted) exit(1);
        fprintf(stderr,"Altar gameplay return at XZ %d %d\n",x,z);
        return true;
    }
    return false;
}

static bool cameraWallInput(const uint8_t *ram)
{
    if (getenv("SH_CHURCH_ALTAR")) return churchAltarInput(ram);
    static unsigned age;
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != cameraPose.map) exit(1);
    if (save[0xa5] == cameraPose.endRoom) return true;
    if (save[0xa5] != cameraPose.room) exit(1);
    ++age;
    bool powered = cameraPose.meleeItem == 130 || cameraPose.meleeItem == 133;
    if ((cameraPose.schoolEnemy && cameraPose.enemyAudio) || cameraPose.hyper || powered) {
        // USA 1.1 g_AudioPlayingIdxList and g_Sd_VabPlayingInfo.
        static uint16_t previous[24];
        const unsigned playing = 0xc1698;
        for (unsigned channel = 0; channel < 24; channel++) {
            uint16_t id = word(ram, 0xc15f8+2*channel);
            bool selected = cameraPose.hyper ? id == 1299 :
                            powered ? id >= 1300 && id <= 1303 : id >= 1363 && id <= 1366;
            if (selected && id != previous[channel]) {
                bool last = ram[playing] == channel;
                fprintf(stderr, "voice %u %u %u %u %d %d %d\n", age, channel, id,
                        (uint16_t)word(ram, 0xc1628+2*channel),
                        last ? (int16_t)word(ram, playing+8) : -1,
                        last ? (int16_t)word(ram, playing+12) : -1,
                        last ? (int16_t)word(ram, playing+14) : -1);
            }
            previous[channel] = id;
        }
    }
    if (cameraPose.schoolEnemy) {
        const unsigned actor = SysWork+0x4c;
        fprintf(stderr, "hero %u %d %d %d %u\n", age, word(ram, actor+24),
                word(ram, actor+32), word(ram, actor+0xb0), ram[actor+4]);
        unsigned active = word(ram, SysWork+0x2290);
        for (unsigned i = 0; i < 6; i++) {
            if (!(active & (1u<<i))) continue;
            const unsigned npc = SysWork+0x1a0+i*0x128;
            fprintf(stderr, "npc %u %u %u %u %u %u %u %d %d %d %u %d %d %d\n",
                    age, i, ram[npc], ram[npc+0x40], ram[npc+2], ram[npc+3], ram[npc+4],
                    word(ram, npc+24), word(ram, npc+28), word(ram, npc+32), word(ram, npc+38)&4095,
                    (int16_t)word(ram, npc+12), word(ram, npc+0x38), word(ram, npc+0xb0));
            if (cameraPose.enemyMelee && ram[npc] == 8)
                enemyMeleeTrace(ram, age, npc, actor);
            if (cameraPose.enemyShapes && ram[npc] == 8 && ram[npc+2]) {
                const unsigned box = npc+0xc8;
                // g_SineTable is also the source of Math_Cos at a quarter turn.
                const unsigned yaw = word(ram, npc+38)&4095;
                const unsigned sine = 0x2ba04+2*yaw;
                fprintf(stderr, "shape %u %u %u %d %d %d %d %u %d %d", age, ram[npc+0x40], ram[npc+4],
                        word(ram, npc+8), (int16_t)word(ram, npc+14), (int16_t)word(ram, npc+0xfc),
                        (int16_t)word(ram, npc+0xfe), yaw,
                        (int16_t)word(ram, sine), (int16_t)word(ram, sine+0x800));
                static const unsigned fields[] = {0,2,4,6,12,14,16,18,20,22};
                for (unsigned j = 0; j < sizeof fields/sizeof fields[0]; j++)
                    fprintf(stderr, " %d", (int16_t)word(ram, box+fields[j]));
                fputc('\n', stderr);
            }
        }
        if (cameraPose.handgun) {
            if (age >= 150 && age < 210) buttons = 1u<<RETRO_DEVICE_ID_JOYPAD_UP;
            if (age >= 210) buttons = 1u<<RETRO_DEVICE_ID_JOYPAD_R2;
            if (age >= 248 && age < 480) buttons |= 1u<<RETRO_DEVICE_ID_JOYPAD_B;
        } else if (age >= 150 && age < 360) buttons = 1u<<RETRO_DEVICE_ID_JOYPAD_UP;
        if (age == 380) captureName = "enemy-scene.ppm";
        return age > 500;
    }
    if (cameraPose.meleeItem) {
        const unsigned player = SysWork + 0x4c;
        fprintf(stderr, "mg %u %u %u %u %d %u %u %d %d %u %u %u\n", age, save[4], save[0xaa],
                ram[player+4], (int16_t)word(ram, player+12), ram[0xafbe8], ram[0xafbec],
                word(ram,0xc44d0), word(ram,0xc44d4), ram[0xc45bc], ram[0xc45be], ram[0xc45c0]);
        if (powered) {
            fprintf(stderr, "power %u %d\n", age, word(ram, player+0x114));
            if ((age >= 120 && age < 530) || (age >= 620 && age < 780))
                buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_R2;
            if ((age >= 260 && age < 264) || (age >= 360 && age < 480) || (age >= 680 && age < 735))
                buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
            if (cameraPose.meleeItem == 130 && getenv("SH_DRILL_DIRECTION")) {
                if (age >= 340 && age < 480) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_UP;
                if (age >= 660 && age < 735) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
            }
            if (age == 240) captureName = "ready.ppm";
            if (age == 415) captureName = "action.ppm";
            return age > 840;
        }
        if (age >= 120 && age < 530) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_R2;
        if ((age >= 180 && age < 184) || (age >= 195 && age < 214) || (age >= 320 && age < 480))
            buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return age > 580;
    }
    if (cameraPose.hyper) {
        const unsigned player = SysWork + 0x4c;
        fprintf(stderr, "beam %u %u %u %u %d\n", age, save[4], save[0xaa], ram[player+4],
                (int16_t)word(ram, player+12));
        if (age >= 120 && age < 440) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_R2;
        if ((age >= 180 && age < 186) || (age >= 260 && age < 400))
            buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (age == 162) captureName = "hyper.ppm";
        return age > 490;
    }
    if (cameraPose.handgun || cameraPose.rifle) {
        const unsigned player = SysWork + 0x4c;
        fprintf(stderr, "hg %u %u %u %u %u %d\n", age, save[5], save[9], save[0xaa],
                ram[player+4], (int16_t)word(ram, player+12));
        if (age >= 120 && age < 1090) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_R2;
        if (age >= 180 && age < 1040) buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (age == 162) captureName = cameraPose.rifle ? "rifle-aim.ppm" : "handgun-aim.ppm";
        return age > 1170;
    }
    if (cameraPose.trace) {
        const unsigned camera = 0xb9cd0, player = SysWork + 0x4c;
        fprintf(stderr, "cam,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                age, word(ram,player+0x18), word(ram,player+0x1c), word(ram,player+0x20),
                word(ram,player+0x26)&4095, word(ram,camera+0x50), word(ram,camera+0x54),
                word(ram,camera+0x58), word(ram,camera+0x7c), word(ram,camera+0x80), word(ram,camera+0x84));
        if (age >= 151 && age < 151 + (unsigned)abs(cameraPose.turn))
            buttons = 1u << (cameraPose.forward ? RETRO_DEVICE_ID_JOYPAD_UP :
                             cameraPose.turn > 0 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
        if (cameraPose.padOverride && age >= 151 && age < 151 + (unsigned)abs(cameraPose.turn)) {
            buttons = cameraPose.padOverride;
            fprintf(stderr, "motion %u speed %d frame %d status %u heading %d\n", age,
                    word(ram, player+0x38), (int16_t)word(ram, player+0xc), ram[player+4],
                    word(ram, player+0x26)&4095);
        }
        if (cameraPose.running && age >= 151 && age < 151 + (unsigned)abs(cameraPose.turn)) {
            buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_Y;
            fprintf(stderr, "run %u speed %d frame %d status %u\n", age,
                    word(ram, player+0x38), (int16_t)word(ram, player+0xc), ram[player+4]);
        }
        if (age == 150 || age == cameraPose.last)
            captureName = age == 150 ? "camera-start.ppm" : "camera-end.ppm";
        return age > cameraPose.last && captureName == NULL;
    }
    if (age == 150) {
        captureName = "reference-camera-wall.ppm";
        samplePlayer(ram,"camera-wall");
    }
    return age > 150 && captureName == NULL;
}

static bool phoneInput(const uint8_t *ram)
{
    static unsigned idle, clock, phaseAge, returnAge;
    static int previous = -1;

    if (word(ram, GameWork + 0x594) != 11) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 7) exit(1);
    int sys = word(ram, SysWork + 8), step = word(ram, SysWork + 12);
    if (!sys) {
        if (clock) {
            if (returnAge++) {
                if (returnAge >= 45 && returnAge < 130)
                    buttons = (1u << RETRO_DEVICE_ID_JOYPAD_UP) |
                              (returnAge > 85 ? 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT : 0);
                return returnAge > 150;
            }
            if (!(save[0x168 + 98 / 8] & (1u << (98 % 8))) ||
                !(save[0x168 + 122 / 8] & (1u << (122 % 8)))) {
                fputs("Phone did not set both story flags\n", stderr);
                exit(1);
            }
            unsigned player = SysWork + 0x4c;
            fprintf(stderr, "Phone restored control after %u VBlanks XYZ %d %d %d yaw %d\n",
                    clock, word(ram, player + 24), word(ram, player + 28),
                    word(ram, player + 32), word(ram, player + 38) & 4095);
            samplePlayer(ram, "phone-return");
            captureName = "phone-return.ppm";
            return !getenv("SH_CAMERA_RETURN");
        }
        if (++idle > 340) exit(1);
    } else if (sys == 10 && word(ram, EventParam) == 14) {
        clock++;
        if (previous != step) {
            phaseAge = 0;
            previous = step;
            fprintf(stderr, "Phone step %d age %u\n", step, clock);
            if (step == 5 || step == 8 || step == 10 || step == 15 ||
                step == 16 || step == 18 || step == 20 || step == 28)
                samplePlayer(ram, "phone");
        }
        phaseAge++;
        static int previousPage = -1, previousBorder = -1, previousItem = -1;
        unsigned page = word(ram, 0xa99ac), border = word(ram, SysWork+0x30);
        int hiddenDesk = (save[0x168+99/8] >> (99%8)) & 1;
        if (step == 15 || step == 20) {
            if ((int)page != previousPage) {
                fprintf(stderr, "Phone page %u age %u\n", page, clock);
                previousPage = page;
            }
        }
        if ((int)border != previousBorder || hiddenDesk != previousItem) {
            fprintf(stderr, "Phone border %u hide-desk %d age %u\n", border, hiddenDesk, clock);
            previousBorder = border;
            previousItem = hiddenDesk;
        }
        if (clock == 975) captureName = "phone-voice-first.ppm";
        if (clock == 1160) captureName = "phone-voice-second.ppm";
        if (clock == 1340) captureName = "phone-voice-third.ppm";
        if (clock == 1930) captureName = "phone-blackout.ppm";
        if (clock % 8 == 0 || phaseAge == 1) {
            unsigned player = SysWork + 0x4c;
            unsigned camera = 0xb9cd0;
            fprintf(stderr, "call,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    clock, step, word(ram, player + 24), word(ram, player + 32),
                    word(ram, player + 38) & 4095, word(ram, player + 8),
                    word(ram, camera + 0x50), word(ram, camera + 0x54), word(ram, camera + 0x58),
                    word(ram, camera + 0x7c), word(ram, camera + 0x80), word(ram, camera + 0x84),
                    (int16_t)word(ram, camera + 0x30));
        }
        static const char *const shots[] = {
            [8] = "phone-reach.ppm", [10] = "phone-answer.ppm",
            [15] = "phone-talk.ppm", [19] = "phone-desk.ppm", [20] = "phone-message.ppm"
        };
        if (phaseAge == 28 && (unsigned)step < sizeof shots / sizeof shots[0] && shots[step])
            captureName = shots[step];
        if (step == 20 && phaseAge >= 140 && phaseAge % 24 < 3)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (getenv("SH_PHONE_SKIP") && step == 2 && phaseAge >= 30 && phaseAge < 34)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        if (clock > 5400) exit(1);
    }
    return false;
}

static bool lockedNorthInput(const uint8_t *ram, unsigned frame)
{
    static unsigned age, messageAge, closed;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 16 ||
        (save[0x168+1181/8] & (1u << (1181%8)))) exit(1);
    unsigned sys = word(ram, SysWork+8);
    if (sys == 10 && word(ram, EventParam) == 1) {
        if (++messageAge == 68 && !closed) captureName = "north-latch-locked.ppm";
        if (messageAge > 100 && messageAge%24 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (sys) return false;
    unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32);
    if (messageAge) {
        if (x < 508700 || x > 508900 || z != 784384) exit(1);
        fprintf(stderr,"North latch stayed locked after attempt %u at XZ %d %d\n",closed+1,x,z);
        if (++closed == 2) return true;
        age = 0;
        messageAge = 0;
    }
    if (++age > 380) exit(1);
    if (!closed && age >= 65 && age < 145) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (age > 160 && frame%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    return false;
}

static bool westLatchInput(const uint8_t *ram, unsigned frame)
{
    static unsigned age, stage;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned sys = word(ram, SysWork+8);
    unsigned room = save[0xa5];
    bool open = save[0x168+1181/8] & (1u << (1181%8));
    unsigned player = SysWork+0x4c;
    int x = word(ram,player+24), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;

    if (save[0xa4] != 5) exit(1);
    if (stage == 0 && sys == 10 && word(ram, EventParam) == 2) {
        stage = 1;
        age = 0;
        fprintf(stderr,"West latch message at %u\n",frame);
    }
    if (++age > 440) exit(1);
    if (stage == 1 && sys == 10) {
        if (age == 68) captureName = "west-latch.ppm";
        if (age > 100 && age%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (sys) return false;
    if (stage == 1) {
        if (!open) exit(1);
        stage = 2;
        age = 0;
    }
    if (stage == 2 && room != 11) {
        if (!open || room != 16 || x != 509132 || z != 784384 || yaw != 1024) exit(1);
        fprintf(stderr,"West latch crossed into %u XZ %d %d yaw %u\n",room,x,z,yaw);
        stage = 3;
        age = 0;
    }
    if (stage == 3 && room == 11) {
        if (!open || x != 253952 || z != 289996 || yaw != 3072) exit(1);
        fprintf(stderr,"West latch returned to %u XZ %d %d yaw %u\n",room,x,z,yaw);
        stage = 4;
        age = 0;
    }
    if (stage == 4) {
        if (age == 90) {
            captureName = "west-latch-return.ppm";
            samplePlayer(ram,"west-latch-return");
        }
        return age > 90 && captureName == NULL;
    }
    if (stage == 3) {
        if (age == 90) {
            captureName = "west-latch-crossing.ppm";
            samplePlayer(ram,"west-latch-crossing");
        }
        if (age > 96) {
            unsigned delta = (3072-yaw)&4095;
            if (delta > 60 && delta < 4036) {
                buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
            } else if (age%25 < 3) {
                buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
            }
        }
    } else if (age > 75 && age%25 < 3) {
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static bool turnTo(unsigned yaw, unsigned desired)
{
    unsigned diff = (desired-yaw)&4095;
    if (diff < 40 || diff > 4056) return true;
    buttons = 1u << (diff < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
    return false;
}

static bool moveTo(int x, int z, unsigned yaw, int targetX, int targetZ, int tolerance)
{
    int dx = targetX-x, dz = targetZ-z;
    if ((int64_t)dx*dx+(int64_t)dz*dz <= tolerance*tolerance) return true;
    unsigned desired = (unsigned)(lround(atan2(dx,dz)*2048/3.141592653589793) & 4095);
    if (turnTo(yaw,desired)) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    return false;
}

static bool storageInput(const uint8_t *ram, unsigned frame)
{
    static unsigned step, age, messageAge, attempt, storageRoom;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 5) exit(1);
    unsigned sys = word(ram, SysWork+8), room = save[0xa5], player = SysWork+0x4c;
    int x = word(ram,player+24), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;
    bool taken = save[0x168+110/8] & (1u << (110%8));
    unsigned count = 0;
    for (unsigned i = 0; i < save[0xab] && i < 40; i++)
        if (save[4*i] == 99) count += save[4*i+1];
    unsigned action = frame%24 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;

    if (step == 5 && sys == 10 && word(ram,EventParam) == 13) {
        if (++messageAge == 1) fprintf(stderr,"Storage ball interaction at XZ %d %d yaw %u\n",x,z,yaw);
        if (!attempt && messageAge == 100) {
            samplePlayer(ram,"storage-ball-prompt");
            captureName = "storage-ball-prompt.ppm";
        }
        if (!attempt && messageAge >= 124 && messageAge < 129)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (messageAge >= 145) buttons = action;
        return false;
    }
    if (sys) return false;
    if (++age > 480) {
        fprintf(stderr,"Storage stalled at step %u room %u XZ %d %d heading %u\n",step,room,x,z,yaw);
        exit(1);
    }
    switch (step) {
    case 0:
        if (room != 16) {
            storageRoom = room;
            fprintf(stderr,"Storage entered room %u XZ %d %d heading %u\n",room,x,z,yaw);
            step = 1;
            age = 0;
        } else if (age > 100) buttons = action;
        break;
    case 1:
        if (room != storageRoom) exit(1);
        if (age == 90) {
            samplePlayer(ram,"storage-arrival");
            captureName = "storage-arrival.ppm";
        }
        if (age >= 100 && moveTo(x,z,yaw,407142,410624,320)) {step = 2; age = 0;}
        break;
    case 2:
        if (moveTo(x,z,yaw,410009,411648,220)) {step = 3; age = 0;}
        break;
    case 3:
        if (turnTo(yaw,3888)) {step = 5; age = 0;}
        break;
    case 5:
        if (!messageAge && age > 30) buttons = action;
        if (messageAge) {
            if (taken != !!attempt || count != attempt) exit(1);
            fprintf(stderr,"Storage ball attempt %u flag %d inventory %u\n",attempt+1,taken,count);
            age = messageAge = 0;
            if (++attempt == 2) step = 6;
        }
        break;
    case 6:
        if (moveTo(x,z,yaw,407142,410624,330)) {step = 7; age = 0;}
        break;
    case 7:
        if (moveTo(x,z,yaw,407142,397311,320)) {step = 8; age = 0;}
        break;
    case 8:
        if (room == 16) {
            if (!taken || count != 1 || x != 512409 || z != 789299 || yaw != 2048) exit(1);
            fprintf(stderr,"Storage returned to north hall with ball at XZ %d %d heading %u\n",x,z,yaw);
            step = 9;
            age = 0;
        } else if (turnTo(yaw,2048)) buttons = action;
        break;
    case 9:
        if (age == 90) {
            samplePlayer(ram,"storage-return");
            captureName = "storage-return.ppm";
        }
        return age > 90 && captureName == NULL;
    }
    return false;
}

static bool westStairInput(const uint8_t *ram)
{
    static unsigned stage, age;
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    const unsigned player = SysWork + 0x4c, camera = 0xb9cd0;
    unsigned map = save[0xa4], room = save[0xa5];
    int x = word(ram,player+24), y = word(ram,player+28), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;
    fprintf(stderr,"stair,%u,%u,%u,%u,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d\n",
            stage,age,map,room,x,y,z,yaw,word(ram,camera+0x50),word(ram,camera+0x54),
            word(ram,camera+0x58),word(ram,camera+0x7c),word(ram,camera+0x80),word(ram,camera+0x84));
    if (++age > 540) exit(1);
    if (stage == 0) {
        if (map == 6) {
            if (room != 30 || x != -413696 || z != 316620 || yaw != 1024) exit(1);
            stage = 1;
            age = 0;
        }
        else if (age > 100) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    } else if (stage == 1) {
        if (age == 90) {
            captureName = "west-stair-arrival.ppm";
            samplePlayer(ram,"west-stair-arrival");
        }
        if (age > 100 && turnTo(yaw,3072)) { stage = 2; age = 0; }
    } else if (stage == 2) {
        if (map == 5) {
            if (room != 11 || x != 237568 || z != 303104 || yaw != 1024) exit(1);
            stage = 3;
            age = 0;
        } else buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    } else {
        if (age == 90) {
            captureName = "west-stair-return.ppm";
            samplePlayer(ram,"west-stair-return");
        }
        return age > 90 && captureName == NULL;
    }
    return false;
}

static bool eastStairInput(const uint8_t *ram, bool basement)
{
    static unsigned stage, age;
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned map = save[0xa4], room = save[0xa5];
    unsigned otherMap = basement ? 5 : 6, otherRoom = basement ? 3 : 31;
    unsigned player = SysWork+0x4c;
    int x = word(ram,player+24), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;
    const unsigned walk = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (++age > 500) exit(1);
    if (!stage && map == otherMap && room == otherRoom) {
        if (x != (basement ? 237568 : -192512) || z != (basement ? -77824 : 174899) || yaw != 3072)
            exit(1);
        fprintf(stderr,"East stair arrival %u %u XYZ %d %d %d yaw %u\n",map,room,x,word(ram,player+28),z,yaw);
        stage = 1;
        age = 0;
    } else if (stage == 2 && map == 5 && room == 12) {
        if (x != 454656 || z != (basement ? 174489 : 188006) || yaw != 3072) exit(1);
        fprintf(stderr,"East stair return %u %u XYZ %d %d %d yaw %u\n",map,room,x,word(ram,player+28),z,yaw);
        stage = 3;
        age = 0;
    }
    switch (stage) {
    case 0:
        if (age > 100) buttons = walk;
        break;
    case 1:
        if (age > 100 && turnTo(yaw,1024)) {
            stage = 2;
            age = 0;
        }
        break;
    case 2:
        buttons = walk;
        break;
    case 3:
        if (age > 105 && age < 165) buttons = walk;
        return age > 215;
    }
    return false;
}

static bool roofRouteInput(const uint8_t *ram, unsigned frame)
{
    static unsigned age, stage, leg;
    static const struct {int x,z;} path[] = {
        {-106496,-45056}, {-69632,-45056}, {-57344,-45465}, {-57344,-52428},
        {-44700,-52428}, {-57344,-52428}, {-57344,-45465}, {-69632,-45056},
        {-106496,-45056}, {-122470,-45056}
    };
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned map = save[0xa4], room = save[0xa5];
    const unsigned player = SysWork + 0x4c;
    int x = word(ram,player+24), y = word(ram,player+28), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;
    const uint16_t action = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    const uint16_t walk = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (map != 6 || ++age > 510) exit(1);
    fprintf(stderr,"roof,%u,%u,%u,%d,%d,%d,%u\n",stage,age,room,x,y,z,yaw);
    switch (stage) {
    case 0:
        if (room != 30) { stage++; age = 0; }
        else if (age > 105) buttons = walk;
        break;
    case 1:
        if (age == 90) {
            captureName = "roof-stair-arrival.ppm";
            samplePlayer(ram,"roof-stair-arrival");
        }
        if (age > 100 && x < -233070) buttons = walk;
        else if (age > 100 && frame%24 < 5) buttons = action;
        if (z > -65000) { stage++; age = 0; buttons = 0; }
        break;
    case 2:
        if (age == 90) {
            captureName = "roof-arrival.ppm";
            samplePlayer(ram,"roof-arrival");
        }
        if (age > 100 && getenv("SH_ROOF_WALK") && leg < sizeof path/sizeof path[0]) {
            int tolerance = leg+1 == sizeof path/sizeof path[0] ? 240 : 410;
            if (moveTo(x,z,yaw,path[leg].x,path[leg].z,tolerance)) {
                if (leg == 4) {
                    captureName = "roof-valve-approach.ppm";
                    samplePlayer(ram,"roof-valve-approach");
                }
                age = 101;
                leg++;
            }
        } else if (age > 100 && turnTo(yaw,3072)) { stage++; age = 0; }
        break;
    case 3:
        if (z < -65000) { stage++; age = 0; }
        else if (frame%24 < 5) buttons = action;
        break;
    case 4:
        if (room == 30) { stage++; age = 0; }
        else if (age > 100) buttons = walk;
        else if (age == 90) {
            captureName = "roof-stair-return.ppm";
            samplePlayer(ram,"roof-stair-return");
        }
        break;
    case 5:
        if (age == 90) {
            captureName = "roof-second-floor.ppm";
            samplePlayer(ram,"roof-second-floor");
        }
        return age > 90 && captureName == NULL;
    }
    return false;
}

static bool repeatValveSign(const uint8_t *ram)
{
    static unsigned idle, reads, held;
    static bool reading;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 6 || save[0xa5] != 41) exit(1);
    int sys = word(ram, SysWork+8);
    if (sys == 7 && word(ram, EventParam) == 31) {
        reading = true;
        if (++held > 90 && held%16 < 3)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (!sys) {
        if (reading) {
            bool marked = (save[0x168+1364/8] >> (1364%8)) & 1;
            fprintf(stderr, "Sign read %u, map marker %u\n", ++reads, marked);
            if (!marked) exit(1);
            if (reads == 2) return true;
            reading = false;
            idle = held = 0;
        }
        if (++idle > 450) exit(1);
        if (idle > 100 && idle%18 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static bool roofEventInput(uint8_t *ram)
{
    if (roofSign != ValvePuzzle) return repeatValveSign(ram);
    static const unsigned events[] = {0,7,15,8};
    static const unsigned flags[] = {0,112,111,113};
    static const char *captures[] = {NULL,"roof-key-hole.ppm","roof-ball-hole.ppm","roof-valve-turn.ppm"};
    static unsigned age, hold, clock;
    static int last = -1;
    static bool chosen, done;
    if (word(ram,GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 6 || save[0xa5] != 41) exit(1);
    int sys = word(ram,SysWork+8);
    if (!sys) {
        if (last >= 0) {
            unsigned flag = flags[roofEvent];
            bool set = (save[0x168+flag/8] >> (flag%8)) & 1;
            if (set == roofValveUnplugged) exit(1);
            fprintf(stderr,"Roof event %u finished at %u VBlanks with flag %u = %d\n",events[roofEvent],clock,flag,set);
            if (roofEvent == 2) {
                unsigned balls = 0;
                for (unsigned i = 0; i < save[0xab] && i < 40; i++)
                    if (save[4*i] == 99) balls += save[4*i+1];
                fprintf(stderr, "Rubber Ball quantity after use %u\n", balls);
                if (balls != 1) exit(1);
            }
            age = 0;
            last = -1;
            done = true;
        }
        if (++age > 380) exit(1);
        if (done) {
            if (age == 90) {
                captureName = "roof-event-return.ppm";
                samplePlayer(ram,"roof-event-return");
            }
            return age > 90 && captureName == NULL;
        }
        if (age < 100) return false;
        if (roofEvent == 2) {
            if (!chosen) {
                const unsigned item = 99;
                for (unsigned i = 0; i < 5; i++) {
                    if (word(ram,0xbcdc0+4*i) != (int)item) continue;
                    memcpy(ram+SysWork+0x19c,&item,sizeof item);
                    chosen = true;
                    break;
                }
            }
        } else if (age%22 < 4) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (sys != 10 || (unsigned)word(ram,EventParam) != events[roofEvent]) return false;
    if (++clock > 2200) exit(1);
    int step = word(ram,SysWork+12);
    if (step != last) {
        hold = 0;
        last = step;
        fprintf(stderr,"Roof event %u age %u step %d\n",events[roofEvent],clock,step);
        samplePlayer(ram,"roof-event");
    }
    hold++;
    const unsigned actor = SysWork+0x4c;
    fprintf(stderr,"roof-motion,%u,%u,%d,%d,%d,%d,%d\n",roofEvent,clock,step,
            word(ram,actor+8),word(ram,actor+0x128+8),
            (uint16_t)word(ram,actor+0xc),(uint16_t)word(ram,actor+0x128+0xc));
    if (roofEvent != 3 && step == 7) {
        if (hold == 65) captureName = captures[roofEvent];
        if (hold > 80 && hold%15 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    if (roofEvent == 3) {
        if (step == 2 && hold > 75 && hold%18 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (step == 7 && hold == 40) captureName = captures[roofEvent];
        if (step == 9 && hold == 65) captureName = "roof-valve-water.ppm";
        if (step == 10 && roofValveUnplugged && hold > 75 && hold%18 < 3)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static bool slotInspectInput(const uint8_t *ram)
{
    static unsigned idle, age, attempt, held;
    static int last = -1;
    if (word(ram,GameWork+0x594) != 11) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 8) exit(1);
    int sys = word(ram,SysWork+8), step = word(ram,SysWork+0xc);
    if (!sys) {
        if (last >= 0) {
            fprintf(stderr,"Slot attempt %u duration %u\n",attempt+1,age);
            if (++attempt == 2) return true;
            last = -1;
            idle = age = held = 0;
        }
        if (++idle > 80 && idle%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (idle > 300) exit(1);
    } else if (sys == 10 && word(ram,EventParam) == 10) {
        age++;
        if (last != step) {
            fprintf(stderr,"Slot attempt %u age %u step %d\n",attempt+1,age,step);
            last = step;
            held = 0;
        }
        if (++held == 60) {
            if (!attempt && step == 5) captureName = "slot-first.ppm";
            if (!attempt && step == 7) captureName = "slot-surprise.ppm";
            if (!attempt && step == 9) captureName = "slot-close.ppm";
            if (attempt && step == 5) captureName = "slot-repeat.ppm";
        }
        if (held > 65 && held%18 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (age > 650) exit(1);
    }
    return false;
}

static bool slotUseInput(uint8_t *ram)
{
    static unsigned idle, age, held, settled;
    static int last = -1;
    static bool attempted, opened;
    if (word(ram,GameWork+0x594) != 11) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    unsigned room = save[0xa5];
    if (save[0xa4] != 5) exit(1);
    int sys = word(ram,SysWork+8), step = word(ram,SysWork+0xc);
    bool door = (save[0x168+1207/8] & (1u << (1207%8))) != 0;
    if (!sys) {
        if (room != 8) {
            const unsigned player = SysWork+0x4c;
            if (!opened || !door || room != 11 || word(ram,player+24) != 253952 ||
                word(ram,player+32) != 173670 || (word(ram,player+38)&4095) != 3072)
                exit(1);
            if (++settled == 1)
                fprintf(stderr,"Slot crossing arrived in %u XYZ %d %d %d yaw %d\n",room,
                        word(ram,player+24),word(ram,player+28),word(ram,player+32),
                        word(ram,player+38)&4095);
            if (settled == 100) {
                captureName = "slot-crossing.ppm";
                samplePlayer(ram,"slot-crossing");
            }
            return settled > 100 && !captureName;
        }
        if (last >= 0) {
            unsigned cards = 0;
            for (unsigned i = 0; i < save[0xab] && i < 40; i++)
                if (save[4*i] == 85) cards += save[4*i+1];
            fprintf(stderr,"Slot event duration %u door %u card count %u\n",age,door,cards);
            if (!door || cards != 1) exit(1);
            opened = true;
            last = -1;
            idle = 0;
        }
        if (++idle >= 100 && !attempted) {
            const unsigned card = 85;
            for (unsigned i = 0; i < 5; i++) {
                if (word(ram,0xbcdc0+4*i) != (int)card) continue;
                memcpy(ram+SysWork+0x19c,&card,sizeof card);
                attempted = true;
                break;
            }
        }
        if (opened && idle > 100 && idle%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (idle > 300) exit(1);
    } else if (sys == 10 && word(ram,EventParam) == 11) {
        age++;
        if (last != step) {
            fprintf(stderr,"Slot use age %u step %d door %u\n",age,step,door);
            last = step;
            held = 0;
        }
        if (++held == 28 && step == 3) {
            captureName = "slot-insert.ppm";
            samplePlayer(ram,"slot-insert");
        }
        if (held == 20 && step == 7) samplePlayer(ram,"slot-recover");
        if (held == 65 && step == 5) captureName = "slot-used.ppm";
        if (held > 70 && step == 5 && held%18 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (age > 650) exit(1);
    }
    return false;
}

typedef enum { LobbyDefault, LobbyFirstAid, LobbyAmmo, LobbyFan } LobbyAction;
static LobbyAction lobbyAction;

enum NorthRoute { NorthFogSchool, NorthOtherworld, NorthOtherworldDark,
                  NorthOtherworldLobby, NorthOtherworldSideHall, NorthOtherworldEastHall };

static const struct {
    uint8_t from, to;
    int32_t x, z, arrivalX, arrivalZ;
    int16_t yaw, arrivalYaw;
} otherworldDoors[] = {
    {12, 19, 448102, 294502, 557874, 431718, 1024, 1024},
    {19, 18, 578355, 385024, 586547, 270336, 2048, 2048},
    {18, 12, 566067, 223641, 448102, 199475, 3072, 3072},
    {12, 19, 448102, 251904, 557874, 387481, 1024, 1024},
    {19, 12, 557874, 387481, 448102, 251904, 3072, 3072},
    {19, 12, 557874, 431718, 448102, 294502, 3072, 3072},
    {18, 19, 586547, 270336, 578355, 385023, 0, 0},
    {12, 18, 448102, 199475, 566066, 223641, 1024, 1024},
    {12, 13, 438271, 201113, 611123, 81920, 3072, 3072},
    {13, 12, 611123, 81920, 438271, 201113, 1024, 1024},
    {13, 8, 539033, 67174, 234291, 85606, 2048, 2048},
    {8, 13, 234291, 85606, 539033, 67174, 0, 0},
    {11, 8, 253952, 173670, 231014, 79052, 1024, 1024},
    {11, 4, 244121, 170393, 93675, 81510, 3072, 3072},
    {11, 6, 244121, 196608, 89293, 391577, 3072, 3072},
    {11, 6, 244121, 239206, 89293, 435814, 3072, 3072},
    {11, 7, 244121, 292044, 93389, 595558, 3072, 3072},
    {6, 11, 89293, 391577, 244121, 196608, 1024, 1024},
    {6, 11, 89293, 435814, 244121, 239206, 1024, 1024},
    {6, 7, 68812, 438272, 72908, 548863, 0, 0},
    {7, 6, 72908, 548863, 68812, 438272, 2048, 2048},
    {7, 11, 93389, 595558, 244121, 292044, 1024, 1024},
    {5, 11, 93389, 243302, 244121, 183500, 1024, 1024},
};
static unsigned otherworldDoor;
static bool classroomWalk, pictureCard, restroomRoundtrip;

static void seedNorth(uint8_t *ram, enum NorthRoute route)
{
    bool otherworld = route != NorthFogSchool;
    seedCourtyard(ram);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0xa5] = 23;
    if (otherworld) {
        slot[0xa4] = 5;
        slot[0x168+72/8] |= 3;
        slot[0x168+91/8] |= 1u << (91%8);
    }
    int32_t x = -80691, z = otherworld ? -218000 : -220800;
    if (route == NorthOtherworldSideHall) {
        slot[0xa5] = 16;
        x = 564838;
        z = 788700;
    }
    if (route == NorthOtherworldEastHall) {
        slot[0xa5] = 17;
        x = 570163;
        z = 561970;
        int16_t yaw = 2048;
        memcpy(slot+0x248, &yaw, 2);
    }
    if (otherworldDoor >= 13)
        slot[0x168+1207/8] |= 1u << (1207%8);
    if (otherworldDoor >= 15) slot[0x168+98/8] |= 1u << (98%8);
    if (otherworldDoor) {
        unsigned i = otherworldDoor-1;
        slot[0xa5] = otherworldDoors[i].from;
        x = otherworldDoors[i].x;
        z = otherworldDoors[i].z;
        memcpy(slot+0x248, &otherworldDoors[i].yaw, 2);
    }
    if (pictureCard) {
        slot[0xa5] = 19;
        x = 567951;
        z = 406732;
        int16_t yaw = 1024;
        memcpy(slot+0x248,&yaw,2);
    }
    if (lobbyAction) {
        slot[0xa5] = 15;
        int16_t heading = lobbyAction == LobbyAmmo ? 2048 : 0;
        x = lobbyAction == LobbyFirstAid ? 402180 : lobbyAction == LobbyAmmo ? 399650 : 409600;
        z = lobbyAction == LobbyFirstAid ? 571800 : lobbyAction == LobbyAmmo ? 570180 : 580150;
        memcpy(slot+0x248, &heading, 2);
    }
    memcpy(slot+0x244, &x, 4);
    memcpy(slot+0x24c, &z, 4);
}

static bool northAdjacentInput(const uint8_t *ram, unsigned frame, unsigned room,
                           int x, int y, int z, unsigned yaw, bool sideHall)
{
    static unsigned stage, age;
    unsigned destination = sideHall ? 17 : 15;
    int arrivalX = sideHall ? 543948 : 409600;
    int returnX = sideHall ? 564838 : 546816;
    const unsigned forward = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    unsigned action = frame%30 < 4 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    if (!stage && room == 16) {
        if (++age > 80) buttons = z < 789300 ? forward : action;
        if (age > 430) exit(1);
        return false;
    }
    if (!stage) {
        if (room != destination || x != arrivalX || y || z != 561970 || yaw) exit(1);
        fprintf(stderr,"%s entry %u XYZ %d %d %d yaw %u\n",sideHall ? "Side hall" : "Lobby",room,x,y,z,yaw);
        stage = 1;
        age = 0;
    }
    if (stage == 1 && room == destination) {
        if (++age == 100) {
            captureName = sideHall ? "side-hall-entry.ppm" : "reference-otherworld-lobby-entry.ppm";
            samplePlayer(ram,sideHall ? "side-hall-entry" : "otherworld-lobby-entry");
        }
        if (age > 110 && age < 200) buttons = forward;
        if (age > 210) {
            unsigned delta = (2048-yaw)&4095;
            if (delta > 30 && delta < 4066)
                buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
            else buttons = z > 561900 ? forward : action;
        }
        if (age > 630) exit(1);
        return false;
    }
    if (stage == 1) {
        if (room != 16 || x != returnX || y != -16 || z != 789299 || yaw != 2048) exit(1);
        fprintf(stderr,"Hall return %u XYZ %d %d %d yaw %u\n",room,x,y,z,yaw);
        stage = 2;
        age = 0;
    }
    if (++age == 100) {
        captureName = sideHall ? "side-hall-return.ppm" : "reference-otherworld-lobby-return.ppm";
        samplePlayer(ram,sideHall ? "side-hall-return" : "otherworld-lobby-return");
    }
    return age > 100 && !captureName;
}

static bool eastHallInput(const uint8_t *ram, unsigned frame, unsigned room,
                         int x, int y, int z, unsigned yaw)
{
    static unsigned age, hallAge, returned;
    unsigned action = frame%30 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    const unsigned walk = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (room == 17 && !hallAge) {
        if (++age > 100) buttons = action;
        if (age == 400) exit(1);
        return false;
    }
    if (room == 12) {
        if (++hallAge == 1) {
            if (x != 441548 || y != -16 || z != 297779 || yaw != 2048) exit(1);
            fprintf(stderr,"East entry %u XYZ %d %d %d yaw %u\n",room,x,y,z,yaw);
        }
        if (hallAge == 100) {
            captureName = "east-entry.ppm";
            samplePlayer(ram,"east-entry");
        }
        if (hallAge >= 120 && hallAge < 780) buttons = walk;
        if (hallAge == 795) {
            if (x != 441548 || y != -16 || z != 248420 || yaw != 2048) exit(1);
            fprintf(stderr,"East barrier XYZ %d %d %d yaw %u\n",x,y,z,yaw);
            captureName = "east-barrier.ppm";
            samplePlayer(ram,"east-barrier");
        }
        if (hallAge > 810) {
            unsigned delta = (4096-yaw)&4095;
            if (delta > 24 && delta < 4072)
                buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
            else buttons = z < 297600 ? walk : action;
        }
        if (hallAge >= 1700) exit(1);
        return false;
    }
    if (room != 17) exit(1);
    if (++returned == 1) {
        if (x != 570163 || y || z != 561970 || yaw) exit(1);
        fprintf(stderr,"Side hall return %u XYZ %d %d %d yaw %u\n",room,x,y,z,yaw);
    }
    if (returned == 100) {
        captureName = "east-return.ppm";
        samplePlayer(ram,"east-return");
    }
    if (getenv("SH_SIDE_HALL_WALK")) {
        if (returned > 110 && returned <= 180) buttons = walk;
        return returned > 220 && !captureName;
    }
    return returned > 100 && !captureName;
}

static bool eastLandingDoorInput(const uint8_t *ram, unsigned frame)
{
    static unsigned crossings, age;
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 12 || ++age > 420) exit(1);
    const unsigned player = SysWork+0x4c;
    int x = word(ram,player+24), z = word(ram,player+32);
    unsigned yaw = word(ram,player+38)&4095;
    if ((!crossings && z < 194560) || (crossings == 1 && z > 194764)) {
        unsigned heading = crossings ? 0 : 2048;
        int expectedZ = crossings ? 196402 : 192922;
        if (x != 443187 || z != expectedZ || yaw != heading) exit(1);
        fprintf(stderr,"East landing door arrival %u XYZ %d %d %d yaw %u\n",
                crossings+1,x,word(ram,player+28),z,yaw);
        crossings++;
        age = 0;
    }
    if (crossings == 2) {
        if (age > 100 && age < 160) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        return age > 200;
    }
    if (age > 100 && (!crossings || turnTo(yaw,0)) && frame%24 < 3)
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    return false;
}

static bool churchDialogueInput(const uint8_t *ram, unsigned frame)
{
    static bool began;
    static unsigned sceneAge, after;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned sys = word(ram, SysWork+8);
    if (save[0xa4] != 11) {
        if (!sys && frame%24 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    if (save[0xa5] != 1) exit(1);
    if (sys == 10 && word(ram, EventParam) == 3) {
        began = true;
        if (++sceneAge > 8200) exit(1);
        if (getenv("SH_CHURCH_SKIP") && sceneAge > 180 && sceneAge%21 < 3)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        return false;
    }
    if (sys || !began) return false;
    if (++after == 1) {
        fprintf(stderr,"Dahlia scene lasted %u VBlanks\n",sceneAge);
        samplePlayer(ram, "Dahlia return");
    }
    if (after > 80 && after < 130) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (after > 160 && after < 225) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
    return after > 265;
}

// Walk around the control-room furniture between the entrance and the panel.
static bool bridgeCameraInput(const uint8_t *ram, unsigned age)
{
    static const int32_t waypoints[][2] = {
        {-183500, 1417216}, {-183500, 1421170}, {-172900, 1421170}, {-172900, 1417216},
        {-172900, 1421170}, {-183500, 1421170}, {-183500, 1417216}, {-186368, 1417216}
    };
    static unsigned waypoint, settled;
    const unsigned player = SysWork+0x4c;
    int x = word(ram, player+24), z = word(ram, player+32);
    unsigned yaw = word(ram, player+38)&4095;
    if (age > 2600) {
        fprintf(stderr, "Bridge camera stopped at waypoint %u, XZ %d %d, yaw %u\n", waypoint, x, z, yaw);
        exit(1);
    }
    if (age < 60) return false;
    if (waypoint == 4 && settled < 65) {
        if (turnTo(yaw, 1024)) settled++;
        return false;
    }
    if (waypoint < sizeof waypoints/sizeof waypoints[0]) {
        if (moveTo(x, z, yaw, waypoints[waypoint][0], waypoints[waypoint][1], 280)) {
            fprintf(stderr, "Bridge camera waypoint %u, XZ %d %d\n", waypoint, x, z);
            waypoint++;
        }
        return false;
    }
    return turnTo(yaw, 3072);
}

static bool cameraDoorInput(const uint8_t *ram, unsigned frame)
{
    if (getenv("SH_CHURCH_DIALOGUE")) return churchDialogueInput(ram, frame);
    static unsigned age, arrived;
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned destinationMap = doorArrival.map;
    if (save[0xa4] != cameraPose.map && save[0xa4] != destinationMap) exit(1);
    if (save[0xa4] == cameraPose.map && save[0xa5] == cameraPose.room) {
        if (++age > 350) exit(1);
        if (age > 100 && frame%24 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    const unsigned player = SysWork+0x4c;
    if (++arrived == 1) {
        int x = word(ram,player+24), z = word(ram,player+32);
        int yaw = word(ram,player+38)&4095;
        fprintf(stderr,"Camera door %u -> %u XYZ %d %d %d yaw %d\n",
                cameraPose.room,save[0xa5],x,word(ram,player+28),z,yaw);
        if (save[0xa4] != destinationMap || save[0xa5] != doorArrival.room || llabs((long long)x-doorArrival.x) > 2 ||
            llabs((long long)z-doorArrival.z) > 2 || yaw != doorArrival.yaw) exit(1);
    }
    if (getenv("SH_BRIDGE_CAMERA")) return bridgeCameraInput(ram, arrived);
    if (cameraPose.forward) {
        if (arrived > 60 && arrived < 480) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        return arrived > 520;
    }
    if (arrived > 105 && arrived < 170) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (arrived > 185 && arrived < 225) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (arrived > 230 && arrived < 270) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    return arrived > 320;
}

static bool otherworldDoorInput(const uint8_t *ram, unsigned frame, unsigned room,
                           int x, int y, int z, unsigned yaw)
{
    static unsigned age, arrived;
    unsigned i = otherworldDoor-1;
    if (room == otherworldDoors[i].from) {
        if (++age > 80 && frame%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (age > 350) exit(1);
        return false;
    }
    if (++arrived == 1) {
        if (room != otherworldDoors[i].to || x != otherworldDoors[i].arrivalX ||
            z != otherworldDoors[i].arrivalZ || yaw != (unsigned)otherworldDoors[i].arrivalYaw)
            exit(1);
        fprintf(stderr,"Door %u arrived in %u XYZ %d %d %d yaw %u\n",otherworldDoor,room,x,y,z,yaw);
    }
    if (arrived == 100) {
        const char *label = otherworldDoor <= 8 ? "classroom-route" :
                            otherworldDoor <= 10 ? "southhall-route" :
                            otherworldDoor <= 14 ? "reception-route" : "teacher-door";
        captureName = otherworldDoor <= 8 ? "classroom-route.ppm" :
                      otherworldDoor <= 10 ? "southhall-route.ppm" :
                      otherworldDoor <= 14 ? "reception-route.ppm" : "teacher-door.ppm";
        samplePlayer(ram,label);
    }
    if (!classroomWalk) return arrived > 100 && !captureName;
    if (arrived > 105 && arrived < 170) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (arrived > 192 && arrived < 223) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (arrived > 231 && arrived < 298) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (arrived == 298) fprintf(stderr,"Walk end XYZ %d %d %d yaw %u\n",x,y,z,yaw);
    return arrived > 410 && !captureName;
}

static bool lobbyEventInput(const uint8_t *ram, unsigned frame)
{
    static unsigned idle, start, attempt, seen;
    const uint8_t *save = ram+GameWork+0x30c;
    unsigned sys = word(ram,SysWork+8);
    unsigned p = SysWork+0x4c;
    if (save[0xa4] != 5 || save[0xa5] != 15) exit(1);
    if (lobbyAction == LobbyFan) {
        if (!sys) {
            if (seen) return true;
            if (++idle < 100) return false;
            if (idle < 240) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            if (idle == 250) {
                fprintf(stderr,"Fan contact XYZ %d %d %d yaw %d\n",
                        word(ram,p+24),word(ram,p+28),word(ram,p+32),word(ram,p+38)&4095);
                if (word(ram,p+32) != 581992) exit(1);
                samplePlayer(ram,"fan-contact");
                captureName = "fan-contact.ppm";
            }
            if (idle >= 260 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
            if (idle > 520) exit(1);
        }
        if (sys == 7) {
            if (!start) start = frame;
            seen = 1;
            unsigned age = frame-start;
            if (age == 105) captureName = "fan-page-one.ppm";
            if (age == 230) captureName = "fan-page-two.ppm";
            if ((age >= 115 && age < 126) || (age >= 245 && age < 256))
                buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        }
        return false;
    }
    bool kit = lobbyAction == LobbyFirstAid;
    unsigned flag = kit ? 618 : 619, count = 0;
    bool flagged = !!(save[0x168+flag/8] & (1u << (flag%8)));
    for (unsigned i = 0; i < save[0xab] && i < 40; i++)
        if (save[4*i] == (kit ? 33 : 192)) count += save[4*i+1];
    if (!sys) {
        if (start) {
            fprintf(stderr,"Lobby pickup type %u attempt %u flag %u count %u\n",lobbyAction,attempt+1,flagged,count);
            unsigned expected = attempt ? (kit ? 1 : 15) : 0;
            if (flagged != (attempt != 0) || count != expected) exit(1);
            if (++attempt == 2) return true;
            start = idle = 0;
        }
        if (++idle > 120 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (idle > 480) exit(1);
    } else if (sys == 10 && word(ram,EventParam) == 3) {
        if (!start) {
            start = frame;
            if (!attempt) samplePlayer(ram,"lobby-pickup");
        }
        unsigned age = frame-start;
        if (!attempt && age == 120) captureName = kit ? "reference-lobby-kit.ppm" : "reference-lobby-bullets.ppm";
        if (!attempt && age >= 140 && age < 144) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (age >= 170 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static bool pictureCardInput(const uint8_t *ram, unsigned frame)
{
    static unsigned wait, start, attempt;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 5 || save[0xa5] != 19) exit(1);
    unsigned sys = word(ram,SysWork+8), count = 0;
    bool taken = (save[0x168+93/8] & (1u << (93%8))) != 0;
    for (unsigned i = 0; i < save[0xab] && i < 40; i++)
        if (save[4*i] == 85) count += save[4*i+1];
    if (!sys) {
        if (start) {
            fprintf(stderr,"Card attempt %u elapsed %u VBlanks flag %u count %u\n",
                    attempt+1,frame-start,taken,count);
            if (taken != (attempt != 0) || count != attempt) exit(1);
            if (++attempt == 2) return true;
            start = wait = 0;
        }
        if (++wait > 100 && frame%30 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (wait > 380) exit(1);
    } else if (sys == 10 && word(ram,EventParam) == 12) {
        if (!start) {
            start = frame;
            if (!attempt) samplePlayer(ram,"picture-card");
        }
        unsigned age = frame-start;
        if (!attempt && age == 120) captureName = "picture-card-prompt.ppm";
        if (!attempt && age >= 140 && age < 144) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (age >= 170 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static bool restroomInput(const uint8_t *ram, unsigned frame, unsigned map, unsigned room,
                          int x, int y, int z, unsigned yaw)
{
    static unsigned stage, age, approach;
    static const struct { int map, room, x, z, inYaw, exitYaw; const char *capture; } stops[] = {
        {6, 4, 93675, 81510, 3072, 1024, "women-upper.ppm"},
        {6, 30, -407142, 168755, 1024, 3072, "upper-west.ppm"},
        {5, 4, 93675, 81510, 3072, 1024, "women-lower.ppm"},
        {5, 11, 244121, 170393, 1024, 0, "lower-west.ppm"},
    };
    if (stage >= 4) return !captureName;
    if (abs(x-stops[stage].x) <= 2 && abs(z-stops[stage].z) <= 2 && map == (unsigned)stops[stage].map && room == (unsigned)stops[stage].room) {
        if (!age) {
            if (yaw != (unsigned)stops[stage].inYaw) exit(1);
            fprintf(stderr,"Restroom crossing %u map %u room %u XYZ %d %d %d yaw %u\n",stage+1,map,room,x,y,z,yaw);
        }
        age++;
        if (age == 100) {
            captureName = stops[stage].capture;
            samplePlayer(ram,stops[stage].capture);
            sampleSchoolEnvironment(ram);
            if (!!ram[0xc4169] != (getenv("SH_RESTROOM_DARK") != NULL)) exit(1);
            if (stage == 3) { stage++; return false; }
        }
        if (age > 140) {
            unsigned delta = (stops[stage].exitYaw-yaw)&4095;
            if (delta > 55 && delta < 4041)
                buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
            else if (frame%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        }
        if (age > 780) exit(1);
    } else if (age > 140) {
        stage++;
        age = 0;
        return false;
    } else if (!stage && room == 11 && map == 5) {
        if (++approach >= 45 && approach < 49 && getenv("SH_RESTROOM_DARK"))
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_A;
        if (approach > 100 && frame%25 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else {
        fprintf(stderr,"Unexpected restroom stop %u map %u room %u XYZ %d %d %d yaw %u\n",stage+1,map,room,x,y,z,yaw);
        exit(1);
    }
    return false;
}

static bool northInput(const uint8_t *ram, unsigned frame, enum NorthRoute route)
{
    static unsigned outside, inside, returned;
    bool otherworld = route != NorthFogSchool;
    if (word(ram, GameWork+0x594) != 11) return false;
    if (lobbyAction) return lobbyEventInput(ram,frame);
    if (pictureCard) return pictureCardInput(ram,frame);
    if (word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    bool restroom = otherworldDoor == 14 && save[0xa4] == 6;
    if ((save[0xa4] != (otherworld ? 5 : 3) && !restroom) || save[0] != 98 || save[1] != 1 ||
        !(save[0x168+1079/8] & (1u << (1079%8)))) exit(1);
    if (otherworld && !(save[0x168+91/8] & (1u << (91%8)))) exit(1);
    const char *const views[] = {
        otherworld ? "reference-otherworld-north-entry.ppm" : "reference-north-entry.ppm",
        otherworld ? "reference-otherworld-north-walk.ppm" : "reference-north-walk.ppm",
        otherworld ? "reference-otherworld-north-return.ppm" : "reference-north-return.ppm"
    };
    unsigned room = save[0xa5], p = SysWork+0x4c;
    int x = word(ram,p+24), y = word(ram,p+28), z = word(ram,p+32), yaw = word(ram,p+38)&4095;
    if (route == NorthOtherworldEastHall) return eastHallInput(ram,frame,room,x,y,z,yaw);
    if (restroomRoundtrip) return restroomInput(ram,frame,save[0xa4],room,x,y,z,yaw);
    if (otherworldDoor) return otherworldDoorInput(ram,frame,room,x,y,z,yaw);
    if (room == 23 && !inside) {
        // Circle turns off the light before either load.
        if (route == NorthOtherworldDark && outside >= 60 && outside < 72)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_A;
        if (++outside > 90) {
            if (z < -216800) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            else if (frame%30 < 4) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        }
        return false;
    }
    if (route == NorthOtherworldLobby || route == NorthOtherworldSideHall) {
        inside = 1;
        return northAdjacentInput(ram,frame,room,x,y,z,yaw,route == NorthOtherworldSideHall);
    }
    if (room == 23) {
        if (++returned == 1) {
            if (x != -80691 || y != -2464 || z != -216678 || yaw != 2048) exit(1);
            fprintf(stderr, "North return %u frame %u XYZ %d %d %d yaw %d\n",room,frame,x,y,z,yaw);
        }
        if (returned == 100) {
            captureName = views[2];
            samplePlayer(ram,"north-return");
            sampleSchoolEnvironment(ram);
            if (otherworld && ram[0xc4169] != (route == NorthOtherworldDark)) exit(1);
        }
        if (getenv("SH_COURTYARD_RETURN_WALK")) {
            if (returned > 105 && returned <= 245) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            return returned > 260 && captureName == NULL;
        }
        return returned > 100 && captureName == NULL;
    }
    if (room != 16) exit(1);
    if (++inside == 1) {
        if (x != 546816 || y != -16 || z != 772914 || yaw) exit(1);
        fprintf(stderr, "North entry %u frame %u XYZ %d %d %d yaw %d\n",room,frame,x,y,z,yaw);
    }
    if (inside == 100 || inside == 220) {
        captureName = views[inside == 100 ? 0 : 1];
        samplePlayer(ram,inside == 100 ? "north-entry" : "north-walk");
        sampleSchoolEnvironment(ram);
        if (otherworld && ram[0xc4169] != (route == NorthOtherworldDark)) exit(1);
    }
    if (inside > 110 && inside < 201) {
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    } else if (inside > 225) {
        unsigned delta = (2048-yaw)&4095;
        if (delta > 30 && delta < 4066)
            buttons = 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
        else if (z > 772900) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        else if (frame%30 < 4) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    if (inside%30 == 0)
        fprintf(stderr, "North hall age %u frame %u XYZ %d %d %d yaw %d\n",inside,frame,x,y,z,yaw);
    return false;
}

static void seedLabRoute(uint8_t *ram)
{
    uint8_t *slot = ram + GameWork+0x90;
    slot[0xa4] = 4;
    slot[0xa5] = 31;
    int32_t health = 100*4096, x = -208896, z = 292864;
    int16_t yaw = 3072;
    memcpy(slot+0x240,&health,4);
    memcpy(slot+0x244,&x,4);
    memcpy(slot+0x248,&yaw,2);
    memcpy(slot+0x24c,&z,4);
    ram[MenuEntry]=1;
}

static unsigned aimOr(int yaw, int target, unsigned fallback)
{
    unsigned delta = (target-yaw)&4095;
    if (delta <= 30 || delta >= 4066) return fallback;
    return 1u << (delta < 2048 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT);
}

static bool labRouteInput(const uint8_t *ram, unsigned frame)
{
    static unsigned age, leg;
    static const struct {
        unsigned room;
        int x, z, yaw;
        const char *capture;
    } visits[] = {
        {31, -208896, 292864, 3072, NULL},
        {33, -62668, 784384, 3072, "reference-lab-upper.ppm"},
        {34, -261324, 398130, 0, "reference-lab-entry.ppm"},
        {33, -118374, 789299, 2048, "reference-lab-hall-return.ppm"},
        {31, -208896, 292864, 1024, "reference-lab-east-return.ppm"},
    };
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 4) exit(1);
    unsigned room = save[0xa5], p = SysWork+0x4c;
    int x = word(ram,p+24), y = word(ram,p+28), z = word(ram,p+32), yaw = word(ram,p+38)&4095;
    if (room != visits[leg].room) {
        if (leg+1 >= sizeof visits/sizeof visits[0] || room != visits[++leg].room) exit(1);
        age = 0;
        fprintf(stderr,"Lab route leg %u room %u frame %u XYZ %d %d %d yaw %d\n",leg,room,frame,x,y,z,yaw);
        if (x != visits[leg].x || z != visits[leg].z || yaw != visits[leg].yaw) exit(1);
    }
    if (++age == 100 && visits[leg].capture) {
        captureName = visits[leg].capture;
        samplePlayer(ram, captureName);
        sampleSchoolEnvironment(ram);
    }
    if (age <= 110) return false;

    unsigned action = frame%30 < 4 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    unsigned forward = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    switch (leg) {
    case 0:
        buttons = action;
        break;
    case 1:
        if (x > -118030 && yaw >= 2900 && yaw <= 3200) buttons = forward;
        else buttons = aimOr(yaw, 0, z < 789330 ? forward : action);
        break;
    case 2:
        buttons = aimOr(yaw, 2048, action);
        break;
    case 3:
        if (z > 784600) buttons = aimOr(yaw, 2048, forward);
        else if (x < -62800) buttons = aimOr(yaw, 1024, forward);
        else buttons = aimOr(yaw, 1024, action);
        break;
    case 4:
        if (getenv("SH_LAB_RETURN_WALK")) {
            if (age < 260) buttons = forward;
            return age > 280;
        }
        return captureName == NULL;
    }
    return false;
}

static void seedLabBench(uint8_t *ram)
{
    seedLabRoute(ram);
    uint8_t *slot = ram + GameWork+0x90;
    slot[0xa5] = 34;
    int32_t x = -261344, z = 411280;
    int16_t yaw = 1024;
    memcpy(slot+0x244,&x,4);
    memcpy(slot+0x248,&yaw,2);
    memcpy(slot+0x24c,&z,4);
}

static bool labBenchInput(const uint8_t *ram)
{
    static unsigned age;
    if (word(ram,GameWork+0x594) != 11 || word(ram,SysWork+8)) return false;
    const uint8_t *save = ram+GameWork+0x30c;
    if (save[0xa4] != 4 || save[0xa5] != 34) exit(1);
    unsigned p = SysWork+0x4c;
    if (age == 120 || age == 300)
        fprintf(stderr,"Lab bench %u XYZ %d %d %d yaw %d\n",age,word(ram,p+24),
                word(ram,p+28),word(ram,p+32),word(ram,p+38)&4095);
    if (age >= 120 && age < 300) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    return ++age > 315;
}

static void seedEquipment(uint8_t *ram)
{
    seedLabRoute(ram);
    uint8_t *slot=ram+GameWork+0x90;
    slot[0xa5]=33;
    int32_t x=-131481, z=789299;
    int16_t yaw=0;
    memcpy(slot+0x244,&x,4);
    memcpy(slot+0x248,&yaw,2);
    memcpy(slot+0x24c,&z,4);
}

static bool equipmentInput(const uint8_t *ram, unsigned frame)
{
    static unsigned roomAge, lastRoom, leg;
    if (word(ram,GameWork+0x594)!=11 || word(ram,SysWork+8)) return false;
    const uint8_t *save=ram+GameWork+0x30c;
    if (save[0xa4]!=4) exit(1);
    unsigned room=save[0xa5], p=SysWork+0x4c;
    if (room!=lastRoom) {
        lastRoom=room;
        roomAge=0;
        static const struct { unsigned room; int x, z, yaw; } legs[] = {
            {33, -131481, 789299, 0}, {35, -403865, 398130, 0}, {33, -131481, 789299, 2048}
        };
        if (leg >= sizeof legs/sizeof legs[0]) exit(1);
        int x=word(ram,p+24), y=word(ram,p+28), z=word(ram,p+32), yaw=word(ram,p+38)&4095;
        if (room!=legs[leg].room || x!=legs[leg].x || z!=legs[leg].z || y || yaw!=legs[leg].yaw) exit(1);
        fprintf(stderr,"Equipment leg %u room %u XYZ %d %d %d yaw %d\n",++leg,room,x,y,z,yaw);
    }
    if (++roomAge==100 && leg>=2) {
        captureName=leg==2 ? "reference-equipment-entry.ppm" : "reference-equipment-return.ppm";
        samplePlayer(ram,captureName);
        sampleSchoolEnvironment(ram);
    }
    if (roomAge<=110) return false;
    unsigned action=frame%30<4 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    switch (leg) {
    case 1: buttons=action; break;
    case 2: buttons=aimOr(word(ram,p+38)&4095,2048,action); break;
    case 3: return captureName==NULL && room==33;
    }
    return false;
}

static void seedChemical(uint8_t *ram)
{
    seedLabRoute(ram);
    uint8_t *slot=ram+GameWork+0x90;
    slot[0xa5]=35;
    int32_t x=-412058, z=411238;
    int16_t yaw=3072;
    memcpy(slot+0x244,&x,4);
    memcpy(slot+0x248,&yaw,2);
    memcpy(slot+0x24c,&z,4);
}

static bool chemicalInput(const uint8_t *ram, unsigned frame)
{
    static unsigned idle, start, attempt, prevAnim=99, prevStep=99, shelfAge;
    if (word(ram,GameWork+0x594)!=11) return false;
    const uint8_t *save=ram+GameWork+0x30c;
    if (save[0xa4]!=4 || save[0xa5]!=35) exit(1);
    int sys=word(ram,SysWork+8);
    bool taken=save[0x168+68/8] & (1u << (68%8));
    unsigned count=0;
    for (unsigned i=0; i<save[0xab] && i<40; i++)
        if (save[4*i]==96) count += save[4*i+1];
    if (!sys) {
        if (shelfAge) {
            fprintf(stderr,"Empty Chemical shelf message closed after %u VBlanks\n",shelfAge);
            return taken && count==1;
        }
        if (start) {
            fprintf(stderr,"Chemical attempt %u flag %u count %u\n",attempt+1,taken,count);
            if (attempt ? (!taken || count!=1) : (taken || count)) exit(1);
            attempt++;
            start=idle=0;
        }
        if (++idle==100 && !attempt) {
            captureName="reference-chemical-idle.ppm";
            samplePlayer(ram,captureName);
        }
        if (idle>120 && frame%32<3) buttons=1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (sys==7 && attempt==2) {
        if (++shelfAge==55) captureName="reference-chemical-empty.ppm";
        if (shelfAge>=75 && frame%32<3) buttons=1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (sys==10 && word(ram,EventParam)==5) {
        if (!start) {
            start=frame;
            prevAnim=prevStep=99;
        }
        unsigned age=frame-start;
        unsigned anim=word(ram,0xae1ac), step=word(ram,SysWork+16);
        if (anim!=prevAnim || step!=prevStep) {
            fprintf(stderr,"Chemical age %u step %u anim %u scale %d\n",age,step,anim,word(ram,0xae1b0));
            prevAnim=anim; prevStep=step;
        }
        if (age==55 && !attempt) captureName="reference-chemical-full-model.ppm";
        if (age==110 && !attempt) captureName="reference-chemical-prompt.ppm";
        if (!attempt && age>=140 && age<144) buttons=1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (age>=170 && frame%32<3) buttons=1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static void seedStatue(uint8_t *ram)
{
    seedLabBench(ram);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0] = 96;
    slot[1] = 1;
    slot[2] = 1;
    slot[0xab] = 1;
    slot[0x168+68/8] |= 1u << (68%8);
    int32_t x = -242483, z = 404684;
    int16_t yaw = 0;
    memcpy(slot+0x244, &x, 4);
    memcpy(slot+0x248, &yaw, 2);
    memcpy(slot+0x24c, &z, 4);
}

static bool statueInput(uint8_t *ram, unsigned frame, bool skip)
{
    static unsigned inspect, apply, idle, gold, attempt, previous = 99;
    static bool used;
    if (word(ram,GameWork+0x594) != 11) return false;
    unsigned sys = word(ram,SysWork+8), event = word(ram,EventParam), step = word(ram,SysWork+12);
    const uint8_t *save = ram + GameWork + 0x30c;
    bool dissolved = save[0x168+74/8] & (1u << (74%8));
    bool taken = save[0x168+69/8] & (1u << (69%8));
    if (save[0xa4] != 4 || save[0xa5] != 34) exit(1);

    const unsigned cross = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    if (!sys) {
        unsigned chemicalCount = 0, goldCount = 0;
        for (unsigned i = 0; i < save[0xab] && i < 40; i++) {
            if (save[i*4] == 96) chemicalCount += save[i*4+1];
            if (save[i*4] == 97) goldCount += save[i*4+1];
        }
        if (chemicalCount != 1) exit(1);
        if (gold) {
            fprintf(stderr,"Gold attempt %u flag %u count %u\n", attempt+1, taken, goldCount);
            if (!dissolved || (attempt ? (!taken || goldCount != 1) : (taken || goldCount))) exit(1);
            if (++attempt == 2) return true;
            gold = idle = 0;
        }
        if (apply) {
            fprintf(stderr,"Statue final age %u flag %u Chemical count %u\n", apply, dissolved, chemicalCount);
            if (!dissolved) exit(1);
            apply = idle = 0;
        }
        ++idle;
        if (dissolved) {
            if (idle == 105 && !attempt) {
                captureName = "reference-statue-open.ppm";
                samplePlayer(ram,captureName);
            }
            if (idle > 125 && frame%32 < 4) buttons = cross;
        } else if (!inspect && idle > 120 && frame%32 < 3) {
            buttons = cross;
        } else if (inspect && !used && idle > 55) {
            // Seed the item use after the original facing trigger registers it.
            bool canUse = false;
            for (unsigned i = 0; i < 5; i++) if (word(ram,0xbcdc0+4*i) == 96) canUse = true;
            if (!canUse) exit(1);
            int32_t item = 96;
            memcpy(ram+SysWork+0x19c, &item, sizeof item);
            used = true;
        }
    } else if (sys == 10 && event == 4) {
        ++inspect;
        idle = 0;
        if (inspect == 130) captureName = "reference-statue-inspect.ppm";
        if (inspect >= 170 && frame%32 < 3) buttons = cross;
    } else if (sys == 10 && event == 6) {
        ++apply;
        if (step != previous) {
            fprintf(stderr,"Statue dissolve age %u step %u flag %u\n", apply, step, dissolved);
            previous = step;
        }
        if (skip && apply >= 110 && apply < 114) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        if (!skip && (apply == 180 || apply == 420)) {
            captureName = apply == 180 ? "reference-statue-pour.ppm" : "reference-statue-dissolve.ppm";
            samplePlayer(ram,captureName);
        }
    } else if (sys == 10 && event == 7) {
        ++gold;
        if (gold == 100 && !attempt) captureName = "reference-statue-gold.ppm";
        if (!attempt && gold >= 140 && gold < 144) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (gold >= 170 && frame%32 < 3) buttons = cross;
    }
    return false;
}

static void seedTower(uint8_t *ram, unsigned inspection)
{
    seedCourtyard(ram);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0xa5] = 23;
    slot[0x168+71/8] &= ~(1u << (71%8));
    static const struct { int32_t x, z; int16_t yaw; } poses[] = {
        {-54744, -278671, 1536}, {-49971, -275763, 2048}, {-57651, -283034, 1024}, {-59300, -274150, 1536}
    };
    memcpy(slot+0x244, &poses[inspection-1].x, 4);
    memcpy(slot+0x248, &poses[inspection-1].yaw, 2);
    memcpy(slot+0x24c, &poses[inspection-1].z, 4);
}

static bool towerInput(const uint8_t *ram, unsigned frame, unsigned inspection)
{
    static unsigned idle, age;
    static int phase = -1;
    static bool seen;
    if (word(ram, GameWork+0x594) != 11) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    if (save[0xa4] != 3 || save[0xa5] != 23 || save[0] != 98 || save[1] != 1 ||
        (save[0x168+71/8] & (1u << (71%8))) || (save[0x168+72/8] & 3) ||
        !(save[0x168+1079/8] & (1u << (1079%8)))) exit(1);
    int sys = word(ram, SysWork+8);
    if (!sys) {
        if (seen) {
            fprintf(stderr, "Tower returned to gameplay at VBlank %u\n",frame);
            return captureName == NULL;
        }
        if (++idle >= 120 && frame%30 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        return false;
    }
    static const int events[] = {10, 4, 7};
    if (sys != 10 || word(ram,EventParam) != events[inspection-1]) return false;
    if (!seen) samplePlayer(ram, "tower pose");
    seen = true;
    int step = word(ram,SysWork+12), part = word(ram,SysWork+16);
    int next = 256*step+part;
    if (next != phase) {
        phase = next;
        age = 0;
        fprintf(stderr, "Tower step %d part %d at VBlank %u\n",step,part,frame);
    }
    age++;
    bool lock = inspection == 1 && step == 2;
    bool message = step == (inspection == 1 ? 4 : 0) && (inspection == 1 || part == 4);
    if (age == 100 && (lock || message)) {
        static const char *const names[] = {
            "reference-tower-clock.ppm", "reference-tower-sun.ppm", "reference-tower-moon.ppm"
        };
        captureName = lock ? "reference-tower-lock.ppm" : names[inspection-1];
    }
    if (age > 115 && (lock || message) && frame%30 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    return false;
}

static void seedClockPassage(uint8_t *ram)
{
    seedTower(ram, 1);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0x168+71/8] |= 1u << (71%8);
    slot[0x168+72/8] |= (1u << (72%8)) | (1u << (73%8));
}

enum ClockRoute { ClockDescend, ClockReturnSouth, ClockAscendNorth, ClockReturnFromFar, ClockEnterOtherworld, ClockSkipOtherworld, ClockOtherworldLight };

static void sampleOtherworldLight(const uint8_t *ram, unsigned age)
{
    const unsigned env = 0xc4168; // g_WorldEnvRenderWork
    const unsigned lamp = env+0x4c;
    fprintf(stderr, "Otherworld light %u fog %u range %d..%d color %u,%u,%u "
            "brightness %d ambient %d tint %u,%u,%u lamp XYZ %d,%d,%d "
            "direction %d,%d,%d intensity %d\n",
            age, ram[env+1], word(ram,env+0xc), word(ram,env+0x10),
            ram[env+0x1c], ram[env+0x1d], ram[env+0x1e], word(ram,env+8), word(ram,env+0x20),
            ram[env+0x28], ram[env+0x29], ram[env+0x2a],
            word(ram,lamp+0x14), word(ram,lamp+0x18), word(ram,lamp+0x1c),
            (int16_t)word(ram,lamp+0xc), (int16_t)word(ram,lamp+0xe),
            (int16_t)word(ram,lamp+0x10), word(ram,lamp+8));
}

static bool otherworldEntry(const uint8_t *ram, unsigned frame, unsigned room, unsigned sys,
                            unsigned event, enum ClockRoute route)
{
    bool skip = route == ClockSkipOtherworld;
    bool light = route == ClockOtherworldLight;
    static unsigned introStart, age, lastStep = 99, lastXa;
    unsigned player = SysWork+0x4c;
    if (room != 23) exit(1);
    if (!introStart && sys == 10 && event == 5) {
        introStart = frame;
        fprintf(stderr,"\nOtherworld courtyard intro at VBlank %u\n",frame);
    }
    if (!introStart) return false;
    if (sys == 10 && event == 5) {
        unsigned step = word(ram,SysWork+12), elapsed = frame-introStart;
        unsigned xa = word(ram,0xc165c)&65535; // g_Sd_AudioWork.xaAudioIdx
        if (step != lastStep || xa != lastXa) {
            fprintf(stderr,"Intro %u step %u XA %u XYZ %d %d %d yaw %d\n",
                    elapsed,step,xa,word(ram,player+24),word(ram,player+28),
                    word(ram,player+32),word(ram,player+38)&4095);
            lastStep = step;
            lastXa = xa;
        }
        if (elapsed == 260) {
            captureName = "reference-otherworld-dialogue-1.ppm";
            if (light) sampleOtherworldLight(ram, 0);
        }
        if (elapsed == 740) captureName = "reference-otherworld-dialogue-2.ppm";
        if (elapsed == 1440) captureName = "reference-otherworld-dialogue-3.ppm";
        if (skip && elapsed >= 198 && elapsed < 209) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_START;
    }
    if (sys) return false;
    if (!age++) {
        int x = word(ram,player+24), y = word(ram,player+28), z = word(ram,player+32);
        if (x != (skip ? -74465 : -74458) || y || z != (skip ? -254935 : -254955) ||
            (word(ram,player+38)&4095) != 3584)
            exit(1);
        fprintf(stderr,"Otherworld intro restored control after %u VBlanks, XYZ %d %d %d yaw %d\n",
                frame-introStart,word(ram,player+24),word(ram,player+28),word(ram,player+32),
                word(ram,player+38)&4095);
    }
    if (light) {
        if (age == 60 || age == 133 || age == 210 || age == 270 || age == 390) {
            static char name[40];
            snprintf(name,sizeof name,"reference-otherworld-light-%u.ppm",age);
            captureName = name;
            sampleOtherworldLight(ram,age);
            samplePlayer(ram,name);
            bool dark = age == 133;
            if (ram[0xc4169] != dark || word(ram,0xc41bc) != (dark ? 0 : 2867))
                exit(1);
        }
        if ((age >= 90 && age <= 101) || (age >= 150 && age <= 164))
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_A; // PlayStation Circle
        if (age >= 218 && age <= 244)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
        if (age >= 281 && age <= 348)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        return age > 390 && !captureName;
    }
    if (age == 60) {
        samplePlayer(ram,"otherworld-courtyard");
        captureName = "reference-otherworld-courtyard.ppm";
    }
    if (getenv("SH_COURTYARD_INTRO_WALK")) {
        if (age >= 75 && age < 180) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        return age > 220 && !captureName;
    }
    return age > 60 && !captureName;
}

static bool clockPassage(const uint8_t *ram, unsigned frame, enum ClockRoute route)
{
    static enum { Courtyard, Arrival, Door, Notice, Hatch, Passage, FarTower, FarDescent } stage;
    static unsigned age, climb, climbStart, ascent, ascentStart;
    if (word(ram,GameWork+0x594) != 11) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    unsigned room = save[0xa5], sys = word(ram,SysWork+8);
    unsigned event = word(ram,EventParam), step = word(ram,SysWork+12);
    unsigned player = SysWork+0x4c;
    int x = word(ram,player+24), z = word(ram,player+32), yaw = word(ram,player+38)&4095;
    unsigned action = frame%28 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    const unsigned forward = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    bool enterOtherworld = route == ClockEnterOtherworld || route == ClockSkipOtherworld ||
                           route == ClockOtherworldLight;
    if (enterOtherworld && save[0xa4] == 5)
        return otherworldEntry(ram,frame,room,sys,event,route);
    if (save[0xa4] != 3 || (save[0x168+72/8] & 3) != 3 || save[0] != 98 || save[1] != 1)
        exit(1);
    if (stage == Door && sys == 7 && event == 21) {
        fprintf(stderr,"Interior door stop XZ %d %d yaw %d\n",x,z,yaw);
        stage = Notice;
        age = 0;
    }
    if (stage == Notice && sys == 7) {
        if (++age == 110) captureName = "reference-clock-door-inside.ppm";
        if (age > 120) buttons = action;
        return false;
    }
    if (stage == Hatch && room == 22 && sys == 10 && event == 15) {
        if (!climbStart) climbStart = frame;
        if (step == 3 && ++climb == 75) {
            samplePlayer(ram,"clock-ladder");
            captureName = "reference-clock-ladder.ppm";
        }
    }
    if (stage == Passage && sys == 10 && event == 16) {
        if (!ascentStart) ascentStart = frame;
        if (step == 4 && ++ascent == 75) {
            samplePlayer(ram,"clock-ascent");
            captureName = "reference-clock-ascent.ppm";
        }
    }
    if (stage == FarTower && room == 22) {
        if (sys == 10 && event == 15) {
            stage = FarDescent;
            climbStart = frame;
            age = 0;
        }
        return false;
    }
    if (sys) return false;
    ++age;
    switch (stage) {
    case Courtyard:
        if (room == 23) {
            if (age > 80) buttons = action;
            break;
        }
        if (room != 20 || x != -409600 || z != -244121 || yaw != 2048) exit(1);
        stage = Arrival;
        age = 0;
        break;
    case Arrival:
        if (age == 100) {
            samplePlayer(ram,"clock-entry");
            captureName = "reference-clock-entry.ppm";
            stage = Door;
            age = 0;
        }
        break;
    case Door:
        if (age > 450) exit(1);
        buttons = aimOr(yaw,0,age < 280 ? forward : action);
        break;
    case Notice:
        stage = Hatch;
        age = 0;
        break;
    case Hatch:
        if (room == 20) {
            buttons = aimOr(yaw,2048,z > -247500 || age < 240 ? forward : action);
            if (age == 235) fprintf(stderr,"Ladder stop XZ %d %d yaw %d\n",x,z,yaw);
        } else if (room == 22 && climbStart) {
            if (x != -245760 || z != -260915 || yaw != 0) exit(1);
            fprintf(stderr,"Ladder event elapsed %u VBlanks\n",frame-climbStart);
            stage = Passage;
            age = 0;
        }
        break;
    case Passage:
        if (age == 60) {
            samplePlayer(ram,"clock-passage");
            captureName = "reference-clock-passage.ppm";
        }
        if (route == ClockDescend) return age > 60 && !captureName;
        if (ascentStart && room != 22) {
            bool south = route == ClockReturnSouth;
            int32_t expectedX = south ? -409600 : -573440;
            int32_t expectedZ = south ? -247398 : -244121;
            int expectedYaw = south ? 0 : 2048;
            if (room != (south ? 20 : 21) || x != expectedX || z != expectedZ || yaw != expectedYaw)
                exit(1);
            fprintf(stderr,"\nAscent to room %u after %u VBlanks, XZ %d %d yaw %d\n",
                    room,frame-ascentStart,x,z,yaw);
            if (route == ClockReturnSouth || route == ClockAscendNorth) return true;
            stage = FarTower;
            age = 0;
            break;
        }
        if (age == 530 || (route == ClockReturnSouth && age == 1140))
            fprintf(stderr,"\nPassage stop XYZ %d %d %d yaw %d\n",x,word(ram,player+28),z,yaw);
        if (age > 80 && age < 540) buttons = forward;
        if (route != ClockReturnSouth && age >= 540) buttons = action;
        if (route == ClockReturnSouth && age >= 620 && age < 1150)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (route == ClockReturnSouth && age >= 1150)
            buttons = aimOr(yaw,2048,action);
        if (age > 1350) exit(1);
        break;
    case FarTower:
        if (room != 21) exit(1);
        if (age == 100) {
            samplePlayer(ram,"far-tower");
            captureName = "reference-far-tower.ppm";
        }
        if (enterOtherworld) {
            if (age > 120) buttons = age < 280 ? forward : action;
        } else if (age > 120) {
            buttons = aimOr(yaw,0,age < 390 ? forward : action);
        }
        if (age == (enterOtherworld ? 270u : 380u))
            fprintf(stderr,"Far tower stop XZ %d %d yaw %d\n",x,z,yaw);
        if (age > 700) exit(1);
        break;
    case FarDescent:
        if (age == 1) {
            if (room != 22 || x != -245760 || z != -230604 || yaw != 2048) exit(1);
            fprintf(stderr,"Far descent restored control after %u VBlanks, XYZ %d %d %d yaw %d\n",
                    frame-climbStart,x,word(ram,player+28),z,yaw);
        }
        if (age == 60) {
            samplePlayer(ram,"far-passage");
            captureName = "reference-far-passage.ppm";
        }
        if (age > 60 && getenv("SH_PASSAGE_WALK")) {
            buttons = aimOr(yaw, 2048, forward);
            return age > 100 && z < -259700;
        }
        return age > 60 && !captureName;
    }
    return false;
}

static bool towerStairsInput(const uint8_t *ram)
{
    static unsigned age;
    if (word(ram, GameWork+0x594) != 11 || word(ram, SysWork+8)) return false;
    const uint8_t *save = ram + GameWork + 0x30c;
    if (save[0xa4] != 3 || save[0xa5] != 23) exit(1);
    unsigned p = SysWork+0x4c;
    if (age >= 120 && age < 330)
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (age >= 360 && age < 540)
        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
    if (!(age%6))
        fprintf(stderr,"Tower stair %u XYZ %d %d %d yaw %d\n",age,word(ram,p+24),
                word(ram,p+28), word(ram,p+32), word(ram,p+38)&4095);
    return ++age > 600;
}

static void seedTowerUse(uint8_t *ram, bool silver)
{
    seedTower(ram, silver ? 3 : 2);
    uint8_t *slot = ram + GameWork + 0x90;
    slot[4] = 97;
    slot[5] = 1;
    slot[0xab] = 2;
    slot[0x168+69/8] |= 1u << (69%8);
}

static bool towerUse(uint8_t *ram, unsigned frame, bool silver)
{
    static unsigned idle, phaseAge, moveAge;
    static unsigned lastStep = 99;
    static bool used, placed, inspected;
    if (word(ram,GameWork+0x594) != 11) return false;
    unsigned sys = word(ram,SysWork+8), event = word(ram,EventParam), step = word(ram,SysWork+12);
    const uint8_t *save = ram + GameWork + 0x30c;
    unsigned selectedFlag = silver ? 72 : 71;
    bool flag = save[0x168+selectedFlag/8] & (1u << (selectedFlag%8));
    if (save[0xa4] != 3 || save[0xa5] != 23) exit(1);
    if (!sys) {
        if (inspected) return flag && captureName == NULL;
        if (used && !placed && moveAge) {
            unsigned gold = 0, silverCount = 0;
            for (unsigned i = 0; i < save[0xab] && i < 40; i++) {
                if (save[4*i] == 97) gold += save[4*i+1];
                if (save[4*i] == 98) silverCount += save[4*i+1];
            }
            bool boiler = save[0x168+73/8] & (1u << (73%8));
            fprintf(stderr,"Placement final age %u flag %u boiler %u inventory %u %u\n",
                    moveAge,flag,boiler,gold,silverCount);
            if (!flag || boiler || gold != 1 || silverCount != 1) exit(1);
            placed = true;
            idle = 0;
        }
        if (++idle >= 100 && !used) {
            unsigned item = silver ? 98 : 97;
            bool canUse = false;
            for (unsigned i = 0; i < 5; i++) if (word(ram,0xbcdc0+4*i) == (int)item) canUse = true;
            if (flag) exit(1);
            if (!canUse) {
                if (idle >= 200) exit(1);
                return false;
            }
            // The same item routing field used by the original inventory.
            memcpy(ram+SysWork+0x19c,&item,sizeof item);
            used = true;
        }
        if (placed && idle > 100 && frame%30 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (sys == 10 && event == (silver ? 9u : 6u)) {
        ++moveAge;
        if (step != lastStep) {
            fprintf(stderr,"Placement age %u step %u\n",moveAge,step);
            phaseAge = 0;
            lastStep = step;
        }
        ++phaseAge;
        if (step == 8 && phaseAge == 9) captureName = "reference-tower-placement-mid.ppm";
        if (step == 11 && phaseAge == 60) captureName = "reference-tower-placement-full.ppm";
        if (step == 11 && phaseAge > 100 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (sys == 10 && event == (silver ? 8u : 5u)) {
        if (!inspected) {
            inspected = true;
            idle = 0;
        }
        if (++idle == 135) captureName = "reference-tower-filled.ppm";
        if (idle > 150 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

static unsigned pianoInput(const uint8_t *ram, unsigned frame)
{
    int32_t count = word(ram, PianoMatched);
    if (word(ram, SysWork + 0x10) || count < 0 || count >= 5) return 0;
    const int targets[] = {-52, 48, 64, 23, -64};
    int delta = targets[count] - (word(ram, PianoCursorX) >> 12);
    if (delta > 2) return 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (delta < -2) return 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
    return frame%8 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
}

// Measured pad holds from the second pickup to the door and back. Only
// gameplay VBlanks count, so disc loading consumes no controller inputs.
static unsigned doorInput(unsigned tick)
{
    enum { L = RETRO_DEVICE_ID_JOYPAD_LEFT, R = RETRO_DEVICE_ID_JOYPAD_RIGHT,
           U = RETRO_DEVICE_ID_JOYPAD_UP, A = RETRO_DEVICE_ID_JOYPAD_B, Neutral = 16 };
    static const struct { unsigned end, key; } holds[] = {
        {57,L}, {91,U}, {93,L}, {167,U}, {169,L}, {183,U}, {184,L},
        {217,R}, {239,U}, {241,R}, {257,U}, {259,R}, {272,Neutral}, {273,A},
        {393,Neutral}, {460,L}, {469,Neutral}, {470,A}
    };
    for (unsigned i = 0; i < sizeof holds/sizeof holds[0]; i++)
        if (tick < holds[i].end)
            return holds[i].key == Neutral ? 0 : 1u << holds[i].key;
    return 0;
}

// Follow the centre of the second-floor corridor to MAP_POINTS[36].
static unsigned eastDoorInput(const uint8_t *ram)
{
    unsigned p = SysWork + 0x4c;
    int x = word(ram, p+0x18), z = word(ram, p+0x20);
    int yaw = word(ram, p+0x26) & 4095;
    static unsigned stage, attempts;
    unsigned up = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    unsigned right = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (stage == 0 && z < 81760) return up;
    if (stage < 2 && yaw < 1010) {
        stage = 1;
        return right;
    }
    stage = 2;
    if (x >= -44300) return ++attempts % 24 < 4 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
    int correction = 1024 + (z-81920)/4 - yaw;
    if (correction > 20) return up | right;
    if (correction < -20) return up | (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
    return up;
}

static unsigned stairsInput(const uint8_t *ram)
{
    unsigned p = SysWork + 0x4c;
    int x = word(ram, p+0x18), z = word(ram, p+0x20);
    int yaw = word(ram, p+0x26) & 4095;
    static unsigned leg;
    if (leg == 0 && x < -204800) return 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (leg < 2 && yaw < 2030) {
        leg = 1;
        return 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    }
    if (leg < 3 && z > 174700) {
        leg = 2;
        return 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    }
    if (leg < 4 && yaw > 1040) {
        leg = 3;
        return 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
    }
    leg = 4;
    return 1u << RETRO_DEVICE_ID_JOYPAD_UP;
}

static unsigned infirmaryInput(const uint8_t *ram, unsigned room, unsigned tick)
{
    const unsigned p = SysWork + 0x4c;
    int x = word(ram, p+24), z = word(ram, p+32), yaw = word(ram, p+38) & 4095;
    const unsigned up = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    const unsigned left = 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
    const unsigned right = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    static unsigned leg;
    if (room == 12) {
        if (!leg && x > 442777) return up;
        if (leg < 2 && yaw > 1000) { leg = 1; return right; }
        if (leg < 3 && z < 200950) { leg = 2; return up; }
        if (leg < 4 && (yaw < 100 || yaw > 3100)) { leg = 3; return left; }
        if (x > 438202) { leg = 4; return up; }
    } else if (room == 13) {
        if (x > 591700) return up;
        if (yaw > 2060) return left;
        if (z > 77000) return up;
    } else {
        if (z > 576000 && yaw == 2048) return up;
        if (yaw > 1040) return left;
        if (x < 251250) return up;
    }
    return tick % 40 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
}

// The common item event keeps Harry standing. Seed beside a pickup and
// let the retail loader, controller and event code handle both responses.
static void seedMedicalItem(uint8_t *ram, bool kit)
{
    uint8_t *slot = ram + GameWork + 0x90;
    slot[0xa4] = 3;
    slot[0xa5] = 9;
    int32_t health = 100 * 4096, x = kit ? 250055 : 250961, z = kit ? 583680 : 584790;
    int16_t yaw = kit ? 3072 : 0;
    memcpy(slot + 0x240, &health, 4);
    memcpy(slot + 0x244, &x, 4);
    memcpy(slot + 0x248, &yaw, 2);
    memcpy(slot + 0x24c, &z, 4);
    ram[MenuEntry] = 1;
}

static bool medicalItemInput(const uint8_t *ram, unsigned frame, bool kit)
{
    static unsigned start, attempt, lastStep = 99, lastAnim = 99, idle;
    const uint8_t *save = ram + GameWork + 0x30c;
    int state = word(ram, GameWork + 0x594), sys = word(ram, SysWork+8);
    unsigned flag = kit ? 609 : 608;
    bool flagged = !!(save[0x168+flag/8] & (1u << (flag%8)));
    unsigned count = 0;
    for (unsigned i = 0; i < save[0xab] && i < 40; i++)
        if (save[4*i] == (kit ? 33 : 32)) count += save[4*i+1];
    if (state != 11 || save[0xa5] != 9) return false;
    if (sys == 0) {
        if (start) {
            fprintf(stderr, "Pickup %u returned at VBlank %u with flag %u and count %u\n",
                    attempt+1, frame, flagged, count);
            if (attempt ? (!flagged || count != 1) : (flagged || count)) exit(1);
            if (++attempt == 2) return true;
            start = idle = 0;
        }
        if (++idle > 120 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    } else if (sys == 10 && word(ram, EventParam) == 3) {
        if (!start) {
            start = frame;
            lastStep = lastAnim = 99;
            if (!attempt) {
                samplePlayer(ram, "medical");
                captureName = kit ? "kit-idle.ppm" : "drink-idle.ppm";
            }
        }
        unsigned step = word(ram, SysWork+16), anim = word(ram, 0xae1ac);
        unsigned age = frame-start;
        if (step != lastStep || anim != lastAnim) {
            fprintf(stderr, "Pickup %u age %u step %u anim %u scale %d flag %u count %u pose %d\n",
                    attempt+1, age, step, anim, word(ram, 0xae1b0), flagged, count,
                    (int16_t)word(ram, SysWork+0x4c+0xc));
            lastStep = step;
            lastAnim = anim;
        }
        if (!attempt && age == 120)
            captureName = kit ? "reference-kit.ppm" : "reference-drink.ppm";
        if (!attempt && age >= 140 && age < 144) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (age >= 170 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
    }
    return false;
}

// The first file on an empty PS1 card contains one 512-byte icon header,
// a 256-byte save index, 128 bytes of options and eleven 640-byte slots.
static bool savedInfirmary(void)
{
    if (retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) < 128*1024) return false;
    const uint8_t *card = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (!card || card[128] != 0x51 || memcmp(card+128+10, "BASLUS-00707SILENT00", 20))
        return false;
    const uint8_t *slot = card+8192+512+256+128;
    uint8_t checksum = 0;
    for (unsigned i = 0; i < 640; i++) checksum ^= slot[i];
    if (checksum != slot[636] || checksum != slot[637] || slot[638] != 0xdc || slot[639] != 0xdc ||
        slot[0xa4] != 3 || slot[0xa5] != 9 || slot[0xa8] != 4 ||
        !(slot[0x168+1079/8] & (1u<<(1079%8))) || !(slot[0x168+70/8] & (1u<<(70%8))))
        return false;
    if (slot[0xab] > 40) return false;
    for (unsigned i = 0; i < slot[0xab]; i++) {
        if (slot[4*i] == 98 && slot[4*i+1] == 1) {
            fprintf(stderr,"Saved infirmary XZ %d %d yaw %u count %u\n",
                    word(slot,0x244),word(slot,0x24c),word(slot,0x248)&4095,slot[0xa6]);
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv)
{
    bool silverUse = argc == 5 && !strcmp(argv[1], "tower-use-silver");
    bool clockSouth = argc == 5 && !strcmp(argv[1], "clock-return-south");
    bool clockNorth = argc == 5 && !strcmp(argv[1], "clock-ascend-north");
    bool clockFar = argc == 5 && !strcmp(argv[1], "clock-return-far");
    bool clockSkipOtherworld = argc == 5 && !strcmp(argv[1], "clock-skip-otherworld");
    bool clockLight = argc == 5 && !strcmp(argv[1], "clock-otherworld-light");
    bool clockOtherworld = clockLight || clockSkipOtherworld || (argc == 5 && !strcmp(argv[1], "clock-enter-otherworld"));
    bool clockRoute = clockSouth || clockNorth || clockFar || clockOtherworld ||
                      (argc == 5 && !strcmp(argv[1], "clock-passage"));
    bool medallionUse = silverUse || (argc == 5 && !strcmp(argv[1], "tower-use-gold"));
    bool skipStatue = argc == 5 && !strcmp(argv[1], "statue-skip");
    bool statue = skipStatue || (argc == 5 && !strcmp(argv[1], "statue"));
    bool chemical = argc == 5 && !strcmp(argv[1], "chemical");
    bool equipment = argc == 5 && !strcmp(argv[1], "equipment");
    bool labBench = argc == 5 && !strcmp(argv[1], "labbench");
    bool labRoute = argc == 5 && !strcmp(argv[1], "labroute");
    bool lockerEast = argc == 5 && !strcmp(argv[1], "otherworld-locker-east");
    bool lockerWest = argc == 5 && !strcmp(argv[1], "otherworld-locker-west");
    bool slotInspect = argc == 5 && !strcmp(argv[1], "otherworld-slot-inspect");
    bool slotUse = argc == 5 && !strcmp(argv[1], "otherworld-slot-use");
    bool westBarrier = argc == 5 && !strcmp(argv[1], "otherworld-west-barrier");
    bool restroomStall = argc == 5 && !strcmp(argv[1], "otherworld-restroom-stall");
    bool restroomAisle = argc == 5 && !strcmp(argv[1], "otherworld-restroom-aisle");
    bool upperBarrier = argc == 5 && !strcmp(argv[1], "otherworld-upper-west-barrier");
    bool teachersSouth = argc == 5 && !strcmp(argv[1], "otherworld-teacher-south-wall");
    bool teachersNorth = argc == 5 && !strcmp(argv[1], "otherworld-teacher-north-wall");
    if (argc == 5) {
        if (!strcmp(argv[1], "otherworld-roof-key")) roofEvent=1;
        else if (!strcmp(argv[1], "otherworld-roof-ball")) roofEvent=2;
        else if (!strcmp(argv[1], "otherworld-roof-valve")) {
            roofEvent = 3;
            roofValveUnplugged = getenv("SH_ROOF_NO_BALL") != NULL;
            const char *sign = getenv("SH_ROOF_SIGN");
            if (sign && !strcmp(sign, "before")) roofSign = SignBeforeKey;
            else if (sign && !strcmp(sign, "after")) roofSign = SignAfterFlush;
            else if (sign) {
                fputs("SH_ROOF_SIGN expects before or after\n", stderr);
                return 2;
            }
        }
    }
    bool roofRoute = argc == 5 && !strcmp(argv[1], "otherworld-roof-roundtrip");
    bool westStair = argc == 5 && !strcmp(argv[1], "otherworld-west-stair");
    bool eastBasement = argc == 5 && !strcmp(argv[1], "otherworld-east-basement-stair");
    bool eastStair = eastBasement || (argc == 5 && !strcmp(argv[1], "otherworld-east-upper-stair"));
    bool eastLandingDoor = argc == 5 && !strcmp(argv[1], "otherworld-east-landing-door");
    bool storage = argc == 5 && !strcmp(argv[1], "otherworld-storage-ball");
    bool northLocked = argc == 5 && !strcmp(argv[1], "otherworld-north-west-locked");
    bool northWestWalk = argc == 5 && !strcmp(argv[1], "otherworld-north-west-walk");
    bool westLatch = argc == 5 && !strcmp(argv[1], "otherworld-west-north-latch");
    bool phone = argc == 5 && !strcmp(argv[1], "otherworld-teacher-phone");
    bool bossSearch = argc == 5 && !strcmp(argv[1], "split-head-search");
    bool cameraWall = bossSearch || lockerEast || lockerWest || westBarrier || restroomStall || restroomAisle ||
                      upperBarrier || teachersSouth || teachersNorth || slotInspect || slotUse || phone || westLatch || northLocked || northWestWalk || storage || westStair || eastStair || eastLandingDoor || roofRoute || roofEvent || (argc == 5 && !strcmp(argv[1], "camerawall"));
    if (eastStair) {
        cameraPose.map = 5;
        cameraPose.room = 12;
        cameraPose.x = 454656;
        cameraPose.z = eastBasement ? 174489 : 188006;
        cameraPose.yaw = 1024;
    }
    if (eastLandingDoor) {
        cameraPose.map = 5;
        cameraPose.room = 12;
        cameraPose.x = 443187;
        cameraPose.z = 196402;
        cameraPose.yaw = 2048;
    }
    if (lockerEast || lockerWest) {
        cameraPose.map = 5;
        cameraPose.room = 13;
        cameraPose.x = lockerEast ? 594330 : 550502;
        cameraPose.z = 81920;
        cameraPose.yaw = lockerEast ? 0 : 2048;
        cameraPose.turn = 110;
        cameraPose.trace = cameraPose.forward = true;
    }
    if (westBarrier) {
        cameraPose.map = 5;
        cameraPose.room = 11;
        cameraPose.x = 249856;
        cameraPose.z = 229376;
        cameraPose.yaw = 0;
        cameraPose.turn = 280;
        cameraPose.last = 470;
        cameraPose.trace = cameraPose.forward = true;
    }
    if (restroomStall || restroomAisle || upperBarrier) {
        cameraPose.map = 6;
        cameraPose.room = upperBarrier ? 30 : 4;
        cameraPose.x = upperBarrier ? -402637 : restroomAisle ? 90112 : 93675;
        cameraPose.z = upperBarrier ? 172032 : restroomAisle ? 83968 : 81510;
        cameraPose.yaw = upperBarrier ? 0 : 3072;
        cameraPose.turn = 280;
        cameraPose.last = 470;
        cameraPose.trace = cameraPose.forward = true;
    }
    if (teachersSouth || teachersNorth) {
        cameraPose.map = 5;
        cameraPose.room = teachersSouth ? 6 : 7;
        cameraPose.x = teachersSouth ? 83968 : 92979;
        cameraPose.z = teachersSouth ? 397312 : 552140;
        cameraPose.turn = 560;
        cameraPose.last = 750;
        cameraPose.trace = cameraPose.forward = true;
    }
    if (roofEvent) {
        static const struct {int x,z,yaw;} poses[]={{0,0,0},
            {-68812,-70451,2048}, {-44236,-72089,1024}, {-44441,-52838,1024}};
        cameraPose.map = 6;
        cameraPose.room = 41;
        cameraPose.x = poses[roofEvent].x;
        cameraPose.z = poses[roofEvent].z;
        cameraPose.yaw = poses[roofEvent].yaw;
    }
    if (roofRoute) {
        cameraPose.map = 6;
        cameraPose.room = 30;
        cameraPose.x = -402432;
        cameraPose.z = 303104;
        cameraPose.yaw = 3072;
    }
    if (westStair) {
        cameraPose.map = 5;
        cameraPose.room = 11;
        cameraPose.x = 242483;
        cameraPose.z = 303104;
        cameraPose.yaw = 3072;
    }
    if (storage) {
        cameraPose.map = 5;
        cameraPose.room = 16;
        cameraPose.x = 512409;
        cameraPose.z = 789299;
    }
    if (northLocked || northWestWalk) {
        cameraPose.map = 5;
        cameraPose.room = 16;
        cameraPose.x = 509132;
        cameraPose.z = 784384;
        cameraPose.yaw = northLocked ? 3072 : 1024;
        cameraPose.turn = 200;
        cameraPose.last = 390;
        cameraPose.trace = cameraPose.forward = northWestWalk;
    }
    if (westLatch) {
        cameraPose.map = 5;
        cameraPose.room = 11;
        cameraPose.x = 253952;
        cameraPose.z = 289996;
        cameraPose.yaw = 1024;
    }
    if (phone) {
        cameraPose.map = 5;
        cameraPose.room = 7;
        cameraPose.x = 93389;
        cameraPose.z = 595558;
        cameraPose.yaw = 1024;
    }
    if (slotInspect || slotUse) {
        cameraPose.map = 5;
        cameraPose.room = 8;
        cameraPose.x = 231014;
        cameraPose.z = 79052;
        cameraPose.yaw = 3072;
    }
    const char *pose = cameraWall && !cameraPose.forward && !slotInspect && !slotUse && !phone && !westLatch &&
                       !northLocked && !storage && !westStair && !eastStair && !eastLandingDoor && !roofRoute &&
                       !roofEvent ? getenv("SH_CAMERA_POSE") : NULL;
    if (pose) {
        if (sscanf(pose, "%d %d %d %d %d %d", &cameraPose.map, &cameraPose.room, &cameraPose.x,
                   &cameraPose.z, &cameraPose.yaw, &cameraPose.turn) != 6 ||
            cameraPose.map < 0 || cameraPose.map > 255 || cameraPose.room < 0 || cameraPose.room > 255 ||
            cameraPose.yaw < 0 || cameraPose.yaw >= 4096 || cameraPose.turn < -120 || cameraPose.turn > 120) {
            fputs("SH_CAMERA_POSE expects map room x z yaw signed_turn_vblanks\n", stderr);
            return 2;
        }
        cameraPose.trace = true;
        const char *melee = getenv("SH_MELEE_ITEM");
        if (melee) {
            int id = atoi(melee);
            if (id < 128 || id > 135 || id == 131) return 2;
            cameraPose.meleeItem = id;
        }
        cameraPose.hyper = getenv("SH_HYPER_FIXTURE") != NULL;
        cameraPose.rifle = getenv("SH_RIFLE_FIXTURE") != NULL;
        cameraPose.handgun = getenv("SH_HANDGUN_FIXTURE") != NULL;
        cameraPose.schoolEnemy = getenv("SH_ENEMY_FIXTURE") != NULL;
        cameraPose.enemyAudio = getenv("SH_ENEMY_AUDIO") != NULL;
        cameraPose.enemyShapes = getenv("SH_ENEMY_SHAPES") != NULL;
        cameraPose.enemyMelee = getenv("SH_ENEMY_MELEE") != NULL;
        if (cameraPose.schoolEnemy) {
            const char *difficulty = getenv("SH_ENEMY_DIFFICULTY");
            const char *defeated = getenv("SH_ENEMY_DEFEATED");
            int slot = -1;
            char trailing;
            if (cameraPose.map >= 45 ||
                (difficulty && (sscanf(difficulty, "%d %c", &cameraPose.enemyDifficulty, &trailing) != 1 ||
                                cameraPose.enemyDifficulty < -1 || cameraPose.enemyDifficulty > 1)) ||
                (defeated && (sscanf(defeated, "%d %c", &slot, &trailing) != 1 || slot < 0 || slot >= 32))) {
                fputs("Enemy fixture expects an original map ID, difficulty -1 to 1, and defeated slot 0 to 31.\n", stderr);
                return 2;
            }
            cameraPose.enemyMask = UINT32_MAX;
            if (slot >= 0) cameraPose.enemyMask &= ~(1u<<slot);
        }
        const char *endRoom = getenv("SH_CAMERA_END_ROOM");
        char trailing;
        if (endRoom && (sscanf(endRoom, "%d %c", &cameraPose.endRoom, &trailing) != 1 ||
                        cameraPose.endRoom < 0 || cameraPose.endRoom > 255 || cameraPose.endRoom == cameraPose.room))
            return 2;
        const char *motion = getenv("SH_CAMERA_MOTION");
        if (motion) {
            enum { StepLeft = 1u << RETRO_DEVICE_ID_JOYPAD_L, StepRight = 1u << RETRO_DEVICE_ID_JOYPAD_R };
            if (!strcmp(motion, "left")) cameraPose.padOverride = StepLeft;
            else if (!strcmp(motion, "right")) cameraPose.padOverride = StepRight;
            else if (!strcmp(motion, "turn")) cameraPose.padOverride = StepLeft | StepRight;
            else if (!strcmp(motion, "view")) cameraPose.padOverride = 1u << RETRO_DEVICE_ID_JOYPAD_L2;
            else return 2;
        }
        if (getenv("SH_CAMERA_WALK")) {
            cameraPose.forward = true;
            cameraPose.turn = 230;
            cameraPose.last = 430;
            if (getenv("SH_CAMERA_RUN")) {
                cameraPose.running = true;
                cameraPose.turn = 76;
                cameraPose.last = 300;
            }
        }
    }
    const char *doorProbe = argc == 5 && !strcmp(argv[1], "camerawall") ? getenv("SH_DOOR_ARRIVAL") : NULL;
    if (doorProbe) {
        char trailing;
        const char *destinationMap = getenv("SH_DOOR_MAP");
        doorArrival.map = getenv("SH_RESTORED_ENTRY") ? 9 : cameraPose.map;
        if (destinationMap &&
            (sscanf(destinationMap, "%d %c", &doorArrival.map, &trailing) != 1 ||
             doorArrival.map < 0 || doorArrival.map > 44)) {
            fputs("SH_DOOR_MAP expects a USA 1.1 map index\n", stderr);
            return 2;
        }
        if (!pose || sscanf(doorProbe, "%d %d %d %d %u %c", &doorArrival.room, &doorArrival.x,
                            &doorArrival.z, &doorArrival.yaw, &doorArrival.unlockFlag, &trailing) != 5 ||
            doorArrival.room < 0 || doorArrival.room > 255 ||
            (doorArrival.map == cameraPose.map && doorArrival.room == cameraPose.room) ||
            doorArrival.yaw < 0 || doorArrival.yaw >= 4096 || doorArrival.unlockFlag >= 1536) {
            fputs("SH_DOOR_ARRIVAL expects room x z yaw unlock_flag with SH_CAMERA_POSE\n", stderr);
            return 2;
        }
    }
    enum NorthRoute northRoute = NorthFogSchool;
    if (argc == 5) {
        if (!strcmp(argv[1], "north-otherworld")) northRoute = NorthOtherworld;
        else if (!strcmp(argv[1], "north-otherworld-dark")) northRoute = NorthOtherworldDark;
        else if (!strcmp(argv[1], "north-otherworld-lobby")) northRoute = NorthOtherworldLobby;
        else if (!strcmp(argv[1], "north-otherworld-side-hall")) northRoute = NorthOtherworldSideHall;
        else if (!strcmp(argv[1], "otherworld-east-hall")) northRoute = NorthOtherworldEastHall;
        else if (!strcmp(argv[1], "otherworld-classroom-entry")) otherworldDoor = 1;
        else if (!strcmp(argv[1], "otherworld-classroom-transfer")) otherworldDoor = 2;
        else if (!strcmp(argv[1], "otherworld-classroom-exit")) otherworldDoor = 3;
        else if (!strcmp(argv[1], "otherworld-south-hall")) otherworldDoor = 9;
        else if (!strcmp(argv[1], "otherworld-south-return")) otherworldDoor = 10;
        else if (!strcmp(argv[1], "otherworld-reception")) otherworldDoor = 11;
        else if (!strcmp(argv[1], "otherworld-reception-return")) otherworldDoor = 12;
        else if (!strcmp(argv[1], "otherworld-slot-return")) otherworldDoor = 13;
        else if (!strcmp(argv[1], "otherworld-restroom-entry")) otherworldDoor = 14;
        else if (!strcmp(argv[1], "otherworld-mens-restroom-return")) otherworldDoor = 23;
        else if (!strcmp(argv[1], "otherworld-restroom-roundtrip")) {
            otherworldDoor = 14;
            restroomRoundtrip = true;
        }
        else if (!strcmp(argv[1], "otherworld-lobby-kit")) lobbyAction = LobbyFirstAid;
        else if (!strcmp(argv[1], "otherworld-lobby-ammo")) lobbyAction = LobbyAmmo;
        else if (!strcmp(argv[1], "otherworld-lobby-fan")) lobbyAction = LobbyFan;
        else if (!strcmp(argv[1], "otherworld-picture-card")) pictureCard = true;
        static const char classroomPrefix[] = "otherworld-classroom-door-";
        if (!strncmp(argv[1], classroomPrefix, sizeof classroomPrefix-1)) {
            const char *digit = argv[1] + sizeof classroomPrefix-1;
            if (*digit < '1' || *digit > '8' || digit[1]) return 2;
            otherworldDoor = (unsigned)(*digit-'0');
        }
        static const char teacherPrefix[] = "otherworld-teacher-door-";
        if (!strncmp(argv[1], teacherPrefix, sizeof teacherPrefix-1)) {
            const char *digit = argv[1] + sizeof teacherPrefix-1;
            if (*digit < '1' || *digit > '8' || digit[1]) return 2;
            otherworldDoor = 14 + (unsigned)(*digit-'0');
        }
        classroomWalk = otherworldDoor && getenv("SH_CLASSROOM_WALK") != NULL;
        if (lobbyAction || otherworldDoor || pictureCard) northRoute = NorthOtherworld;
    }
    bool otherworldNorth = northRoute != NorthFogSchool;
    bool north = otherworldNorth || (argc == 5 && !strcmp(argv[1], "north"));
    bool courtyard = argc == 5 && !strcmp(argv[1], "courtyard");
    unsigned tower = 0;
    static const char *const inspections[] = {"clock", "sun", "moon", "towerstairs"};
    for (unsigned i = 0; argc == 5 && i < sizeof inspections/sizeof inspections[0]; i++)
        if (!strcmp(argv[1], inspections[i])) tower = i+1;
    bool obstacle = argc == 5 && strlen(argv[1]) == 9 && !strncmp(argv[1], "obstacle", 8) &&
                    argv[1][8] >= '0' && argv[1][8] <= '3';
    if (argc != 5 || (strcmp(argv[1], "street") && strcmp(argv[1], "school") &&
                      strcmp(argv[1], "walk") && strcmp(argv[1], "pickup") &&
                      strcmp(argv[1], "door") && strcmp(argv[1], "east") &&
                      strcmp(argv[1], "stairs") && strcmp(argv[1], "infirmary") &&
                      strcmp(argv[1], "save") && strcmp(argv[1], "drink") && strcmp(argv[1], "kit") && !obstacle && !courtyard && !tower && !north && !cameraWall && !labRoute && !labBench && !equipment && !chemical && !statue && !medallionUse && !clockRoute)) {
        fprintf(stderr, "Usage: ps1_reference street|school|walk|pickup|door|east|stairs|infirmary|save|drink|kit|obstacle0-3|courtyard|split-head-search|clock|sun|moon|towerstairs|north|north-otherworld|north-otherworld-dark|north-otherworld-lobby|north-otherworld-side-hall|otherworld-east-hall|otherworld-east-landing-door|otherworld-classroom-entry|otherworld-classroom-transfer|otherworld-classroom-exit|otherworld-classroom-door-1..8|otherworld-picture-card|otherworld-lobby-kit|otherworld-lobby-ammo|otherworld-lobby-fan|camerawall|otherworld-south-hall|otherworld-south-return|otherworld-reception|otherworld-reception-return|otherworld-slot-inspect|otherworld-slot-use|otherworld-slot-return|otherworld-west-barrier|otherworld-restroom-entry|otherworld-mens-restroom-return|otherworld-restroom-roundtrip|otherworld-restroom-stall|otherworld-restroom-aisle|otherworld-upper-west-barrier|otherworld-teacher-door-1..8|otherworld-teacher-phone|otherworld-west-north-latch|otherworld-north-west-locked|otherworld-north-west-walk|otherworld-storage-ball|otherworld-west-stair|otherworld-east-upper-stair|otherworld-east-basement-stair|otherworld-roof-roundtrip|otherworld-roof-key|otherworld-roof-ball|otherworld-roof-valve|otherworld-teacher-south-wall|otherworld-teacher-north-wall|otherworld-locker-east|otherworld-locker-west|labroute|labbench|equipment|chemical|statue|statue-skip|tower-use-gold|tower-use-silver|clock-passage|clock-return-south|clock-ascend-north|clock-return-far|clock-enter-otherworld|clock-skip-otherworld|clock-otherworld-light cue system_dir scratch_save_dir\n");
        return 2;
    }
    unsigned obstacleNumber = obstacle ? argv[1][8]-'0' : 0;
    bool kit = !strcmp(argv[1], "kit");
    bool medical = kit || !strcmp(argv[1], "drink");
    bool writeSave = !strcmp(argv[1], "save");
    bool infirmary = writeSave || !strcmp(argv[1], "infirmary");
    bool stairs = infirmary || !strcmp(argv[1], "stairs");
    bool east = stairs || !strcmp(argv[1], "east");
    bool door = east || !strcmp(argv[1], "door");
    bool pickup = door || !strcmp(argv[1], "pickup");
    bool school = pickup || !strcmp(argv[1], "school");
    bool walk = !strcmp(argv[1], "walk");
    systemDir = argv[3];
    saveDir = argv[4];
    retro_set_environment(environment);
    retro_set_video_refresh(video);
    retro_set_audio_sample(audio);
    retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll);
    retro_set_input_state(input);
    retro_init();
    struct retro_game_info info = {.path = argv[2]};
    if (!retro_load_game(&info)) return 1;
    retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    struct retro_system_av_info av;
    retro_get_system_av_info(&av);
    fprintf(stderr, "Core frame clock %.9f Hz\n", av.timing.fps);
    uint8_t *ram = retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    if (!ram || retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM) != 0x200000) return 1;

    bool traceCamera = getenv("SH_CAMERA_TRACE") != NULL;
    bool gateCamera = cameraWall && getenv("SH_GATE_CAMERA");
    bool restroomRoads = cameraWall && getenv("SH_RESTROOM_ROADS");
    bool shotgunCamera = cameraWall && getenv("SH_SHOTGUN_CAMERA");
    bool lockerCamera = cameraWall && getenv("SH_LOCKER_CAMERA");
    bool lockerApproach = cameraWall && getenv("SH_LOCKER_APPROACH");
    bool bellCamera = cameraWall && getenv("SH_BELL_CAMERA");
    bool boilerReturnCamera = cameraWall && getenv("SH_BOILER_RETURN_CAMERA");
    bool traceCameraReturn = traceCamera && getenv("SH_CAMERA_RETURN") &&
                             (statue || phone || slotUse || roofEvent == 3 || gateCamera || shotgunCamera || lockerCamera || bellCamera || boilerReturnCamera || clockRoute ||
                              (bossSearch && getenv("SH_ARENA_CAMERA")) || getenv("SH_CHURCH_DIALOGUE"));
    bool seeded = false, finished = false, landed = false;
    bool declined = false, verifiedDecline = false;
    unsigned afterLanding = 0, doorTicks = 0;
    bool sawCorridor = false, sawEast = false;
    unsigned eastAge = 0, returnAge = 0, inside = 0, infirmaryReturn = 0;
    unsigned gameplay = 0, age = 0, saveStart = 0;
    int lastStep = -1;
    puts("frame,state,sys,map,room,event,step,buffer,interval");
    for (unsigned frame = 0; frame < 16000 && !finished; frame++) {
        int state = word(ram, GameWork + 0x594);
        buttons = 0;
        if (state >= 1 && state <= 9 && frame > 300 && frame%48 < 4)
            buttons = 1u << (state == 7 ? RETRO_DEVICE_ID_JOYPAD_B : RETRO_DEVICE_ID_JOYPAD_START);
        if ((school || walk || medical || obstacle || courtyard || tower || north || cameraWall || labRoute || labBench || equipment || chemical || statue || medallionUse || clockRoute) && state == 7 && !seeded && word(ram, MenuState) == 1) {
            if (bossSearch) seedSplitHeadSearch(ram);
            else if (clockRoute) seedClockPassage(ram);
            else if (medallionUse) seedTowerUse(ram,silverUse);
            else if (statue) seedStatue(ram);
            else if (chemical) seedChemical(ram);
            else if (equipment) seedEquipment(ram);
            else if (labBench) seedLabBench(ram);
            else if (labRoute) seedLabRoute(ram);
            else if (cameraWall) {
                seedCameraWall(ram);
                if (eastLandingDoor) {
                    uint8_t *slot = ram+GameWork+0x90;
                    slot[0x168+1201/8] |= 1u << (1201%8);
                }
                if (slotUse) {
                    uint8_t *slot = ram+GameWork+0x90;
                    slot[4] = 85;
                    slot[5] = 1;
                    slot[0xab] = 2;
                    slot[0x168+93/8] |= 1u << (93%8);
                }
            }
            else if (north) seedNorth(ram, northRoute);
            else if (tower) seedTower(ram,tower);
            else if (courtyard) seedCourtyard(ram);
            else if (obstacle) seedObstacle(ram, obstacleNumber);
            else if (medical) seedMedicalItem(ram, kit);
            else seedSchool(ram);
            seeded = true;
        }
        if (obstacle && state == 11 && word(ram,SysWork+8)==0) {
            unsigned p=SysWork+0x4c;
            if (gameplay >= 120 && gameplay < 360)
                buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            if (gameplay % 12 == 0)
                fprintf(stderr, "Block %u x %d z %d yaw %d\n", gameplay,
                        word(ram,p+24),word(ram,p+32),word(ram,p+38)&4095);
            if (gameplay == 420) finished=true;
        }
        if (courtyard) finished = courtyardInput(ram, frame);
        if (north) finished = northInput(ram, frame, northRoute);
        if (labRoute) finished = labRouteInput(ram,frame);
        if (labBench) finished = labBenchInput(ram);
        if (equipment) finished = equipmentInput(ram,frame);
        if (chemical) finished = chemicalInput(ram,frame);
        if (statue) finished = statueInput(ram,frame,skipStatue);
        if (clockRoute)
            finished = clockPassage(ram, frame, clockSouth ? ClockReturnSouth :
                                    clockNorth ? ClockAscendNorth : clockFar ? ClockReturnFromFar :
                                    clockLight ? ClockOtherworldLight :
                                    clockSkipOtherworld ? ClockSkipOtherworld :
                                    clockOtherworld ? ClockEnterOtherworld : ClockDescend);
        if (medallionUse) finished = towerUse(ram,frame,silverUse);
        if (slotUse) finished = slotUseInput(ram);
        else if (slotInspect) finished = slotInspectInput(ram);
        else if (phone) finished = phoneInput(ram);
        else if (westLatch) finished = westLatchInput(ram,frame);
        else if (northLocked) finished = lockedNorthInput(ram,frame);
        else if (storage) finished = storageInput(ram,frame);
        else if (roofEvent) finished = roofEventInput(ram);
        else if (roofRoute) finished = roofRouteInput(ram,frame);
        else if (westStair) finished = westStairInput(ram);
        else if (eastStair) finished = eastStairInput(ram,eastBasement);
        else if (eastLandingDoor) finished = eastLandingDoorInput(ram,frame);
        else if (doorProbe) finished = cameraDoorInput(ram,frame);
        else if (bossSearch) finished = splitHeadSearchInput(ram);
        else if (gateCamera) finished = boilerGateInput(ram);
        else if (restroomRoads) finished = restroomAisleInput(ram);
        else if (shotgunCamera) finished = shotgunCameraInput(ram);
        else if (lockerCamera) finished = lockerCameraInput(ram);
        else if (lockerApproach) finished = lockerApproachInput(ram);
        else if (bellCamera) finished = bellCameraInput(ram);
        else if (boilerReturnCamera) finished = boilerReturnCameraInput(ram);
        else if (cameraWall) finished = cameraWallInput(ram);
        if (tower == 4) finished = towerStairsInput(ram);
        else if (tower) finished = towerInput(ram, frame, tower);
        if (medical) finished = medicalItemInput(ram, frame, kit);
        if (!clockRoute && !medallionUse && !statue && !chemical && !equipment && !labBench && !labRoute && !cameraWall && !north && !tower && !courtyard && !obstacle && !medical && !school && !walk && gameplay >= 300 && gameplay < 480)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
        if (school && !landed && state == 11 && gameplay > 240 && frame%60 < 4)
            buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        if (school && state == 11 && word(ram, SysWork + 8) == 10 && word(ram, EventParam) == 9) {
            int step = word(ram, SysWork + 12);
            age = step == lastStep ? age+1 : 0;
            lastStep = step;
            if (step == 8) {
                buttons = age >= 1080 ? pianoInput(ram, frame) : 0;
                if (age == 120) captureName = "reference-keys.ppm";
            }
            if (step >= 10) buttons = 0;
            if (step == 11 && age == 50) captureName = "reference-hanging.ppm";
            if (step == 15 && age == 90) captureName = "reference-fallen.ppm";
            if (step == 15) landed = true;
        }
        if (school && state == 11 && word(ram, SysWork + 8) == 0) {
            if (landed) afterLanding++;
            if ((!landed && gameplay == 220) || afterLanding == 120) {
                captureName = landed ? "reference-room-after.ppm" : "reference-room-before.ppm";
                samplePlayer(ram, landed ? "room-after" : "room-before");
            }
            if (!pickup && afterLanding > 120 && !captureName) finished = true;
            if (pickup && afterLanding > 120) {
                if (afterLanding <= 128 || (afterLanding > 256 && afterLanding <= 290))
                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
                if ((afterLanding > 136 && afterLanding <= 248) || (afterLanding > 300 && afterLanding <= 352))
                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
                if (afterLanding > 364 && afterLanding <= 372) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
                if (afterLanding > 384 && frame%40 < 3)
                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
                const uint8_t *save = ram + GameWork + 0x30c;
                unsigned amount = 0;
                for (unsigned i = 0; i < save[0xab] && i < 40; i++)
                    if (save[4*i] == 98) amount += save[4*i+1];
                bool collected = (save[0x168+70/8] & (1u << (70%8))) != 0;
                if (declined && !verifiedDecline) verifiedDecline = !collected && !amount;
                if (verifiedDecline && collected && amount == 1) {
                    if (!doorTicks) fputs("Verified decline and single medallion pickup\n", stderr);
                    if (door) {
                        buttons = doorInput(doorTicks);
                        if (doorTicks == 392 && save[0xa5] == 32) {
                            sawCorridor = true;
                            captureName = "reference-school-corridor.ppm";
                            samplePlayer(ram, "corridor");
                        }
                        if (east && sawCorridor && doorTicks > 392) {
                            unsigned room = save[0xa5];
                            if (room == 32 && !sawEast) {
                                buttons = eastDoorInput(ram);
                            } else if (stairs && room == 31 && returnAge >= 120) {
                                buttons = 0;
                                static unsigned upstairsAge;
                                if (++upstairsAge == 120) {
                                    samplePlayer(ram, "upstairs");
                                    captureName = "reference-school-upstairs.ppm";
                                    fputs("Verified upstairs with one medallion\n", stderr);
                                    finished = true;
                                }
                            } else if (room == 31) {
                                sawEast = true;
                                buttons = 0;
                                if (++eastAge == 120) {
                                    samplePlayer(ram, "east");
                                    captureName = "reference-school-east.ppm";
                                }
                                if (stairs && eastAge > 120) {
                                    buttons = stairsInput(ram);
                                    if (eastAge % 24 == 0) {
                                        unsigned p = SysWork + 0x4c;
                                        fprintf(stderr, "stair XYZ %u %d %d %d\n", eastAge,
                                                word(ram,p+0x18), word(ram,p+0x1c), word(ram,p+0x20));
                                    }
                                } else if (eastAge > 120 && eastAge <= 188)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
                                if (!stairs && eastAge > 200 && eastAge % 24 < 4)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
                            } else if (stairs && sawEast && room == 12 && save[0xa4] == 3) {
                                buttons = 0;
                                if (++returnAge == 120) {
                                    samplePlayer(ram, "first-floor");
                                    captureName = "reference-school-first-floor.ppm";
                                    fputs("Verified downstairs with one medallion\n", stderr);
                                }
                                if (infirmary && returnAge > 120) buttons = infirmaryInput(ram, room, frame);
                                else if (returnAge > 120 && returnAge <= 188)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
                                if (!infirmary && returnAge > 200)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
                            } else if (infirmary && save[0xa4] == 3 && room == 13) {
                                static unsigned southAge;
                                if (++southAge == 120) {
                                    captureName = "reference-school-south-hall.ppm";
                                    samplePlayer(ram, "south-hall");
                                }
                                if (inside) {
                                    buttons = 0;
                                    if (++infirmaryReturn == 120) {
                                        samplePlayer(ram, "infirmary-return");
                                        captureName = "reference-school-infirmary-return.ppm";
                                        const unsigned p = SysWork+0x4c;
                                        if (word(ram,p+24) != 591462 || word(ram,p+32) != 77004 ||
                                            (word(ram,p+38)&4095) != 0) return 1;
                                    }
                                    if (infirmaryReturn > 120 && infirmaryReturn <= 188)
                                        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
                                    if (infirmaryReturn > 200 && frame%24 < 3)
                                        buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
                                } else
                                    buttons = southAge > 120 ? infirmaryInput(ram, room, frame) : 0;
                            } else if (infirmary && room == 9 && save[0xa4] == 3 && returnAge > 120) {
                                buttons = 0;
                                if (++inside == 120) {
                                    samplePlayer(ram, "infirmary");
                                    captureName = "reference-school-infirmary.ppm";
                                    if (!(save[0x168+1079/8] & (1u << (1079%8)))) return 1;
                                    fprintf(stderr, "Infirmary room %u, latch %u, silver %u\n", room,
                                            !!(save[0x168+1079/8] & (1u<<(1079%8))), amount);
                                }
                                if (infirmaryReturn) {
                                    buttons = infirmaryInput(ram, room, frame);
                                    if (word(ram,SysWork+0x4c+24) > 251200 && !buttons)
                                        captureName = "reference-school-desk.ppm";
                                } else if (inside > 120 && inside <= 188)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
                                else if (inside > 200 && frame%24 < 3)
                                    buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
                            } else if (room == 32 && sawEast) {
                                buttons = 0;
                                if (++returnAge == 120) {
                                    samplePlayer(ram, "east-return");
                                    captureName = "reference-school-east-return.ppm";
                                    fputs("Verified east corridor return with one medallion\n", stderr);
                                    finished = true;
                                }
                            }
                        }
                        if (!east && doorTicks == 589 && sawCorridor && save[0xa5] == 39) {
                            captureName = "reference-school-reentry.ppm";
                            samplePlayer(ram, "reentry");
                            fputs("Verified corridor return with one medallion\n", stderr);
                            finished = true;
                        }
                        doorTicks++;
                    } else {
                        finished = true;
                    }
                }
            }
        }
        if (pickup && landed && word(ram, SysWork + 8) == 10 && word(ram, EventParam) == 11) {
            int step = word(ram, SysWork + 12);
            age = step == lastStep ? age+1 : 0;
            lastStep = step;
            if (!age) fprintf(stderr, "Pickup step %d VBlank %u keyframe %d\n", step, frame,
                              (int16_t)word(ram, SysWork+0x4c+0xc));
            if (!declined && step == 5 && age == 0) captureName = "reference-pickup-bare.ppm";
            if (!declined && step == 5 && age == 32) captureName = "reference-pickup-grow.ppm";
            if (step == 7) declined = true;
            if (step == 5 && !declined && age >= 108 && age < 112) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
            if (step == 5 && age == 120) {
                samplePlayer(ram, "pickup");
                captureName = "reference-pickup.ppm";
            }
            if (step == 5 && age >= 140 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        }
        if (infirmary && returnAge > 120 && state == 11 && word(ram, SysWork+8) == 10 &&
            word(ram, EventParam) == 2) {
            static unsigned messageAge;
            if (++messageAge == 60) captureName = "reference-school-unlock.ppm";
            if (messageAge > 100 && frame%32 < 3) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        }
        if (walk && state == 11 && word(ram, SysWork+8) == 0) {
            if (gameplay >= 240 && gameplay < 300) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
            if (gameplay >= 330 && gameplay < 390) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
            if (gameplay >= 420 && gameplay < 600) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
            if (gameplay >= 630 && gameplay < 990) buttons = 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            unsigned player = SysWork+0x4c;
            fprintf(stderr, "walk %u %u %d %d %d %d %d %u %d %d %d\n",
                    gameplay, buttons, word(ram, player+0x18), word(ram, player+0x20),
                    (int16_t)word(ram, player+0x26), word(ram, player+0x38),
                    (int16_t)word(ram, player+0xc), ram[player+4], word(ram, 0xb9cd0+0x7c),
                    word(ram, 0xb9cd0+0x80), word(ram, 0xb9cd0+0x84));
            if (gameplay >= 1020) finished = true;
        }
        if (infirmary && state == 11 && ram[GameWork+0x30c+0xa5] == 9 && word(ram, SysWork+8) == 9) {
            if (!saveStart) saveStart = frame;
            static unsigned saveAge;
            if (++saveAge == 100) {
                captureName = "reference-school-save.ppm";
                fprintf(stderr,"Reached original save interaction at VBlank %u\n",frame);
                finished = !writeSave;
            }
        }
        if (writeSave && saveStart) {
            unsigned elapsed = frame - saveStart;
            buttons = elapsed > 200 && elapsed%90 < 3 ? 1u << RETRO_DEVICE_ID_JOYPAD_B : 0;
            if (state == 16 && elapsed%30 == 0 && savedInfirmary()) {
                fprintf(stderr,"Verified new card slot at VBlank %u\n",frame);
                finished = true;
            }
        }
        retro_run();
        state = word(ram, GameWork + 0x594);
        int sys = word(ram, SysWork + 8);
        if (state == 11 && sys == 0) gameplay++;
        const uint8_t *save = ram + GameWork + 0x30c;
        if (traceCamera && state == 11 && (!sys || (traceCameraReturn && sys == 10)))
            sampleCameraRoad(ram, frame, save[0xa4], save[0xa5]);
        printf("%u,%d,%d,%u,%u,%d,%d,%d,%d\n", frame, state, sys, save[0xa4], save[0xa5],
               word(ram, EventParam), word(ram, SysWork + 12), word(ram, ActiveBuffer), word(ram, UncappedVBlanks));
        if (!clockRoute && !medallionUse && !statue && !chemical && !equipment && !labBench && !labRoute && !cameraWall && !north && !tower && !courtyard && !obstacle && !medical && !school && !walk && gameplay >= 800) finished = true;
    }
    retro_unload_game();
    retro_deinit();
    return finished ? 0 : 1;
}
