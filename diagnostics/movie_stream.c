// Compile with -Idiagnostics/stubs -I<production>/source. Pass the local
// introfilm.dat, openingfilm.dat, alessa.dat and churchfilm.dat files as arguments.
#include <assert.h>
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"

enum {
    KEY_A=1, KEY_B=2, KEY_X=4, KEY_Y=8, KEY_START=16, KEY_SELECT=32,
    KEY_L=64, KEY_R=128, KEY_UP=256, KEY_DOWN=512, KEY_LEFT=1024, KEY_RIGHT=2048, KEY_TOUCH=4096
};
static unsigned now, frames, button, pressAt, stallAt, channels, pulses;
static void pulse(void) { pulses++; }
static uint16_t screenBuffer[256*192];
static const void *bank;
static void swiWaitForVBlank(void) { now += 16683; }
static void scanKeys(void) {}
static unsigned keysDown(void) { return frames == pressAt ? button : 0; }
static unsigned systemCounterGetTicks(void) { return now; }
static unsigned systemCounterUsecsToTicks(unsigned us) { return us; }
#define bgHide(bg) ((void)0)
#define bgShow(bg) ((void)0)
#define setBrightness(mask, level) ((void)0)
static int mockBackground(int bg) { return bg; }
#define bgInitHidden(bg, ...) mockBackground(bg)
#define bgSetPriority(bg, priority) ((void)0)
static uint16_t *bgGetGfxPtr(int bg) { assert(bg == 3); return screenBuffer; }

static void dmaCopyWords(int channel, const void *data, void *dest, unsigned bytes)
{
    assert(channel == 3 && bytes == sizeof screenBuffer);
    memcpy(dest, data, bytes);
    if (++frames == stallAt) now += 240000;
}

// Inject a short transfer or a bad packet size without editing disc data.
static long badOffset;
static unsigned faults;
static bool corrupt;

static size_t cardRead(void *out, size_t size, size_t count, FILE *file)
{
    long start = ftell(file);
    assert(start >= 0 && !(start%512) && !((uintptr_t)out%32));
    assert(size == 1 && count <= 8192 && !(count%512));
    if (faults && badOffset >= start && badOffset < start+(long)count) {
        faults--;
        if (!corrupt) return fread(out, 1, 512, file);
        size_t n = fread(out, size, count, file);
        ((uint8_t *)out)[badOffset-start] ^= 128;
        return n;
    }
    return fread(out, size, count, file);
}

#define fread cardRead
#include "movie.c"
#undef fread

void lightingScreen(bool active) { assert(!active); }

int audioPlayPriority(AudioPriority priority, const void *owner, const void *pcm, uint32_t bytes,
                      uint16_t rate, uint8_t volume, uint8_t pan, bool loop, uint16_t repeat)
{
    assert(priority == AudioDialogue && owner && bytes == RingBytes && rate == 37800 && loop && !repeat);
    assert(volume && pan == 127*channels && pcm == (const uint8_t *)owner+channels*bytes);
    bank = owner;
    return ++channels;
}

void audioFree(void *owner)
{
    if (channels) assert(channels == 2 && owner == bank);
    channels = 0;
    free(owner);
}

int main(int argc, char **argv)
{
    assert(argc > 1);
    for (int i = 1; i < argc; i++) {
        FILE *file = fopen(argv[i], "rb");
        uint32_t header[3];
        assert(file && fread(header, sizeof header, 1, file) == 1);
        rewind(file);
        frames = button = stallAt = 0;
        now = UINT32_MAX-350000;
        assert(moviePlay(file) && frames == header[1] && !channels && fgetc(file) == EOF);
        printf("%s decoded %u frames\n", argv[i], frames);
        rewind(file);
        frames = 0;
        button = KEY_A;
        pressAt = 33;
        pulses = 0;
        assert(moviePlayIntro(file, pulse) && frames == pressAt && pulses > frames && !channels);
        rewind(file);
        frames = 0;
        button = KEY_START;
        pressAt = 71;
        assert(moviePlay(file) && frames == pressAt && !channels);
        rewind(file);
        frames = 0;
        button = KEY_A;
        pressAt = 33;
        stallAt = 18;
        assert(moviePlay(file) && frames > header[1]-6 && frames < header[1] && !channels);

        // Fail at the transition out of the first few seconds, past ring wrap.
        long position = 12 + 2*Lead*BlockBytes;
        for (int j = 0; j < 50; j++) {
            uint32_t size;
            assert(!fseek(file, position, SEEK_SET) && fread(&size, 4, 1, file) == 1);
            position += 4 + size + 2*BlockBytes;
        }
        badOffset = position+3;
        for (unsigned i = 0; i < 2; i++) {
            rewind(file);
            frames = button = stallAt = 0;
            corrupt = i;
            faults = 2;
            assert(moviePlay(file) && frames == header[1] && !faults && !channels);
            rewind(file);
            frames = 0;
            faults = 3;
            assert(!moviePlay(file) && !channels && !faults);
            assert(strstr(movieError(), "error at frame"));
        }

        // Cut off the second video packet after the stereo channels started.
        rewind(file);
        frames = button = stallAt = 0;
        FILE *bad = tmpfile();
        assert(bad);
        unsigned prefix = sizeof header + 2*Lead*BlockBytes;
        assert(!fseek(file, prefix, SEEK_SET));
        uint32_t first;
        assert(fread(&first, sizeof first, 1, file) == 1);
        rewind(file);
        for (unsigned b = 0; b < prefix+4+first+2*BlockBytes+2; b++) fputc(fgetc(file), bad);
        rewind(bad);
        assert(!moviePlay(bad) && frames == 1 && !channels);
        fclose(bad);
        fclose(file);
    }
}
