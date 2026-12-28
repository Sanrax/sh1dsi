#include "asset_manifest.h"
#include "asset_contract.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

typedef struct { char magic[4]; uint16_t version, count; } ManifestHeader;
typedef struct {
    char name[AssetNameBytes];
    uint32_t bytes;
    char prefix[4];
    uint32_t checksum; // Verified by the host packager.
} ManifestEntry;
_Static_assert(sizeof(ManifestHeader) == 8 && sizeof(ManifestEntry) == 44, "asset manifest layout");

static bool validName(const char name[AssetNameBytes])
{
    const char *end = memchr(name, 0, AssetNameBytes);
    if (!end || end-name < 5 || memcmp(end-4, ".dat", 4) || !strcmp(name, "manifest.dat"))
        return false;
    for (const char *c = name; c < end-4; c++)
        if ((*c < 'a' || *c > 'z') && (*c < '0' || *c > '9')) return false;
    for (const char *c = end+1; c < name+AssetNameBytes; c++)
        if (*c) return false;
    return true;
}

static bool matchesAsset(const char *path, const ManifestEntry *entry)
{
    struct stat info;
    if (stat(path, &info) || !S_ISREG(info.st_mode) || info.st_size != entry->bytes)
        return false;
    FILE *asset = fopen(path, "rb");
    if (!asset) return false;
    char prefix[4];
    bool valid = fread(prefix, sizeof prefix, 1, asset) == 1 && !memcmp(prefix, entry->prefix, sizeof prefix);
    fclose(asset);
    return valid;
}

bool assetManifestCheck(const char *dir, char failed[AssetNameBytes])
{
    char path[64];
    strcpy(failed, "manifest.dat");
    int length = snprintf(path, sizeof path, "%s/%s", dir, failed);
    if (length < 0 || (size_t)length >= sizeof path) return false;
    FILE *manifest = fopen(path, "rb");
    if (!manifest) return false;
    ManifestHeader header;
    bool valid = fread(&header, sizeof header, 1, manifest) == 1 && !memcmp(header.magic, "SHMF", 4) &&
                 header.version == ManifestVersion && header.count == sizeof requiredAssets/sizeof *requiredAssets;
    for (unsigned i = 0; valid && i < header.count; i++) {
        const char *expected = requiredAssets[i];
        ManifestEntry entry;
        if (fread(&entry, sizeof entry, 1, manifest) != 1 || !validName(entry.name) ||
            strcmp(expected+4, entry.name) || entry.bytes < sizeof entry.prefix ||
            (memcmp(expected, "----", 4) && memcmp(expected, entry.prefix, 4))) {
            valid = false;
            break;
        }
        length = snprintf(path, sizeof path, "%s/%s", dir, entry.name);
        valid = length >= 0 && (size_t)length < sizeof path && matchesAsset(path, &entry);
        if (!valid) strcpy(failed, entry.name);
    }
    valid = valid && fgetc(manifest) == EOF && !ferror(manifest);
    fclose(manifest);
    return valid;
}
