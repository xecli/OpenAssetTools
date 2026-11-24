#pragma once

#include "Game/IW5Xenon/FileLanguageContextIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace IW5Xenon
{
    // Per-zone state that only exists while a Xbox 360 zone is being loaded.
    // The hand-written loaders use it to validate aliases of runtime buffers against the extents that
    // were registered when the owning asset was loaded, and to keep the original file language flags
    // of the fastfile image header (the game resets its own count after loading).
    class LoadContext
    {
    public:
        std::optional<FileLanguageContext> m_file_language_context;

        // The fastfile's streamed-image table (language-major blocks of
        // m_image_stream_count StreamFileName records) and its 8 trailing bytes.
        // Streamed images take 4 records per language, in load order.
        std::vector<std::uint8_t> m_image_stream_table;
        std::uint32_t m_image_stream_count = 0u;
        unsigned m_image_stream_languages = 0u;
        std::array<std::uint8_t, 8> m_image_stream_tail{};
        std::size_t m_image_stream_next = 0u;

        std::unordered_map<const SoundAlias*, size_t> m_sound_alias_extents;
        std::unordered_map<const SoundFile*, unsigned> m_sound_file_counts;
        std::unordered_set<const SpeakerMap*> m_speaker_maps;

        std::unordered_map<const PhysicsPlane*, size_t> m_physics_plane_extents;
        std::map<std::uintptr_t, size_t> m_gfx_world_index_extents;

        std::map<std::uintptr_t, ModelBufferExtent> m_model_buffer_extents;
        std::map<std::uintptr_t, SurfaceBufferExtent> m_surface_buffer_extents;
        std::unordered_map<const SurfaceRigidList*, size_t> m_surface_rigid_extents;
        std::unordered_set<const SurfaceCollisionTree*> m_surface_trees;
    };
} // namespace IW5Xenon
