#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t TECHNIQUESET_WIRE_SIZE = 0xA0u;
    constexpr size_t TECHNIQUE_WIRE_SIZE = 8u;
    constexpr size_t MATERIALPASS_WIRE_SIZE = 108u;
    constexpr size_t SHADERARGUMENT_WIRE_SIZE = 8u;
    constexpr size_t VERTEXDECL_WIRE_SIZE = 88u;
} // namespace

void ContentWriter::WriteAssetPtr_TechniqueSet(TechniqueSet* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<TechniqueSet*>(ResolveZoneAsset(ptr, ASSET_TYPE_TECHNIQUE_SET, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_TechniqueSet(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// TechniqueSet — name + 37 technique pointers
// ============================================================

void ContentWriter::WriteAsset_TechniqueSet(TechniqueSet* asset)
{
    const auto fill = m_stream->WriteWithFill(TECHNIQUESET_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, TECHNIQUESET_WIRE_SIZE);
    d[4] = asset->worldVertFormat;

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    // remappedTechniqueSet at offset 8
    WriteAssetPtr_TechniqueSet(asset->remappedTechniqueSet, fill.Offset().AtOffset(8));

    // 37 technique pointers starting at offset 12
    for (int t = 0; t < 37; ++t)
    {
        auto* tech = asset->techniques[t];
        if (!tech)
            continue;
        if (m_stream->ReusableShouldWrite(tech, fill.Offset().AtOffset(12 + t * 4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(tech);
            m_stream->MarkFollowing(fill.Offset().AtOffset(12 + t * 4));

            const auto techFill = m_stream->WriteWithFill(TECHNIQUE_WIRE_SIZE);
            auto* td = static_cast<uint8_t*>(techFill.Offset().Offset());
            std::memset(td, 0, TECHNIQUE_WIRE_SIZE);
            WriteBE16(td, 4, tech->flags);
            WriteBE16(td, 6, tech->passCount);

            if (tech->passArray && tech->passCount > 0)
            {
                m_stream->Align(4);
                const auto passFill = m_stream->WriteWithFill(static_cast<size_t>(tech->passCount) * MATERIALPASS_WIRE_SIZE);
                auto* passBase = static_cast<uint8_t*>(passFill.Offset().Offset());
                std::memset(passBase, 0, static_cast<size_t>(tech->passCount) * MATERIALPASS_WIRE_SIZE);
                for (uint16_t p = 0; p < tech->passCount; ++p)
                {
                    const auto& pass = tech->passArray[p];
                    auto* pd = passBase + p * MATERIALPASS_WIRE_SIZE;
                    pd[96] = pass.perPrimArgCount;
                    pd[97] = pass.perObjArgCount;
                    pd[98] = pass.stableArgCount;
                    pd[99] = pass.customSamplerFlags;
                    pd[100] = pass.precompiledIndex;
                    std::memcpy(pd + 101, pass.opaque65To67, 3);
                }
                for (uint16_t p = 0; p < tech->passCount; ++p)
                {
                    const auto& pass = tech->passArray[p];
                    const auto pOffset = passFill.Offset().AtOffset(p * MATERIALPASS_WIRE_SIZE);

                    if (pass.vertexDecl)
                    {
                        if (m_stream->ReusableShouldWrite(pass.vertexDecl, pOffset.AtOffset(0)))
                        {
                            m_stream->Align(4);
                            m_stream->ReusableAddOffset(pass.vertexDecl);
                            CallbackAllocVertexDeclaration(*pass.vertexDecl);
                            m_stream->MarkFollowing(pOffset.AtOffset(0));
                            m_stream->Write<uint8_t>(reinterpret_cast<uint8_t*>(pass.vertexDecl), VERTEXDECL_WIRE_SIZE);
                        }
                    }

                    for (int vs = 0; vs < 21; ++vs)
                        WriteInlineVertexShader(pass.vertexShader[vs], pOffset.AtOffset(4 + vs * 4));
                    WriteInlineVertexShader(pass.vertexShaderMain, pOffset.AtOffset(88));
                    WriteAssetPtr_PixelShader(pass.pixelShader, pOffset.AtOffset(92));

                    const auto totalArgs = pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount;
                    if (pass.args && totalArgs > 0)
                    {
                        m_stream->Align(4);
                        m_stream->MarkFollowing(pOffset.AtOffset(104));
                        const auto argsFill = m_stream->WriteWithFill(totalArgs * SHADERARGUMENT_WIRE_SIZE);
                        auto* argsBase = static_cast<uint8_t*>(argsFill.Offset().Offset());
                        std::memset(argsBase, 0, totalArgs * SHADERARGUMENT_WIRE_SIZE);
                        for (uint8_t a = 0; a < totalArgs; ++a)
                        {
                            const auto& arg = pass.args[a];
                            auto* ad = argsBase + a * SHADERARGUMENT_WIRE_SIZE;
                            WriteBE16(ad, 0, arg.type);
                            WriteBE16(ad, 2, arg.dest);
                            if (arg.type == 4u || arg.type == 6u)
                            {
                                WriteBE16(ad, 4, arg.u.codeConst.index);
                                ad[6] = arg.u.codeConst.firstRow;
                                ad[7] = arg.u.codeConst.rowCount;
                            }
                            else if (arg.type != 1u && arg.type != 8u)
                                WriteBE32(ad, 4, arg.u.nameHash);
                        }
                        for (uint8_t a = 0; a < totalArgs; ++a)
                        {
                            const auto& arg = pass.args[a];
                            if ((arg.type == 1u || arg.type == 8u) && arg.u.literalConst
                                && m_stream->ReusableShouldWrite(reinterpret_cast<const LiteralConstant*>(arg.u.literalConst),
                                                                 argsFill.Offset().AtOffset(a * SHADERARGUMENT_WIRE_SIZE + 4)))
                            {
                                m_stream->Align(4);
                                m_stream->ReusableAddOffset(reinterpret_cast<const LiteralConstant*>(arg.u.literalConst));
                                m_stream->MarkFollowing(argsFill.Offset().AtOffset(a * SHADERARGUMENT_WIRE_SIZE + 4));
                                const auto lfill = m_stream->WriteWithFill(16u);
                                auto* ld = static_cast<uint8_t*>(lfill.Offset().Offset());
                                for (int f = 0; f < 4; ++f)
                                    WriteBEFloat(ld, f * 4, (*arg.u.literalConst)[f]);
                            }
                        }
                    }
                }
            }

            varXString = &tech->name;
            varXStringWritten = techFill.Offset();
            WriteXString(false);
        }
    }
    m_stream->PopBlock();
}
