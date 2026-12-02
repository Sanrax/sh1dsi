// Use with asset_manifest.py from this directory to check the native boot validator.
#include "asset_manifest.h"
#include <assert.h>
#include <string.h>

int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 3);
    char failed[AssetNameBytes];
    assert(assetManifestCheck(argv[1], failed) == (argc == 2));
    if (argc == 3) assert(strcmp(failed, argv[2]) == 0);
}
