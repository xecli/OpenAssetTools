#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/menulist/menulist_load_db.h"
#include "Game/IW5Xenon/XAssets/surfacefx/surfacefx_load_db.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;

    class Input final : public ILoadingStream
    {
    public:
        explicit Input(std::vector<std::uint8_t> bytes)
            : bytes(std::move(bytes))
        {
        }

        size_t Load(void* destination, size_t count) override
        {
            if (count > bytes.size() - position)
                throw std::out_of_range("fixture exhausted");
            std::memcpy(destination, bytes.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> bytes;
        size_t position = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes)
            : zone("tables", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("tables", i, type);
                block->Alloc(i == XFILE_BLOCK_VIRTUAL ? 1024u * 1024u : 131072u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        Input input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Push32(std::vector<std::uint8_t>& b, const std::uint32_t v)
    {
        for (int shift = 24; shift >= 0; shift -= 8)
            b.push_back(static_cast<std::uint8_t>(v >> shift));
    }

    void PushString(std::vector<std::uint8_t>& b, const std::string_view s)
    {
        b.insert(b.end(), s.begin(), s.end());
        b.push_back(0u);
    }

    // selector-1 decodes to block 3 (VIRTUAL), offset.
    std::uint32_t VirtualSelector(const std::size_t blockOffset)
    {
        return 0x30000000u + static_cast<std::uint32_t>(blockOffset) + 1u;
    }

    template<typename T> T* Following()
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(FOLLOWING));
    }
} // namespace

TEST_CASE("IW5 Xenon MenuList registers its menu slots for a later list's alias", "[iw5][xbox][parser]")
{
    // Retail common_mp: a later menu list aliases a slot in an earlier list's
    // FOLLOWING menus array, so every slot must be registered.
    constexpr std::size_t PRIOR_SLOT = 0x1000u;
    std::vector<std::uint8_t> bytes;
    Push32(bytes, FOLLOWING);
    Push32(bytes, 1u);
    Push32(bytes, FOLLOWING);                   // first root (TEMP)
    PushString(bytes, "a");                     // VIRTUAL 0..1
    Push32(bytes, VirtualSelector(PRIOR_SLOT)); // menus array at 4
    Push32(bytes, FOLLOWING);
    Push32(bytes, 1u);
    Push32(bytes, FOLLOWING);           // second root
    PushString(bytes, "b");             // VIRTUAL 8..9
    Push32(bytes, VirtualSelector(4u)); // aliases the first list's slot

    Context context(bytes);
    IW5::menuDef_t menuStorage{};
    IW5::menuDef_t* priorMenu = &menuStorage;
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    context.stream->AddPointerLookup(&priorMenu, context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + PRIOR_SLOT);
    context.stream->PopBlock();

    Loader_MenuList loader(context.zone, *context.stream, context.load);
    auto* first = Following<IW5::MenuList>();
    REQUIRE(loader.Load(&first) != nullptr);
    auto* second = Following<IW5::MenuList>();
    REQUIRE(loader.Load(&second) != nullptr);
    REQUIRE(first->menus[0] == &menuStorage);
    REQUIRE(second->menus[0] == &menuStorage);
    REQUIRE(std::string(second->name) == "b");
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon SurfaceFxTable loads six 31-slot entries after an aligned table", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> bytes;
    Push32(bytes, FOLLOWING);
    Push32(bytes, FOLLOWING);                       // root (TEMP): name, table
    PushString(bytes, "s");                         // VIRTUAL 0..1, table aligned to 4
    bytes.resize(bytes.size() + 6u * 31u * 4u, 0u); // all effect slots null

    Context context(bytes);
    Loader_SurfaceFxTable loader(context.zone, *context.stream, context.load);
    auto* asset = Following<SurfaceFxTable>();
    auto* info = loader.Load(&asset);
    REQUIRE(info != nullptr);
    REQUIRE(std::string(asset->name) == "s");
    REQUIRE(asset->table != nullptr);
    REQUIRE(asset->table[5].surfaceEffect[30] == nullptr);
    REQUIRE(static_cast<FxEffectDef**>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(4u)))).Expect())
            == &asset->table[0].surfaceEffect[0]);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
}
