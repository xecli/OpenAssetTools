#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAsset_PathData(IW5::PathData* asset)
{
    constexpr size_t ROOT_WIRE = 44u;
    constexpr size_t NODE_WIRE = 136u;
    constexpr size_t LINK_WIRE = 12u;
    constexpr size_t BASENODE_WIRE = 16u;
    constexpr size_t TREE_WIRE = 16u;

    const AssetZoneScope zoneScope(*this, asset);
    const auto fill = m_stream->WriteWithFill(ROOT_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, ROOT_WIRE);
    WriteBE32(d, 4, asset->nodeCount);
    WriteBE32(d, 16, asset->chainNodeCount);
    WriteBE32S(d, 28, asset->visBytes);
    WriteBE32S(d, 36, asset->nodeTreeCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    // A map without nodes keeps its node arrays, empty, as the game's linker writes them.
    if (asset->nodes)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(8));
        const auto nodesFill = m_stream->WriteWithFill(static_cast<size_t>(asset->nodeCount) * NODE_WIRE);
        auto* nd = static_cast<uint8_t*>(nodesFill.Offset().Offset());
        for (uint32_t i = 0; i < asset->nodeCount; ++i)
        {
            const size_t off = i * NODE_WIRE;
            const auto& c = asset->nodes[i].constant;
            std::memset(nd + off, 0, NODE_WIRE);
            WriteBE32(nd + off, 0, static_cast<uint32_t>(c.type));
            WriteBE16(nd + off, 4, c.spawnflags);
            WriteBE16(nd + off, 6, ZoneScriptString(c.targetname));
            WriteBE16(nd + off, 8, ZoneScriptString(c.script_linkName));
            WriteBE16(nd + off, 10, ZoneScriptString(c.script_noteworthy));
            WriteBE16(nd + off, 12, ZoneScriptString(c.target));
            WriteBE16(nd + off, 14, ZoneScriptString(c.animscript));
            WriteBE32S(nd + off, 16, c.animscriptfunc);
            for (int j = 0; j < 3; ++j)
                WriteBEFloat(nd + off, 20 + j * 4, c.vOrigin[j]);
            WriteBEFloat(nd + off, 32, c.fAngle);
            WriteBEFloat(nd + off, 36, c.forward[0]);
            WriteBEFloat(nd + off, 40, c.forward[1]);
            WriteBEFloat(nd + off, 44, c.minUseDistSq);
            WriteBE32S(nd + off, 48, static_cast<int32_t>(c.error));
            WriteBE16(nd + off, 52, static_cast<uint16_t>(c.wOverlapNode[0]));
            WriteBE16(nd + off, 54, static_cast<uint16_t>(c.wOverlapNode[1]));
            WriteBE16(nd + off, 56, c.totalLinkCount);
        }
        for (uint32_t i = 0; i < asset->nodeCount; ++i)
        {
            const auto& c = asset->nodes[i].constant;
            if (c.Links && c.totalLinkCount > 0)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(nodesFill.Offset().AtOffset(i * NODE_WIRE + 60));
                const auto lfill = m_stream->WriteWithFill(static_cast<size_t>(c.totalLinkCount) * LINK_WIRE);
                auto* ld = static_cast<uint8_t*>(lfill.Offset().Offset());
                for (uint16_t j = 0; j < c.totalLinkCount; ++j)
                {
                    const size_t lo = j * LINK_WIRE;
                    const auto& link = c.Links[j];
                    WriteBEFloat(ld + lo, 0, link.fDist);
                    WriteBE16(ld + lo, 4, link.nodeNum);
                    ld[lo + 6] = link.disconnectCount;
                    ld[lo + 7] = link.negotiationLink;
                    ld[lo + 8] = link.flags;
                    ld[lo + 9] = link.ubBadPlaceCount[0];
                    ld[lo + 10] = link.ubBadPlaceCount[1];
                    ld[lo + 11] = link.ubBadPlaceCount[2];
                }
            }
        }
    }

    m_stream->PushBlock(XFILE_BLOCK_RUNTIME);
    if (asset->basenodes)
    {
        m_stream->Align(16);
        m_stream->MarkFollowing(fill.Offset().AtOffset(12));
        // RUNTIME block: no file bytes exist for it (the loader zero-fills); only advance.
        m_stream->IncBlockPos(static_cast<size_t>(asset->nodeCount) * BASENODE_WIRE);
    }
    m_stream->PopBlock();

    if (asset->chainNodeForNode && asset->nodeCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(20));
        const auto cfill = m_stream->WriteWithFill(static_cast<size_t>(asset->nodeCount) * 2u);
        auto* cd = static_cast<uint8_t*>(cfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->nodeCount; ++i)
            WriteBE16(cd, i * 2, asset->chainNodeForNode[i]);
    }

    if (asset->nodeForChainNode && asset->nodeCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(24));
        const auto cfill = m_stream->WriteWithFill(static_cast<size_t>(asset->nodeCount) * 2u);
        auto* cd = static_cast<uint8_t*>(cfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->nodeCount; ++i)
            WriteBE16(cd, i * 2, asset->nodeForChainNode[i]);
    }

    if (asset->pathVis && asset->visBytes > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(32));
        m_stream->Write<uint8_t>(asset->pathVis, static_cast<size_t>(asset->visBytes));
    }

    if (asset->nodeTree && asset->nodeTreeCount > 0)
    {
        const auto treeCount = static_cast<size_t>(asset->nodeTreeCount);
        m_stream->Align(4);
        // A child record may be an element of the root array: it is aliased there.
        m_stream->ReusableAddOffset(asset->nodeTree, TREE_WIRE, treeCount);
        m_stream->MarkFollowing(fill.Offset().AtOffset(40));
        const auto tfill = m_stream->WriteWithFill(treeCount * TREE_WIRE);
        auto* td = static_cast<uint8_t*>(tfill.Offset().Offset());
        for (size_t i = 0; i < treeCount; ++i)
        {
            const size_t to = i * TREE_WIRE;
            const auto& tree = asset->nodeTree[i];
            WriteBE32S(td + to, 0, tree.axis);
            WriteBEFloat(td + to, 4, tree.dist);
            if (tree.axis >= 0)
            {
                WriteBE32(td + to, 8, 0u);
                WriteBE32(td + to, 12, 0u);
            }
            else
            {
                WriteBE32S(td + to, 8, tree.u.s.nodeCount);
                WriteBE32(td + to, 12, 0u);
            }
        }
        const auto writeTreeChildren = [this](auto& self, const IW5::pathnode_tree_t& tree, ZoneOutputOffset treeOffset) -> void
        {
            constexpr size_t TW = 16u;
            if (tree.axis >= 0)
            {
                for (int j = 0; j < 2; ++j)
                {
                    if (!tree.u.child[j] || !m_stream->ReusableShouldWrite(tree.u.child[j], treeOffset.AtOffset(8 + j * 4)))
                        continue;
                    m_stream->Align(4);
                    m_stream->ReusableAddOffset(tree.u.child[j]);
                    m_stream->MarkFollowing(treeOffset.AtOffset(8 + j * 4));
                    const auto cfill = m_stream->WriteWithFill(TW);
                    auto* cd = static_cast<uint8_t*>(cfill.Offset().Offset());
                    const auto& child = *tree.u.child[j];
                    WriteBE32S(cd, 0, child.axis);
                    WriteBEFloat(cd, 4, child.dist);
                    if (child.axis >= 0)
                    {
                        WriteBE32(cd, 8, 0u);
                        WriteBE32(cd, 12, 0u);
                    }
                    else
                    {
                        WriteBE32S(cd, 8, child.u.s.nodeCount);
                        WriteBE32(cd, 12, 0u);
                    }
                    self(self, child, cfill.Offset());
                }
            }
            else
            {
                if (tree.u.s.nodes && tree.u.s.nodeCount > 0)
                {
                    m_stream->Align(2);
                    m_stream->MarkFollowing(treeOffset.AtOffset(12));
                    const auto nfill = m_stream->WriteWithFill(static_cast<size_t>(tree.u.s.nodeCount) * 2u);
                    auto* nd = static_cast<uint8_t*>(nfill.Offset().Offset());
                    for (int k = 0; k < tree.u.s.nodeCount; ++k)
                        WriteBE16(nd, k * 2, tree.u.s.nodes[k]);
                }
            }
        };
        for (size_t i = 0; i < treeCount; ++i)
            writeTreeChildren(writeTreeChildren, asset->nodeTree[i], tfill.Offset().AtOffset(i * TREE_WIRE));
    }

    m_stream->PopBlock();
}
