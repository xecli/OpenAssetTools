#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/ClipMapTypesIW5Xenon.h"

#include <utility>
#include <vector>

namespace IW5Xenon
{
    class Loader_ClipMap final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_ClipMap(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<ClipMap>* Load(ClipMap** asset);

        // AddonMapEnts (TU24 0x821DA238) keeps its ClipInfo records and cmodels in the current
        // block instead of TEMP. Only -1 marks an inline record there; any other non-null value
        // is a pointer offset.
        void LoadClipInfoInBlock(ClipInfo*& info, std::uint32_t selector);
        ClipMapModel* LoadModelsInBlock(std::uint32_t count);

    private:
        ClipMap* LoadInline();
        void LoadGeometryArrays(ClipMap& map, const ClipMapWire& wire);
        void LoadClipInfo(ClipInfo& info, const ClipInfoWire& wire);
        void KeepTempClipInfo(ClipInfo& info);
        void LoadMapEnts(IW5::MapEnts*& mapEnts, std::uint32_t selector);
        void LoadStageTrigger(ClipMapTriggers& triggers, const ClipMapTriggersWire& wire);
        void LoadStages(ClipMap& map, const ClipMapWire& wire);
        void LoadDynEntities(ClipMap& map, const ClipMapWire& wire);
        void LoadRuntimeArrays(ClipMap& map, const ClipMapWire& wire);
        void LoadDynDependency(ClipMapDynEntityDef& def, const std::uint8_t* wire);
        void BindClipInfoPointers(ClipInfo& info, const std::uint8_t* wire);
        void BindStageTriggerPointers(ClipMapTriggers& triggers, const std::uint8_t* wire);
        void* ResolveAlias(std::uint32_t selector);
        ClipMapBrushSide* ResolveSideAlias(std::uint32_t selector, ClipInfo& info);
        ClipMapPlane* ResolvePlaneAlias(std::uint32_t selector);
        // Every plane array loaded inline so far (block address and count): the game converts a plane alias into any of
        // them, for example a pInfo brush side that refers to the clipmap's own planes while the pInfo has planes of its own.
        std::vector<std::pair<const std::uint8_t*, std::size_t>> m_plane_arrays;
        const std::uint8_t* m_side_wire = nullptr;
        std::size_t m_side_count = 0u;
        const std::uint8_t* m_border_wire = nullptr;
        std::size_t m_border_count = 0u;
        void AddDependency(XAssetInfoGeneric* info);

        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
