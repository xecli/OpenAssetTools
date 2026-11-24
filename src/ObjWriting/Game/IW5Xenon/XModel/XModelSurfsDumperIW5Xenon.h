#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>

namespace xmodel_surfs
{
    // Writes the console surfaces file of every XModelSurfs (see XModelFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetXModelSurfs>
    {
    public:
        // The surface of an asset that first stored a buffer, a rigid list or a collision tree.
        struct Owner
        {
            std::size_t order;
            const char* name;
            std::size_t surface;
            std::size_t list;
        };

        struct Range
        {
            std::size_t bytes;
            Owner owner;
        };

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetXModelSurfs::Type>& asset) override;

    private:
        void IndexZone(const Zone& zone);

        const Zone* m_indexed_zone = nullptr;
        std::unordered_map<const IW5Xenon::XModelSurfs*, std::size_t> m_order;
        std::map<std::uintptr_t, Range> m_buffers[3];
        std::unordered_map<const IW5Xenon::SurfaceRigidList*, Owner> m_rigid_lists;
        std::unordered_map<const IW5Xenon::SurfaceCollisionTree*, Owner> m_trees;
        std::unordered_map<const IW5Xenon::XModelSurfs*, std::string> m_models;
    };
} // namespace xmodel_surfs
