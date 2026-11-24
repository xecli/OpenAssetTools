#include "XAnimDumperIW5Xenon.h"

#include "Game/IW5/XAnim/XAnimDumperIW5.h"
#include "Game/IW5Xenon/ConsoleFile/ConsoleFileWriterIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimFileIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "XAnimFlatDataIW5Xenon.h"

#include <cstddef>
#include <cstdint>

using namespace IW5Xenon;

namespace
{
    template<typename T> void WriteBe16Array(ConsoleFileWriter& out, const T* values, const std::size_t count)
    {
        out.U8(values ? 1u : 0u);
        if (values)
        {
            for (auto i = 0uz; i < count; i++)
                out.Be16(static_cast<std::uint16_t>(values[i]));
        }
    }

    template<typename T> void WriteBe32Array(ConsoleFileWriter& out, const T* values, const std::size_t count)
    {
        out.U8(values ? 1u : 0u);
        if (values)
        {
            for (auto i = 0uz; i < count; i++)
                out.Be32(static_cast<std::uint32_t>(values[i]));
        }
    }

    void WriteByteArray(ConsoleFileWriter& out, const unsigned char* values, const std::size_t count)
    {
        out.U8(values ? 1u : 0u);
        if (values)
            out.Bytes(values, count);
    }

    // The frame indices of a delta track: bytes below 256 frames, 16-bit values above.
    void WriteDeltaIndices(ConsoleFileWriter& out, const void* indices, const std::size_t count, const bool wide)
    {
        if (wide)
        {
            for (auto i = 0uz; i < count; i++)
                out.Be16(static_cast<const std::uint16_t*>(indices)[i]);
        }
        else
            out.Bytes(indices, count);
    }

    void WriteDeltaPart(ConsoleFileWriter& out, const IW5::XAnimDeltaPart& delta, const bool wide)
    {
        out.U8(delta.trans ? 1u : 0u);
        if (const auto* trans = delta.trans)
        {
            out.Be16(trans->size);
            out.U8(trans->smallTrans);
            if (trans->size == 0u)
            {
                for (const auto value : trans->u.frame0.v)
                    out.BeFloat(value);
            }
            else
            {
                const auto count = static_cast<std::size_t>(trans->size) + 1u;
                const auto& frames = trans->u.frames;
                for (const auto value : frames.mins.v)
                    out.BeFloat(value);
                for (const auto value : frames.size.v)
                    out.BeFloat(value);
                WriteDeltaIndices(out, wide ? static_cast<const void*>(frames.indices._2) : frames.indices._1, count, wide);
                if (trans->smallTrans)
                    WriteByteArray(out, reinterpret_cast<const unsigned char*>(frames.frames._1), count * 3u);
                else
                    WriteBe16Array(out, reinterpret_cast<const std::uint16_t*>(frames.frames._2), count * 3u);
            }
        }

        out.U8(delta.quat2 ? 1u : 0u);
        if (const auto* quat2 = delta.quat2)
        {
            out.Be16(quat2->size);
            if (quat2->size == 0u)
            {
                for (const auto value : quat2->u.frame0.value)
                    out.Be16(static_cast<std::uint16_t>(value));
            }
            else
            {
                const auto count = static_cast<std::size_t>(quat2->size) + 1u;
                WriteDeltaIndices(out, wide ? static_cast<const void*>(quat2->u.frames.indices._2) : quat2->u.frames.indices._1, count, wide);
                WriteBe16Array(out, reinterpret_cast<const std::int16_t*>(quat2->u.frames.frames), count * 2u);
            }
        }

        out.U8(delta.quat ? 1u : 0u);
        if (const auto* quat = delta.quat)
        {
            out.Be16(quat->size);
            if (quat->size == 0u)
            {
                for (const auto value : quat->u.frame0.value)
                    out.Be16(static_cast<std::uint16_t>(value));
            }
            else
            {
                const auto count = static_cast<std::size_t>(quat->size) + 1u;
                WriteDeltaIndices(out, wide ? static_cast<const void*>(quat->u.frames.indices._2) : quat->u.frames.indices._1, count, wide);
                WriteBe16Array(out, reinterpret_cast<const std::int16_t*>(quat->u.frames.frames), count * 4u);
            }
        }
    }

    // The console animation file (see XAnimFileIW5Xenon.h): the stored data, so the animation links again exactly.
    void DumpConsoleFile(AssetDumpingContext& context, const XAssetInfo<XAnimParts>& asset)
    {
        const auto file = context.OpenAssetFile(xanim_file::GetFileName(asset.m_name));
        if (!file)
            return;

        const auto& parts = *asset.Asset();
        const auto& scriptStrings = asset.m_zone->m_script_strings;
        const auto scriptString = [&scriptStrings](const IW5::ScriptString value) -> const char*
        {
            return value < scriptStrings.Count() ? scriptStrings.CValue(value) : nullptr;
        };

        ConsoleFileWriter out(*file);
        out.Bytes(xanim_file::MAGIC, sizeof(xanim_file::MAGIC));
        out.U32(xanim_file::VERSION);

        out.U32(0u);
        out.Be16(parts.dataByteCount);
        out.Be16(parts.dataShortCount);
        out.Be16(parts.dataIntCount);
        out.Be16(parts.randomDataByteCount);
        out.Be16(parts.randomDataIntCount);
        out.Be16(parts.numframes);
        out.U8(parts.flags);
        out.Bytes(parts.boneCount, sizeof(parts.boneCount));
        out.U8(parts.notifyCount);
        out.U8(parts.assetType);
        out.U8(parts.isDefault);
        out.Be32(parts.randomDataShortCount);
        out.Be32(parts.indexCount);
        out.BeFloat(parts.framerate);
        out.BeFloat(parts.frequency);

        out.U8(parts.names ? 1u : 0u);
        if (parts.names)
        {
            for (auto i = 0u; i < parts.boneCount[XANIM_PART_TYPE_ALL]; i++)
                out.String(scriptString(parts.names[i]));
        }
        out.U8(parts.notify ? 1u : 0u);
        if (parts.notify)
        {
            for (auto i = 0u; i < parts.notifyCount; i++)
            {
                out.String(scriptString(parts.notify[i].name));
                out.BeFloat(parts.notify[i].time);
            }
        }

        WriteByteArray(out, parts.dataByte, parts.dataByteCount);
        WriteBe16Array(out, parts.dataShort, parts.dataShortCount);
        WriteBe32Array(out, parts.dataInt, parts.dataIntCount);
        WriteBe16Array(out, parts.randomDataShort, parts.randomDataShortCount);
        WriteByteArray(out, parts.randomDataByte, parts.randomDataByteCount);
        WriteBe32Array(out, parts.randomDataInt, parts.randomDataIntCount);
        if (parts.numframes < 256u)
            WriteByteArray(out, parts.indices._1, parts.indexCount);
        else
            WriteBe16Array(out, parts.indices._2, parts.indexCount);

        out.U8(parts.deltaPart ? 1u : 0u);
        if (parts.deltaPart)
            WriteDeltaPart(out, *parts.deltaPart, parts.numframes >= 256u);
    }
} // namespace

namespace xanim
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetXAnim::Type>& asset)
    {
        DumpConsoleFile(context, asset);

        XAnimPcFlatData data;
        IW5::XAnimParts pcParts;
        if (const auto error = ConvertXAnimFlatData(*asset.Asset(), data, pcParts))
        {
            con::error("XAnim \"{}\": {}", asset.m_name, *error);
            return;
        }

        DumperIW5::DumpXAnim(context, asset.m_name, pcParts, *asset.m_zone);
    }
} // namespace xanim
