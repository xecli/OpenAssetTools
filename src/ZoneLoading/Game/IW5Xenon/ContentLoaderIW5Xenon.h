#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Loading/ContentLoaderBase.h"
#include "Loading/IContentLoadingEntryPoint.h"

namespace IW5Xenon
{
    class ContentLoader final : public ContentLoaderBase, public IContentLoadingEntryPoint
    {
    public:
        ContentLoader(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        void Load() override;

    private:
        void LoadBigEndianXStringArray(size_t count);
        void LoadScriptStrings(ScriptStringList& list);
        void LoadAsset(XAsset& asset, size_t index);
        void LoadAssetTable(XAsset* assets, size_t count);

        LoadContext& m_context;
    };
} // namespace IW5Xenon
