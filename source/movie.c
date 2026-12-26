#include <nds.h>
#include "audio.h"
#include <stdlib.h>
#include <string.h>
#include "lighting.h"
#include "movie.h"

enum { Width = 256, Rows = 192, FrameBytes = Width*Rows*2,
       PacketBytes = FrameBytes+FrameBytes/255+16, MovieRate = 15,
       Lead = 16, BlockBytes = 2*37800/MovieRate, RingBytes = 2*Lead*BlockBytes };

static ARM_CODE inline size_t runLength(const uint8_t **data, const uint8_t *end, unsigned size)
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
static ARM_CODE bool decode(const uint8_t *packet, size_t size, uint8_t *frame)
{
    const uint8_t *end = packet+size;
    uint8_t *out = frame;
    const uint8_t *limit = frame+FrameBytes;
    while (packet < end) {
        unsigned token = *packet++;
        size_t literals = runLength(&packet,end,token >> 4);
        if (literals > (size_t)(end-packet) || literals > (size_t)(limit-out)) return false;
        if (literals) {
            if (literals == 1) *out = *packet;
            else memcpy(out,packet,literals);
            packet += literals;
            out += literals;
        }
        if (packet == end) return out == limit;
        if (end-packet < 2) return false;
        size_t offset = packet[0] | (packet[1] << 8);
        packet += 2;
        size_t copies = runLength(&packet,end,token & 15)+4;
        if (!offset || offset > (size_t)(out-frame) || copies > (size_t)(limit-out)) return false;
        const uint8_t *copy = out-offset;
        // Most BGR555 matches are whole pixels, often only 5-8 bytes.
        // Align both pointers before halfword access on ARM9. Copy forward
        // even for overlapping runs (offset 2 repeats the preceding pixel).
        if (!(offset & 1)) {
            if ((uintptr_t)out & 1) {
                *out++ = *copy++;
                copies--;
            }
            typedef uint16_t Pixel __attribute__((may_alias));
            while (copies >= 4) {
                *(Pixel *)out = *(const Pixel *)copy;
                *(Pixel *)(out+2) = *(const Pixel *)(copy+2);
                out += 4;
                copy += 4;
                copies -= 4;
            }
            if (copies >= 2) {
                *(Pixel *)out = *(const Pixel *)copy;
                out += 2;
                copy += 2;
                copies -= 2;
            }
        }
        while (copies--) *out++ = *copy++;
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

// Keep FAT transfers on sector boundaries. SMV3 packet lengths vary by
// frame and the PCM ring must never double as a disk transfer buffer.
enum { ReadBytes = 8192, CacheBytes = 128*ReadBytes, Attempts = 3 };
_Static_assert(!(CacheBytes & (CacheBytes-1)) && !(ReadBytes & (ReadBytes-1)),
               "Movie ring capacities must be powers of two");
typedef struct {
    FILE *file;
    uint8_t *page;
    unsigned offset, end, capacity;
    bool stopped;
} Reader;

static char failure[48];
const char *movieError(void) { return failure; }

static bool seekPacket(Reader *r, unsigned offset)
{
    clearerr(r->file);
    r->offset = offset;
    r->end = offset-offset%ReadBytes;
    r->stopped = false;
    return !fseek(r->file, r->end, SEEK_SET);
}

// offset is the next byte to consume. end tracks the file cursor, which
// may be ahead by up to one ring. Discard queued pages on a packet retry.
static void readPage(Reader *r)
{
    uint8_t *dest = r->page + (r->end & (r->capacity-1));
    unsigned n = fread(dest, 1, ReadBytes, r->file);
    // Keep earlier pages usable on speculative failure. The first packet
    // needing the missing page will use the normal retry path.
    bool error = ferror(r->file);
    r->stopped = n != ReadBytes || error;
    if (!error && (n == ReadBytes || feof(r->file))) r->end += n;
}

static bool readAhead(Reader *r, uint32_t due, unsigned skip)
{
    // Leave half a display interval for the last 8 KiB transfer. Never
    // start another when the picture is close to its deadline.
    const int32_t guard = systemCounterUsecsToTicks(1000000/(MovieRate*8));
    while (!r->stopped && r->end-r->offset <= r->capacity-ReadBytes &&
           (int32_t)(due-systemCounterGetTicks()) > guard) {
        scanKeys();
        if (keysDown() & skip) return false;
        readPage(r);
    }
    return true;
}

static bool readBytes(Reader *r, void *out, unsigned size)
{
    uint8_t *dest = out;
    while (size) {
        if (r->offset >= r->end) {
            if (r->stopped) return false;
            readPage(r);
            if (r->offset >= r->end) return false;
        }
        unsigned pos = r->offset & (r->capacity-1);
        unsigned n = r->end-r->offset;
        if (n > r->capacity-pos) n = r->capacity-pos;
        if (n > size) n = size;
        memcpy(dest, r->page+pos, n);
        r->offset += n;
        dest += n;
        size -= n;
    }
    return true;
}

// PCM runs in two looping ARM7 channels. Keep half a ring ahead of the
// picture without seeking or holding the entire soundtrack in main RAM.
static bool readAudio(Reader *reader, uint8_t *audio, unsigned index)
{
    for (unsigned side = 0; side < 2; side++) {
        uint8_t *dest = audio+side*RingBytes+(index%(2*Lead))*BlockBytes;
        if (!readBytes(reader, dest, BlockBytes)) return false;
        DC_FlushRange(dest, BlockBytes);
    }
    return true;
}

static bool play(FILE *file, unsigned skip, void (*onVBlank)(void))
{
    struct { char magic[4]; uint32_t frames, lead; } info;
    Reader reader = {.file = file, .capacity = CacheBytes};
    uint8_t *audio = aligned_alloc(32, 2*RingBytes);
    uint8_t *storage = malloc(PacketBytes+3);
    uint8_t *pixels = aligned_alloc(32, FrameBytes);
    // The larger buffer is optional. Allocate required movie data first.
    reader.page = aligned_alloc(32, reader.capacity);
    if (!reader.page && reader.capacity > ReadBytes) {
        reader.capacity = ReadBytes;
        reader.page = aligned_alloc(32, ReadBytes);
    }
    bool ok = false;
    if (!reader.page || !audio || !storage || !pixels) {
        strcpy(failure, "Movie memory full");
    } else {
        memset(audio, 0, 2*RingBytes);
        for (unsigned attempt = 0; !ok && attempt < Attempts; attempt++) {
            if (attempt && !seekPacket(&reader, 0)) break;
            ok = readBytes(&reader, &info, sizeof info) && !memcmp(info.magic, "SMV3", 4) &&
                 info.frames >= Lead && info.frames <= 3600 && info.lead == Lead;
            for (unsigned i = 0; ok && i < Lead; i++) ok = readAudio(&reader, audio, i);
        }
        if (!ok) strcpy(failure, "Movie header or audio");
    }
    if (ok) {
        lightingScreen(false);
        bgHide(0);
        int bg = bgInitHidden(3,BgType_Bmp16,BgSize_B16_256x256,0,0);
        bgSetPriority(bg,0);
        uint16_t *screen = bgGetGfxPtr(bg);
        uint32_t start = 0;
        const uint32_t frameTicks = systemCounterUsecsToTicks(1000000/MovieRate);
        for (uint32_t index = 0; index < info.frames; index++) {
            unsigned offset = reader.offset;
            uint32_t due = start+index*frameTicks;
            bool late = false;
            const char *problem = "Read";
            ok = false;
            for (unsigned attempt = 0; attempt < Attempts; attempt++) {
                if (attempt && !seekPacket(&reader, offset)) break;
                uint32_t size;
                problem = "Read";
                if (!readBytes(&reader, &size, sizeof size)) continue;
                if (size < 2 || size > PacketBytes) {
                    problem = "Size";
                    continue;
                }
                // Match page and packet word alignment for the bulk copy.
                uint8_t *pack = storage + (reader.offset & 3);
                if (!readBytes(&reader, pack, size) || !readAudio(&reader, audio, index+Lead)) continue;
                late = index && (int32_t)(systemCounterGetTicks()-due) > (int32_t)frameTicks;
                if (!late && !decode(pack, size, pixels)) {
                    problem = "Decode";
                    continue;
                }
                ok = true;
                break;
            }
            if (!ok) {
                snprintf(failure, sizeof failure, "%s error at frame %u", problem, (unsigned)index);
                break;
            }
            if (late) {
                scanKeys();
                if (keysDown() & skip) break;
                if (onVBlank) onVBlank();
                continue;
            }
            DC_FlushRange(pixels,FrameBytes);
            bool ahead = index && index+1 < info.frames && reader.capacity > ReadBytes;
            bool present = !ahead || readAhead(&reader, due, skip);
            if (!present || !waitFrame(index ? due : systemCounterGetTicks(), skip, onVBlank)) break;
            dmaCopyWords(3,pixels,screen,FrameBytes);
            if (!index) {
                start = systemCounterGetTicks();
                bgShow(bg);
                setBrightness(1,0);
                for (unsigned side = 0; side < 2; side++) {
                    if (audioPlayPriority(AudioDialogue, audio, audio+side*RingBytes, RingBytes,
                                          37800, 100, 127*side, true, 0) < 0) ok = false;
                }
                if (!ok) {
                    strcpy(failure, "Movie audio unavailable");
                    break;
                }
            }
            if (index+1 == info.frames) waitFrame(start+info.frames*frameTicks, skip, onVBlank);
        }
        setBrightness(1,-16);
        bgInitHidden(3,BgType_Bmp8,BgSize_B8_256x256,0,0);
        bgSetPriority(bg,0);
    }
    free(reader.page);
    free(pixels);
    free(storage);
    audioFree(audio);
    return ok;
}

bool moviePlay(FILE *file) { return play(file, KEY_START, NULL); }

bool moviePlayIntro(FILE *file, void (*onVBlank)(void))
{
    return play(file, KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_SELECT | KEY_L | KEY_R |
                      KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_TOUCH, onVBlank);
}
