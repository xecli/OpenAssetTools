#pragma once

#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/ShaderTypesIW5Xenon.h"
#include "Loading/ContentLoaderBase.h"

namespace IW5Xenon
{
    // TU24 embeds vertex shaders in MaterialPass records. This helper loads
    // their FF inline roots or resolves their packed aliases; it does not
    // register a separate asset-pool entry.
    class Loader_VertexShader final : public ContentLoaderBase
    {
    public:
        Loader_VertexShader(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        void Load(VertexShader** shader);

    private:
        void LoadInline(VertexShader** shader);
        void LoadProgram(ShaderLoadDef& definition);

        LoadContext& m_context;
    };
} // namespace IW5Xenon
