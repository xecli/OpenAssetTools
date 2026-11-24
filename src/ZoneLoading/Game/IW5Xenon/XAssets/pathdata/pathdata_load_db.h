#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <unordered_map>

namespace IW5Xenon
{
    class Loader_PathData final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_PathData(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::PathData>* Load(IW5::PathData** asset);

    private:
        IW5::PathData* LoadInline();
        void LoadNode(IW5::pathnode_t& node, const std::uint8_t* wire);
        void LoadTree(IW5::pathnode_tree_t& tree, const std::uint8_t* wire, std::size_t& remaining, std::size_t depth);
        void LoadTreeArray(IW5::pathnode_tree_t* trees, const std::uint8_t* wire, std::size_t count);
        void LoadU16Array(std::uint16_t*& destination, std::uint32_t selector, std::size_t count);
        void LoadPathVis(IW5::PathData& data, std::uint32_t selector);

        std::unordered_map<const std::uint8_t*, IW5::pathnode_tree_t*> m_tree_aliases;
    };
} // namespace IW5Xenon
