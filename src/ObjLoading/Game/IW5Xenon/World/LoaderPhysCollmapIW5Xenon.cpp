#include "LoaderPhysCollmapIW5Xenon.h"

#include "WorldLoadIW5Xenon.h"

#include <unordered_map>

using namespace IW5Xenon;

namespace
{
    // Writes the floats of a member that is an array of the given size (zero when the member is missing).
    void Floats(const nlohmann::json& object, const char* name, StoredFloat* p, const size_t count)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return;
        if (!j.is_array() || j.size() != count)
            throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
        for (size_t i = 0u; i < count; i++)
        {
            float value;
            if (!WorldFloatFromJson(j[i], value))
                throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
            p[i].Set(value);
        }
    }

    void Bounds(const nlohmann::json& object, const char* name, PhysicsBoundsRecord& bounds)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return;
        if (!j.is_object())
            throw WorldFileError(std::format("\"{}\" is not an object", name));
        Floats(j, "midPoint", bounds.midPoint, 3u);
        Floats(j, "halfSize", bounds.halfSize, 3u);
    }

    // A member that is an array of rows of three integers of type T, written as bytes of the given width.
    template<typename T, typename Field> void Rows(const nlohmann::json& object, const char* name, Field (&rows)[2][3])
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return;
        if (!j.is_array() || j.size() != 2u || !j[0].is_array() || j[0].size() != 3u || !j[1].is_array() || j[1].size() != 3u)
            throw WorldFileError(std::format("\"{}\" is not two rows of three integers", name));
        for (size_t i = 0u; i < 6u; i++)
        {
            const auto& value = j[i / 3u][i % 3u];
            if (!value.is_number_integer())
                throw WorldFileError(std::format("\"{}\" is not two rows of three integers", name));
            const auto v = value.get<std::int64_t>();
            if (v < std::numeric_limits<T>::min() || v > std::numeric_limits<T>::max())
                throw WorldFileError(std::format("\"{}\" is out of range", name));
            if constexpr (std::is_same_v<Field, T>)
                rows[i / 3u][i % 3u] = static_cast<T>(v);
            else
                rows[i / 3u][i % 3u].Set(static_cast<T>(v));
        }
    }

    // The planes a collmap holds itself.
    struct OwnPlanes
    {
        PhysicsPlane* planes;
        size_t count;
    };

    class PhysCollmapLoader final : public AssetCreator<AssetPhysCollMap>
    {
    public:
        PhysCollmapLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    PHYSCOLLMAP_FOLDER,
                                    "physcollmap",
                                    "PhysCollmap",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        AssetRegistration<AssetPhysCollMap> registration(assetName);
                                        auto* collmap = Create(file.Json(), assetName, context, registration);
                                        registration.SetAsset(collmap);
                                        return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
                                    });
        }

    private:
        PhysCollmap*
            Create(const nlohmann::json& j, const std::string& assetName, AssetCreationContext& context, AssetRegistration<AssetPhysCollMap>& registration)
        {
            auto* collmap = m_memory.Alloc<PhysCollmap>();
            collmap->name = m_memory.Dup(assetName.c_str());
            auto& record = collmap->source;
            const auto& jMass = WorldMember(j, "mass");
            if (!jMass.is_null() && !jMass.is_object())
                throw WorldFileError("\"mass\" is not an object");
            Floats(jMass, "centerOfMass", record.mass.centerOfMass, 3u);
            Floats(jMass, "momentsOfInertia", record.mass.momentsOfInertia, 3u);
            Floats(jMass, "productsOfInertia", record.mass.productsOfInertia, 3u);
            Bounds(j, "bounds", record.bounds);

            // Every plane of the collmap in one array, so that a brush plane run continues over the planes after its first
            // as it does in the fastfile; a plane of another collmap is taken from that collmap's array.
            const auto& jPlanes = WorldArray(j, "planes");
            const auto planeCount = jPlanes.is_null() ? 0u : jPlanes.size();
            auto* planes = m_memory.Alloc<PhysicsPlane>(planeCount + 1u);
            for (size_t i = 0u; i < planeCount; i++)
            {
                const auto& jPlane = jPlanes[i];
                if (!jPlane.is_object())
                    throw WorldFileError("a plane is not an object");
                auto& plane = planes[i].source;
                Floats(jPlane, "normal", plane.normal, 3u);
                plane.dist.Set(WorldFloat(jPlane, "dist"));
                plane.type = WorldNumber<std::uint8_t>(jPlane, "type");
                plane.signbits = WorldNumber<std::uint8_t>(jPlane, "signbits");
                const auto& jPad = WorldMember(jPlane, "pad");
                if (!jPad.is_null())
                {
                    if (!jPad.is_array() || jPad.size() != 2u || !jPad[0].is_number_unsigned() || !jPad[1].is_number_unsigned()
                        || jPad[0].get<std::uint64_t>() > 0xFFu || jPad[1].get<std::uint64_t>() > 0xFFu)
                        throw WorldFileError("\"pad\" is not two bytes");
                    plane.pad12[0] = jPad[0].get<std::uint8_t>();
                    plane.pad12[1] = jPad[1].get<std::uint8_t>();
                }
            }

            m_own_planes[assetName] = OwnPlanes{planes, planeCount};
            const PlaneResolver resolver{
                *this, OwnPlanes{planes, planeCount},
                 context, registration
            };

            const auto& jGeoms = WorldArray(j, "geoms");
            if (jGeoms.is_null())
            {
                collmap->count = WorldNumber<std::uint32_t>(j, "count");
                record.count.Set(collmap->count);
                return collmap;
            }
            collmap->count = static_cast<std::uint32_t>(jGeoms.size());
            if (WorldNumber<std::uint32_t>(j, "count", collmap->count) != collmap->count)
                throw WorldFileError("\"count\" is not the number of \"geoms\"");
            record.count.Set(collmap->count);
            collmap->geoms = m_memory.Alloc<PhysGeomInfo>(jGeoms.empty() ? 1u : jGeoms.size());
            for (size_t i = 0u; i < jGeoms.size(); i++)
            {
                const auto& jGeom = jGeoms[i];
                if (!jGeom.is_object())
                    throw WorldFileError("a geometry is not an object");
                auto& geom = collmap->geoms[i];
                geom.source.type.Set(WorldNumber<std::int32_t>(jGeom, "type"));
                const auto& jOrientation = WorldMember(jGeom, "orientation");
                if (!jOrientation.is_null())
                {
                    if (!jOrientation.is_array() || jOrientation.size() != 3u)
                        throw WorldFileError("\"orientation\" is not three rows");
                    for (size_t row = 0u; row < 3u; row++)
                    {
                        const nlohmann::json rowObject{
                            {"row", jOrientation[row]}
                        };
                        Floats(rowObject, "row", geom.source.orientation[row], 3u);
                    }
                }
                Bounds(jGeom, "bounds", geom.source.bounds);
                const auto& jBrush = WorldMember(jGeom, "brush");
                if (!jBrush.is_null())
                    geom.brush = CreateBrush(jBrush, resolver);
            }
            return collmap;
        }

        // A plane reference: an index into the collmap's planes, or {"collmap": <name>, "plane": <index>} for a plane of a
        // collmap stored before it. A brush plane run must fit the planes of the collmap that holds its first plane.
        struct PlaneResolver
        {
            PhysicsPlane* Resolve(const nlohmann::json& j, const char* what, const size_t runCount) const
            {
                auto source = own;
                auto index = j;
                if (j.is_object())
                {
                    const auto& jCollmap = WorldMember(j, "collmap");
                    if (!jCollmap.is_string())
                        throw WorldFileError(std::format("{} names no collmap", what));
                    const auto& name = jCollmap.get_ref<const std::string&>();
                    auto* other = context.LoadDependency<AssetPhysCollMap>(name);
                    const auto found = loader.m_own_planes.find(name);
                    if (!other || found == loader.m_own_planes.end())
                        throw WorldFileError(std::format("{} is in physcollmap \"{}\", which cannot be loaded from its file", what, name));
                    registration.AddDependency(other);
                    source = found->second;
                    index = WorldMember(j, "plane");
                }
                // A run of no planes (a brush without sides) may start at the end of the array.
                const auto first = index.is_number_unsigned() ? index.get<std::uint64_t>() : std::numeric_limits<std::uint64_t>::max();
                if (first > source.count || source.count - first < std::max<size_t>(runCount, 1u) - (runCount ? 0u : 1u))
                    throw WorldFileError(std::format("{} is not an index of \"planes\"", what));
                return &source.planes[index.get<size_t>()];
            }

            PhysCollmapLoader& loader;
            OwnPlanes own;
            AssetCreationContext& context;
            AssetRegistration<AssetPhysCollMap>& registration;
        };

        PhysicsBrush* CreateBrush(const nlohmann::json& j, const PlaneResolver& resolver) const
        {
            if (!j.is_object())
                throw WorldFileError("a brush is not an object");
            auto* brush = m_memory.Alloc<PhysicsBrush>();
            auto& record = brush->source;
            Bounds(j, "bounds", record.bounds);
            brush->sideCount = WorldNumber<std::uint16_t>(j, "numsides");
            record.numSides.Set(brush->sideCount);
            record.glassPieceIndex.Set(WorldNumber<std::uint16_t>(j, "glassPieceIndex"));
            Rows<std::int16_t>(j, "axialMaterialNum", record.axialMaterialNum);
            Rows<std::uint8_t>(j, "firstAdjacentSideOffsets", record.firstAdjacentSideOffsets);
            Rows<std::uint8_t>(j, "edgeCount", record.edgeCount);
            brush->adjacencyByteCount = WorldNumber<std::uint32_t>(j, "totalEdgeCount");
            record.totalEdgeCount.Set(brush->adjacencyByteCount);

            const auto& jSides = WorldArray(j, "sides");
            if (!jSides.is_null())
            {
                if (jSides.size() != brush->sideCount)
                    throw WorldFileError("\"sides\" does not hold \"numsides\" sides");
                brush->sides = m_memory.Alloc<PhysicsBrushSide>(brush->sideCount ? brush->sideCount : 1u);
                for (size_t i = 0u; i < brush->sideCount; i++)
                {
                    const auto& jSide = jSides[i];
                    if (!jSide.is_object())
                        throw WorldFileError("a brush side is not an object");
                    auto& side = brush->sides[i];
                    const auto& jPlane = WorldMember(jSide, "plane");
                    if (!jPlane.is_null())
                        side.plane = resolver.Resolve(jPlane, "a side's \"plane\"", 1u);
                    side.source.materialNum.Set(WorldNumber<std::uint16_t>(jSide, "materialNum"));
                    side.source.firstAdjacentSideOffset = WorldNumber<std::uint8_t>(jSide, "firstAdjacentSideOffset");
                    side.source.edgeCount = WorldNumber<std::uint8_t>(jSide, "edgeCount");
                }
            }

            const auto& jAdjacency = WorldMember(j, "baseAdjacentSide");
            if (!jAdjacency.is_null())
            {
                brush->adjacency = m_memory.Alloc<std::uint8_t>(brush->adjacencyByteCount ? brush->adjacencyByteCount : 1u);
                if (!WorldUnhex(jAdjacency, brush->adjacency, brush->adjacencyByteCount))
                    throw WorldFileError("\"baseAdjacentSide\" is not \"totalEdgeCount\" bytes of hex digits");
            }

            const auto& jRun = WorldMember(j, "planes");
            if (!jRun.is_null())
                brush->planes = resolver.Resolve(jRun, "a brush's \"planes\"", brush->sideCount);
            return brush;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        // The planes of each collmap this loader created, for the collmaps stored after it that refer to them.
        std::unordered_map<std::string, OwnPlanes> m_own_planes;
    };
} // namespace

namespace phys_collmap
{
    std::unique_ptr<AssetCreator<AssetPhysCollMap>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<PhysCollmapLoader>(memory, searchPath);
    }
} // namespace phys_collmap
