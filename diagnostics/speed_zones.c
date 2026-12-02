// Exercise the inclusive bounds and priority from Map_SpeedZoneTypeGet.
#include "room.h"
#include <assert.h>

enum { Slow = 14336, Normal = 16384, Fast = 20480 };
#define M(x) ((x)*4096)

int main(void)
{
    assert(mapRunSpeed(MapSchoolUpper, M(-100), M(20)) == Slow);
    assert(mapRunSpeed(MapSchoolGround, M(-80), M(-40)) == Normal);
    assert(mapRunSpeed(MapSchoolRestored, M(-80)-1, M(-40)) == Slow);
    assert(mapRunSpeed(MapSchoolGround, M(20), M(-20)) == Slow);
    assert(mapRunSpeed(MapOtherworldGround, M(20), M(-20)) == Normal);
    assert(mapRunSpeed(MapOtherworldUpper, M(20), M(-20)) == Normal);
    assert(mapRunSpeed(MapSchoolBoss, M(20), M(-20)) == Normal);
    assert(mapRunSpeed(MapOldTown, M(-280), M(200)) == Fast);
    assert(mapRunSpeed(MapOldTown, M(-280), M(200)+1) == Normal);
    assert(mapRunSpeed(MapOldTown, M(40), M(240)) == Fast);
    assert(mapRunSpeed(MapOldTown, M(40)+1, M(240)) == Slow);
    assert(mapRunSpeed(MapChurch, M(-80), M(-40)) == Normal);
    assert(mapRunSpeed(MapChurch, M(-80)-1, M(-40)) == Slow);
    puts("Verified running speeds at authored boundaries.");
}
