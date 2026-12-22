#include "backend/basematerialshader.h"

#include <QSGTexture>

#include "rendergraph/material.h"

using namespace rendergraph;

bool BaseMaterialShader::updateUniformData(RenderState& state,
        QSGMaterial* newMaterial,
        QSGMaterial* oldMaterial) {
    auto* pNewMaterial = static_cast<Material*>(newMaterial);
    QByteArray* buf = state.uniformData();

    bool result;
    if (oldMaterial != newMaterial) {
        // The uniform buffer belongs to the batch, not to the material: when
        // the scene graph renders a different material with this shader (or
        // starts a new batch, oldMaterial == nullptr), the buffer still holds
        // the previous material's values. Write all of them, otherwise e.g. a
        // loop highlight is drawn with another range's color now and then.
        memcpy(buf->data(),
                pNewMaterial->uniformsCache().data(),
                pNewMaterial->uniformsCache().size());
        pNewMaterial->clearUniformsCacheDirty();
        result = true;
    } else {
        result = pNewMaterial->updateUniformsByteArray(buf);
    }

    // Copying the cache above also overwrote the matrix slot, so write the
    // matrix whenever the buffer changed, not only when the matrix did.
    if (result || state.isMatrixDirty()) {
        const QMatrix4x4 m = state.combinedMatrix();
        memcpy(buf->data(), m.constData(), 64);
        result = true;
    }

    return result;
}

/// Override for QSGMaterialShader; this function is called by the Qt scene graph to prepare use of
/// sampled images in the shader, typically in the form of combined image samplers.
void BaseMaterialShader::updateSampledImage(RenderState& state,
        int binding,
        QSGTexture** texture,
        QSGMaterial* newMaterial,
        QSGMaterial* oldMaterial) {
    if (!newMaterial || !static_cast<Material*>(newMaterial)->texture(binding)) {
        *texture = nullptr;
        return;
    }
    *texture = static_cast<Material*>(newMaterial)->texture(binding)->backendTexture();
    (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
}
