#include "PhysCollmapDumperIW5Xenon.h"

#include "Utils/Logging/Log.h"
#include "WorldDumpIW5Xenon.h"

#include <format>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class CollmapDumpError final : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    nlohmann::ordered_json Floats(const StoredFloat* p, const size_t count)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < count; i++)
            j.push_back(WorldFloatToJson(p[i].Get()));
        return j;
    }

    nlohmann::ordered_json Bounds(const PhysicsBoundsRecord& bounds)
    {
        nlohmann::ordered_json j;
        j["midPoint"] = Floats(bounds.midPoint, 3u);
        j["halfSize"] = Floats(bounds.halfSize, 3u);
        return j;
    }

    // The planes of a collmap in the order the fastfile stores them (Loader_PhysCollmap, ContentWriter::WriteAsset_PhysCollmap):
    // for each brush, its side planes, then its planes array unless that starts at a plane stored before. A plane a collmap
    // stored earlier in the zone is that collmap's: it is referenced as {"collmap": <name>, "plane": <index>}. A brush plane
    // run is named by its first plane; the fastfile stores only that.
    class PlanePool
    {
    public:
        PlanePool(const std::unordered_map<const PhysicsPlane*, phys_collmap::PlaneOwner>& owners, std::string collmap)
            : m_owners(owners),
              m_collmap(std::move(collmap))
        {
        }

        nlohmann::ordered_json Add(const PhysicsPlane* plane)
        {
            if (auto reference = Find(plane))
                return std::move(*reference);
            m_index.emplace(plane, m_planes.size());
            m_planes.push_back(plane);
            return m_planes.size() - 1u;
        }

        nlohmann::ordered_json AddRun(const PhysicsPlane* planes, const size_t count)
        {
            if (auto reference = Find(planes))
                return std::move(*reference);
            const auto first = m_planes.size();
            for (size_t i = 0u; i < count; i++)
            {
                if (Find(planes + i))
                    throw CollmapDumpError("a brush plane array overlaps planes stored before it");
                Add(planes + i);
            }
            return first;
        }

        [[nodiscard]] const std::vector<const PhysicsPlane*>& Planes() const
        {
            return m_planes;
        }

    private:
        [[nodiscard]] std::optional<nlohmann::ordered_json> Find(const PhysicsPlane* plane) const
        {
            if (const auto own = m_index.find(plane); own != m_index.end())
                return nlohmann::ordered_json(own->second);
            if (const auto other = m_owners.find(plane); other != m_owners.end() && other->second.collmap != m_collmap)
            {
                nlohmann::ordered_json reference;
                reference["collmap"] = other->second.collmap;
                reference["plane"] = other->second.index;
                return reference;
            }
            return std::nullopt;
        }

        const std::unordered_map<const PhysicsPlane*, phys_collmap::PlaneOwner>& m_owners;
        std::string m_collmap;
        std::vector<const PhysicsPlane*> m_planes;
        std::unordered_map<const PhysicsPlane*, size_t> m_index;
    };

    nlohmann::ordered_json Plane(const PhysicsPlane& plane)
    {
        const auto& record = plane.source;
        nlohmann::ordered_json j;
        j["normal"] = Floats(record.normal, 3u);
        j["dist"] = WorldFloatToJson(record.dist.Get());
        j["type"] = record.type;
        j["signbits"] = record.signbits;
        j["pad"] = nlohmann::ordered_json::array({record.pad12[0], record.pad12[1]});
        return j;
    }

    nlohmann::ordered_json Brush(const PhysicsBrush& brush, PlanePool& pool)
    {
        nlohmann::ordered_json j;
        j["bounds"] = Bounds(brush.source.bounds);
        j["numsides"] = brush.sideCount;
        j["glassPieceIndex"] = brush.source.glassPieceIndex.Get();
        if (brush.sides)
        {
            auto& jSides = j["sides"] = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < brush.sideCount; i++)
            {
                const auto& side = brush.sides[i];
                nlohmann::ordered_json jSide;
                jSide["plane"] = side.plane ? pool.Add(side.plane) : nlohmann::ordered_json();
                jSide["materialNum"] = side.source.materialNum.Get();
                jSide["firstAdjacentSideOffset"] = side.source.firstAdjacentSideOffset;
                jSide["edgeCount"] = side.source.edgeCount;
                jSides.push_back(std::move(jSide));
            }
        }
        else
            j["sides"] = nullptr;
        j["baseAdjacentSide"] = brush.adjacency ? nlohmann::ordered_json(WorldHex(brush.adjacency, brush.adjacencyByteCount)) : nlohmann::ordered_json();
        auto axial = nlohmann::ordered_json::array();
        auto offsets = nlohmann::ordered_json::array();
        auto edges = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < 2u; i++)
        {
            auto a = nlohmann::ordered_json::array(), o = nlohmann::ordered_json::array(), e = nlohmann::ordered_json::array();
            for (size_t k = 0u; k < 3u; k++)
            {
                a.push_back(brush.source.axialMaterialNum[i][k].Get());
                o.push_back(brush.source.firstAdjacentSideOffsets[i][k]);
                e.push_back(brush.source.edgeCount[i][k]);
            }
            axial.push_back(std::move(a));
            offsets.push_back(std::move(o));
            edges.push_back(std::move(e));
        }
        j["axialMaterialNum"] = std::move(axial);
        j["firstAdjacentSideOffsets"] = std::move(offsets);
        j["edgeCount"] = std::move(edges);
        j["totalEdgeCount"] = brush.adjacencyByteCount;
        j["planes"] = brush.planes ? pool.AddRun(brush.planes, brush.sideCount) : nlohmann::ordered_json();
        return j;
    }

    // The collmap's members; its planes are those the pool collects while its brushes are written.
    nlohmann::ordered_json CollmapJson(const PhysCollmap& collmap, PlanePool& pool)
    {
        auto j = WorldJsonHeader("physcollmap");
        nlohmann::ordered_json jMass;
        jMass["centerOfMass"] = Floats(collmap.source.mass.centerOfMass, 3u);
        jMass["momentsOfInertia"] = Floats(collmap.source.mass.momentsOfInertia, 3u);
        jMass["productsOfInertia"] = Floats(collmap.source.mass.productsOfInertia, 3u);
        j["mass"] = std::move(jMass);
        j["bounds"] = Bounds(collmap.source.bounds);
        j["count"] = collmap.count;

        nlohmann::ordered_json jGeoms;
        if (collmap.geoms)
        {
            jGeoms = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < collmap.count; i++)
            {
                const auto& geom = collmap.geoms[i];
                nlohmann::ordered_json jGeom;
                jGeom["type"] = geom.source.type.Get();
                auto orientation = nlohmann::ordered_json::array();
                for (size_t row = 0u; row < 3u; row++)
                    orientation.push_back(Floats(geom.source.orientation[row], 3u));
                jGeom["orientation"] = std::move(orientation);
                jGeom["bounds"] = Bounds(geom.source.bounds);
                jGeoms.push_back(std::move(jGeom));
            }
            // Brushes are stored after all geometry records, each with its sides and planes (so planes are indexed in that
            // order).
            for (size_t i = 0u; i < collmap.count; i++)
                jGeoms[i]["brush"] = collmap.geoms[i].brush ? Brush(*collmap.geoms[i].brush, pool) : nlohmann::ordered_json();
        }
        j["geoms"] = std::move(jGeoms);
        return j;
    }
} // namespace

