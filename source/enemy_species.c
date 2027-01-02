#include "enemy_internal.h"

const EnemySpecies *enemySpeciesForType(uint8_t type, bool grouped)
{
    if (grouped && type == townAirSpecies.type) return &townAirSpecies;
    static const EnemySpecies *const species[] = {&stalkerSpecies, &airScreamerSpecies, &groanerSpecies, &creeperSpecies};
    for (unsigned i = 0; i < sizeof species/sizeof species[0]; i++)
        if (species[i]->type == type) return species[i];
    return NULL;
}
