#pragma once
#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    struct SurfaceCollisionTree
    {
        std::uint8_t source[40];
        std::uint32_t nodeCount, leafCount;
        std::uint8_t* nodes;
        std::uint8_t* leaves;
    };

    struct SurfaceRigidList
    {
        std::uint8_t source[12];
        SurfaceCollisionTree* tree;
    };

    struct XSurface
    {
        std::uint8_t source[128];
        std::uint16_t vertexCount, triangleCount;
        std::int16_t blendCounts[4];
        std::uint8_t flags, vertexStride;
        std::uint32_t rigidCount;
        std::uint8_t* blends;
        std::uint8_t* vertices;
        SurfaceRigidList* rigidLists;
        std::uint8_t* triangles;
    };

    struct XModelSurfs
    {
        const char* name;
        XSurface* surfaces;
        std::uint16_t count;
        std::uint8_t source[36];
    };
    enum class SurfaceBufferKind
    {
        Blend,
        Vertex,
        Triangle,
        TreeNode,
        TreeLeaf
    };

    struct SurfaceBufferExtent
    {
        size_t bytes;
        size_t stride;
        SurfaceBufferKind kind;
    };
} // namespace IW5Xenon
