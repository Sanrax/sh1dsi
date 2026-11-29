#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "lighting.h"
#include "movie.h"

enum { Width = 256, Rows = 166, Top = 13, FrameBytes = Width*Rows*2,
       PacketBytes = FrameBytes+FrameBytes/255+16, MovieRate = 15 };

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

static bool waitFrame(uint32_t time)
{
    do {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_START) return false;
    } while ((int32_t)(systemCounterGetTicks()-time) < 0);
    return true;
}

bool moviePlay(FILE *file)
{
    struct { char magic[4]; uint32_t frames, audioBytes; } info;
    if (fread(&info,sizeof info,1,file) != 1 || memcmp(info.magic,"SHMV",4) ||
        !info.frames || info.frames > 3600 || !info.audioBytes ||
        (info.audioBytes & 3) || info.audioBytes > 4*1024*1024) return false;
    uint8_t *audio = malloc(2*info.audioBytes);
    uint8_t *pack = malloc(PacketBytes);
    uint8_t *pixels = malloc(FrameBytes);
    bool ok = audio && pack && pixels && fread(audio,info.audioBytes,2,file) == 2;
    if (ok) {
        DC_FlushRange(audio,2*info.audioBytes);
        lightingScreen(false,0);
        bgHide(0);
        int bg = bgInitHidden(3,BgType_Bmp16,BgSize_B16_256x256,0,0);
        bgSetPriority(bg,0);
        uint16_t *screen = bgGetGfxPtr(bg);
        dmaFillHalfWords(0x8000,screen,Width*192*2);
        int channels[2] = {-1,-1};
        uint32_t start = 0;
        const uint32_t frameTicks = systemCounterUsecsToTicks(1000000/MovieRate);
        for (uint32_t index = 0; index < info.frames; index++) {
            uint32_t size;
            if (fread(&size,sizeof size,1,file) != 1 || size < 2 || size > PacketBytes ||
                fread(pack,size,1,file) != 1) {
                ok = false;
                break;
            }
            uint32_t due = start+index*frameTicks;
            if (index && (int32_t)(systemCounterGetTicks()-due) > (int32_t)frameTicks) {
                scanKeys();
                if (keysDown() & KEY_START) break;
                continue;
            }
            if (!decode(pack,size,pixels)) {
                ok = false;
                break;
            }
            DC_FlushRange(pixels,FrameBytes);
            if (!waitFrame(index ? due : systemCounterGetTicks())) break;
            dmaCopyWords(3,pixels,screen+Top*Width,FrameBytes);
            if (!index) {
                start = systemCounterGetTicks();
                bgShow(bg);
                setBrightness(1,0);
                for (unsigned side = 0; side < 2; side++)
                    channels[side] = soundPlaySample(audio+side*info.audioBytes,SoundFormat_16Bit,
                                                     info.audioBytes,37800,100,127*side,false,0);
            }
            if (index+1 == info.frames) waitFrame(start+info.frames*frameTicks);
        }
        for (unsigned side = 0; side < 2; side++)
            if (channels[side] >= 0) soundKill(channels[side]);
        setBrightness(1,-16);
        bgInitHidden(3,BgType_Bmp8,BgSize_B8_256x256,0,0);
        bgSetPriority(bg,0);
    }
    free(pixels);
    free(pack);
    free(audio);
    return ok;
}
