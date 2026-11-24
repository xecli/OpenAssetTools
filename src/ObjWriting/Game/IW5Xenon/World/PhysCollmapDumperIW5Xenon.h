#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <string>
#include <unordered_map>

namespace phys_collmap
{
    // The collmap a plane of the zone was first written with, and its index in that collmap's planes.
    struct PlaneOwner
    {
        std::string collmap;
        size_t index;
    };

    // Writes physcollmap/<name>.json (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetPhysCollMap>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetPhysCollMap::Type>& asset) override;

    private:
        void FindPlaneOwners(const Zone& zone);

        bool m_owners_found = false;
        // The collmap that stores each plane of the zone first: a later collmap refers to it there.
        std::unordered_map<const IW5Xenon::PhysicsPlane*, PlaneOwner> m_plane_owner;
    };
} // namespace phys_collmap
