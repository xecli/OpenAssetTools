#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_StructuredDataDefSet final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_StructuredDataDefSet(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::StructuredDataDefSet>* Load(IW5::StructuredDataDefSet** asset);

    private:
        void LoadInline(IW5::StructuredDataDefSet** asset);
        void LoadStructuredDataDefSet(IW5::StructuredDataDefSet& set);
        void LoadStructuredDataDef(IW5::StructuredDataDef& def);
        void LoadStructuredDataEnum(IW5::StructuredDataEnum& e);
        void LoadStructuredDataStruct(IW5::StructuredDataStruct& s);
        XAssetInfo<IW5::StructuredDataDefSet>* m_asset_info;
    };
} // namespace IW5Xenon
