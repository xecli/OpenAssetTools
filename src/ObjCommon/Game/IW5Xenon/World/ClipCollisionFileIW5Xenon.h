#pragma once

#include <cstddef>

namespace IW5Xenon
{
    // The brush collision of a clipMap_t or of addon map entities: the ClipInfo records it holds ("infos", in the order
    // they are first reached) with their arrays. Every ClipInfo member is a count, written by name, or an array, which is
    // either the ClipInfo's own (its data: a blob, or for materials a JSON array) or {"pool": <index>}, a pointer into an
    // array written before (see WorldPointerPool). The pools of each array kind, in order: for every ClipInfo its own
    // array of that kind; for leaf brushes first every node's own leaf brushes, then the ClipInfo's own leafbrushes.
    // Planes start with the planes of a GfxWorld when the collision points into them ("worldPlanes"), and end with planes
    // that are no array's element ("ownPlanes"). A pointer to a single record that is in no array (a brush's own side
    // or edge) is -2 - <index into "ownSides"/"ownEdges">; -1 is a null pointer.
    inline constexpr size_t CLIPINFO_POINTER_WORDS[]{4u, 0x0Cu, 0x14u, 0x1Cu, 0x24u, 0x2Cu, 0x34u, 0x38u, 0x3Cu};
    inline constexpr size_t CLIP_BRUSH_SIDE_POINTER_WORDS[]{0u};
    inline constexpr size_t CLIP_BRUSH_POINTER_WORDS[]{4u, 8u};
    inline constexpr size_t CLIP_NODE_POINTER_WORDS[]{0u};
    inline constexpr size_t CLIP_PARTITION_POINTER_WORDS[]{8u};
    inline constexpr size_t CLIP_MODEL_POINTER_WORDS[]{28u};
    inline constexpr size_t CLIP_STATIC_MODEL_POINTER_WORDS[]{0u};
    inline constexpr size_t CLIP_STAGE_POINTER_WORDS[]{0u};
    inline constexpr size_t CLIP_DYN_ENTITY_POINTER_WORDS[]{0x20u, 0x28u, 0x2Cu, 0x34u};
    inline constexpr size_t CLIP_LEAF_BRUSH_NODE_LEAF_BRUSHES = 8u;
    inline constexpr size_t CLIP_HINGE_SIZE = 0x2Cu;
} // namespace IW5Xenon
