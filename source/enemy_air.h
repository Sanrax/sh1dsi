#ifndef SH1_ENEMY_AIR_H
#define SH1_ENEMY_AIR_H

#include "scene_model.h"

// Scripted shots and live flight share the same texture slot and motion data.
const SceneModel *airScreamerModel(void);
bool airReadModel(FILE *file, unsigned slot);
void airReleaseModel(void);

#endif
