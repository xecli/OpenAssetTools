#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>

namespace xmodel
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetXModel>
    {
    public:
        // The model that first stored a bone array.
        struct Range
        {
            std::size_t bytes;
            std::size_t order;
            const char* name;
        };

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetXModel::Type>& asset) override;

    private:
        void IndexZone(const Zone& zone);
        void DumpConsoleFile(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::XModel>& asset);

        const Zone* m_indexed_zone = nullptr;
        std::unordered_map<const IW5Xenon::XModel*, std::size_t> m_order;
        std::map<std::uintptr_t, Range> m_bone_arrays[6];
    };
} // namespace xmodel