namespace phys_collmap
{
    // Which collmap stores each plane first: collmaps in the order the zone holds them (the order the fastfile stores them),
    // so that a collmap refers only to planes stored before it.
    void DumperIW5Xenon::FindPlaneOwners(const Zone& zone)
    {
        m_owners_found = true;
        for (const auto* asset : zone.m_pools)
        {
            if (asset->m_type != ASSET_TYPE_PHYSCOLLMAP || asset->IsReference())
                continue;
            try
            {
                PlanePool pool(m_plane_owner, asset->m_name);
                CollmapJson(*static_cast<const PhysCollmap*>(asset->m_ptr), pool);
                for (size_t i = 0u; i < pool.Planes().size(); i++)
                    m_plane_owner.emplace(pool.Planes()[i], PlaneOwner{asset->m_name, i});
            }
            catch (const CollmapDumpError&)
            {
                // Reported when the collmap is dumped.
            }
        }
    }

    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetPhysCollMap::Type>& asset)
    {
        if (!m_owners_found)
            FindPlaneOwners(context.m_zone);
        try
        {
            PlanePool pool(m_plane_owner, asset.m_name);
            auto j = CollmapJson(*asset.Asset(), pool);
            auto& jPlanes = j["planes"] = nlohmann::ordered_json::array();
            for (const auto* plane : pool.Planes())
                jPlanes.push_back(Plane(*plane));
            if (const auto file = context.OpenAssetFile(GetWorldJsonFileName(PHYSCOLLMAP_FOLDER, asset.m_name)))
                *file << std::setw(4) << j << "\n";
        }
        catch (const CollmapDumpError& e)
        {
            con::error("PhysCollmap \"{}\" cannot be written to a file: {}", asset.m_name, e.what());
        }
    }
} // namespace phys_collmap
