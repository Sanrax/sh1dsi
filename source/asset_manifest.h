#ifndef SH1_ASSET_MANIFEST_H
#define SH1_ASSET_MANIFEST_H

#include <stdbool.h>

// The failed filename is available even when the package index cannot be read.
enum { AssetNameBytes = 32 };
bool assetManifestCheck(const char *dir, char failed[AssetNameBytes]);

#endif
