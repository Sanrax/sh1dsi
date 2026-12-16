#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "lighting.h"
#include "movie.h"

enum { Width = 256, Rows = 192, FrameBytes = Width*Rows*2,
       PacketBytes = FrameBytes+FrameBytes/255+16, MovieRate = 15,
       Lead = 16, BlockBytes = 2*37800/MovieRate, RingBytes = 2*Lead*BlockBytes };

static size_t runLength(const uint8_t **data, const uint8_t *end, unsigned size)
{
    size_t length = size;
    if (size == 15) {
        do {
            if (*data == end) return FrameBytes+1;
            size = *(*data)++;
            length += size;
        } while (size == 255);
    }
    return length;
}

// Independent LZ4 blocks keep seeks and dropped video frames cheap.
static bool decode(const uint8_t *packet, size_t size, uint8_t *frame)
{
    const uint8_t *end = packet+size;
    uint8_t *out = frame;
    const uint8_t *limit = frame+FrameBytes;
    while (packet < end) {
        unsigned token = *packet++;
        size_t literals = runLength(&packet,end,token >> 4);
        if (literals > (size_t)(end-packet) || literals > (size_t)(limit-out)) return false;
        memcpy(out,packet,literals);
        packet += literals;
        out += literals;
        if (packet == end) return out == limit;
        if (end-packet < 2) return false;
        size_t offset = packet[0] | (packet[1] << 8);
        packet += 2;
        size_t copies = runLength(&packet,end,token & 15)+4;
        if (!offset || offset > (size_t)(out-frame) || copies > (size_t)(limit-out)) return false;
        const uint8_t *copy = out-offset;
        if (copies <= offset) {
            memcpy(out,copy,copies);
            out += copies;
        } else {
            while (copies--) *out++ = *copy++;
        }
    }
    return false;
}

static bool waitFrame(uint32_t time, unsigned skip, void (*onVBlank)(void))
{
    do {
        swiWaitForVBlank();
        if (onVBlank) onVBlank();
        scanKeys();
        if (keysDown() & skip) return false;
    } while ((int32_t)(systemCounterGetTicks()-time) < 0);
    return true;
}

// PCM runs in two looping ARM7 channels. Keep half a ring ahead of the
// picture without seeking or holding the entire soundtrack in main RAM.
static bool readAudio(FILE *file, uint8_t *audio, unsigned index)
{
    for (unsigned side = 0; side < 2; side++) {
        uint8_t *dest = audio+side*RingBytes+(index%(2*Lead))*BlockBytes;
        if (fread(dest, BlockBytes, 1, file) != 1) return false;
        DC_FlushRange(dest, BlockBytes);
    }
    return true;
}

static bool play(FILE *file, unsigned skip, void (*onVBlank)(void))
{
    struct { char magic[4]; uint32_t frames, lead; } info;
    if (fread(&info,sizeof info,1,file) != 1 || memcmp(info.magic,"SMV3",4) ||
        info.frames < Lead || info.frames > 3600 || info.lead != Lead) return false;
    uint8_t *audio = calloc(2, RingBytes);
    uint8_t *pack = malloc(PacketBytes);
    uint8_t *pixels = malloc(FrameBytes);
    bool ok = audio && pack && pixels;
    for (unsigned i = 0; ok && i < Lead; i++) ok = readAudio(file, audio, i);
    if (ok) {
        lightingScreen(false);
        bgHide(0);
        int bg = bgInitHidden(3,BgType_Bmp16,BgSize_B16_256x256,0,0);
        bgSetPriority(bg,0);
        uint16_t *screen = bgGetGfxPtr(bg);
        uint32_t start = 0;
        const uint32_t frameTicks = systemCounterUsecsToTicks(1000000/MovieRate);
        for (uint32_t index = 0; index < info.frames; index++) {
            uint32_t size;
            if (fread(&size,sizeof size,1,file) != 1 || size < 2 || size > PacketBytes ||
                fread(pack,size,1,file) != 1 || !readAudio(file, audio, index+Lead)) {
                ok = false;
                break;
            }
            uint32_t due = start+index*frameTicks;
            if (index && (int32_t)(systemCounterGetTicks()-due) > (int32_t)frameTicks) {
                scanKeys();
                if (keysDown() & skip) break;
                continue;
            }
            if (!decode(pack,size,pixels)) {
                ok = false;
                break;
            }
            DC_FlushRange(pixels,FrameBytes);
            if (!waitFrame(index ? due : systemCounterGetTicks(), skip, onVBlank)) break;
            dmaCopyWords(3,pixels,screen,FrameBytes);
            if (!index) {
                start = systemCounterGetTicks();
                bgShow(bg);
                setBrightness(1,0);
                for (unsigned side = 0; side < 2; side++) {
                    if (audioPlayPriority(AudioDialogue, audio, audio+side*RingBytes, RingBytes,
                                          37800, 100, 127*side, true, 0) < 0) ok = false;
                }
                if (!ok) break;
            }
            if (index+1 == info.frames) waitFrame(start+info.frames*frameTicks, skip, onVBlank);
        }
        setBrightness(1,-16);
        bgInitHidden(3,BgType_Bmp8,BgSize_B8_256x256,0,0);
        bgSetPriority(bg,0);
    }
    free(pixels);
    free(pack);
    audioFree(audio);
    return ok;
}

bool moviePlay(FILE *file) { return play(file, KEY_START, NULL); }

bool moviePlayIntro(FILE *file, void (*onVBlank)(void))
{
    return play(file, KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_SELECT | KEY_L | KEY_R |
                      KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_TOUCH, onVBlank);
}
