#ifndef SH1_MAP_OVERLAY_H
#define SH1_MAP_OVERLAY_H

// USA 1.1 e_MapIdx. T and X are reserved test entries. The numeric index
// addresses the same overlay in camera data, WorldEnv and enemy save masks.
typedef enum {
    Map0S00 = 0, Map0S01 = 1, Map0S02 = 2,
    Map1S00 = 3, Map1S01 = 4, Map1S02 = 5, Map1S03 = 6, Map1S04 = 7, Map1S05 = 8, Map1S06 = 9,
    Map2S00 = 10, Map2S01 = 11, Map2S02 = 12, Map2S03 = 13, Map2S04 = 14,
    Map3S00 = 15, Map3S01 = 16, Map3S02 = 17, Map3S03 = 18, Map3S04 = 19, Map3S05 = 20, Map3S06 = 21,
    Map4S00 = 22, Map4S01 = 23, Map4S02 = 24, Map4S03 = 25, Map4S04 = 26, Map4S05 = 27, Map4S06 = 28,
    Map5S00 = 29, Map5S01 = 30, Map5S02 = 31, Map5S03 = 32,
    Map6S00 = 33, Map6S01 = 34, Map6S02 = 35, Map6S03 = 36, Map6S04 = 37, Map6S05 = 38,
    Map7S00 = 39, Map7S01 = 40, Map7S02 = 41, Map7S03 = 42,
    MapTS00 = 43,
    MapXS00 = 44,
    MapOverlayCount, MapNoOverlay = 255,

    MapSchoolGround = Map1S00, MapSchoolUpper = Map1S01,
    MapOtherworldGround = Map1S02, MapOtherworldUpper = Map1S03,
    MapSchoolBoss = Map1S05, MapSchoolRestored = Map1S06,
    MapOldTown = Map2S00, MapChurch = Map2S01
} MapOverlay;

#endif
