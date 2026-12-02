#include <nds.h>
#include "actor.h"

ARM_CODE void actorSubmitMesh(const ActorPosition *positions, const ActorCorner *corners,
                              const ActorBatch *batches, unsigned batchCount, unsigned firstPalette,
                              unsigned paletteMask, unsigned hiddenMeshes)
{
    const ActorCorner *corner = corners;
    for (unsigned i = 0; i < batchCount; i++) {
        const ActorBatch *batch = &batches[i];
        if (batch->palette & hiddenMeshes) {
            corner += batch->count;
            continue;
        }
        GFX_PAL_FORMAT = 2*(firstPalette+(batch->palette & paletteMask));
        glBegin(batch->sides == 3 ? GL_TRIANGLES : GL_QUADS);
        for (unsigned j = 0; j < batch->count; j++, corner++) {
            const int16_t *position = positions[corner->vertex].xyz;
            glTexCoord2t16(corner->u << 4, corner->v << 4);
            glVertex3v16(position[0], position[1], position[2]);
        }
        glEnd();
    }
}
