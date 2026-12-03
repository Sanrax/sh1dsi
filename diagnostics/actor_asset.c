// Exercise replacement and rejection in the shared character asset reader.
#include <assert.h>
#include <stdlib.h>
#include "actor_asset.h"

static FILE *fixture(unsigned fault)
{
    ActorBone bones[] = {{-1, -1, -1, {0}}, {0, 0, 0, {0}}, {1, 1, -1, {0, -8, 0}}};
    static const int8_t motion[][21] = {
        {4, -8, 6, 127, 0, 0, 0, 127, 0, 0, 0, 127, 127, 0, 0, 0, 127, 0, 0, 0, 127},
        {1, -6, 2, 127, 0, 0, 0, 127, 0, 0, 0, 127, 127, 0, 0, 0, 127, 0, 0, 0, 127},
    };
    static const ActorVertex vertices[] = {{{3, 2, 1}, 1}, {{0, 0, 1}, 2}};
    ActorBatch batch = {64, 3, 3};
    ActorCorner corners[] = {{0, 0, 0}, {1, 1, 1}, {0, 2, 0}};
    if (fault == 2) bones[2].parent = 2;
    if (fault == 3) batch.palette |= 128;
    if (fault == 4) corners[2].vertex = 2;
    if (fault == 5) corners[2].u = 128;

    FILE *file = tmpfile();
    assert(file);
    assert(fwrite(bones, sizeof bones, 1, file) == 1);
    assert(fwrite(motion, fault == 1 ? sizeof motion-1 : sizeof motion, 1, file) == 1);
    if (fault != 1) {
        assert(fwrite(vertices, sizeof vertices, 1, file) == 1);
        assert(fwrite(&batch, sizeof batch, 1, file) == 1);
        assert(fwrite(corners, sizeof corners, 1, file) == 1);
    }
    rewind(file);
    return file;
}

static void checkFixture(void)
{
    static const ActorAssetFormat format = {
        .boneCount = 3, .rotationCount = 2, .translationCount = 1, .translationShift = 1,
        .frameCount = 2, .frameBytes = 21, .rootYBias = 3, .textureWidth = 128, .textureHeight = 128,
        .paletteMask = 3, .variantBits = 64 | 128
    };
    ActorAsset model = {0};
    FILE *file = fixture(0);
    assert(actorReadAsset(file, &model, &format, 2, 1, 3));
    fclose(file);
    uintptr_t storage = (uintptr_t)model.storage;
    assert(storage && model.vertexCount == 2 && model.corners[1].vertex == 1);
    ActorMatrix pose[3];
    ActorPosition positions[2];
    ActorFrame frame = {actorKeyframe(&model, 0), actorKeyframe(&model, 1), 2048};
    actorBuildPose(pose, &model.rig, frame, NULL);
    assert(pose[1].t[0] == 5 && pose[1].t[1] == -17 && pose[1].t[2] == 8);
    assert(pose[2].t[1] == -33);
    actorSkinVertices(positions, pose, model.vertices, model.vertexCount);
    assert(positions[0].xyz[0] == 56 && positions[0].xyz[1] == 128 && positions[0].xyz[2] == -64);
    assert(positions[1].xyz[0] == 40 && positions[1].xyz[1] == 264 && positions[1].xyz[2] == -64);

    for (unsigned fault = 1; fault <= 5; fault++) {
        file = fixture(fault);
        assert(!actorReadAsset(file, &model, &format, 2, 1, 3));
        fclose(file);
        assert((uintptr_t)model.storage == storage && model.vertices[1].bone == 2);
    }
    file = fixture(0);
    assert(actorReadAsset(file, &model, &format, 2, 1, 3));
    fclose(file);
    assert(model.storage && (uintptr_t)model.storage != storage);
    actorReleaseAsset(&model);
    assert(!model.storage && !model.vertexCount);
    actorReleaseAsset(&model);
}

static void checkGreyChild(const char *path)
{
    static const ActorAssetFormat format = {
        .boneCount = 16, .rotationCount = 15, .translationCount = 1, .translationShift = 1,
        .frameCount = 507, .frameBytes = 138, .textureWidth = 128, .textureHeight = 128,
        .paletteMask = 3
    };
    ActorAsset model = {0};
    FILE *file = fopen(path, "rb");
    assert(file && actorReadAsset(file, &model, &format, 132, 7, 713));
    assert(fgetc(file) == EOF && !ferror(file));
    fclose(file);
    ActorMatrix pose[16];
    ActorPosition positions[132];
    for (unsigned i = 0; i < format.frameCount; i++) {
        const int8_t *current = actorKeyframe(&model, i);
        const int8_t *next = actorKeyframe(&model, (i+1)%format.frameCount);
        actorBuildPose(pose, &model.rig, (ActorFrame){current, next, 2048}, NULL);
        actorSkinVertices(positions, pose, model.vertices, model.vertexCount);
    }
    actorReleaseAsset(&model);
}

int main(int argc, char **argv)
{
    assert(argc <= 2);
    checkFixture();
    if (argc == 2) checkGreyChild(argv[1]);
}
