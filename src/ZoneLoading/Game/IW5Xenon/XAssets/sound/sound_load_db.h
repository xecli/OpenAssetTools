#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_Sound final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_Sound(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<Sound>* Load(Sound** value);

    private:
        void LoadInline(Sound** value);
        void LoadAliases(SoundAlias*& aliases, size_t count);
        void LoadFiles(SoundFile*& files);
        void CollectDependencies(const Sound& value);
        LoadContext& Context() const;
        XAssetInfo<Sound>* m_asset_info;
        unsigned m_variant_count;
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
