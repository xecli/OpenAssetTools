#include "LoaderXAnimIW5Xenon.h"

#include "Game/IW5/XAnim/XAnimLoaderIW5.h"
#include "Game/IW5Xenon/ConsoleFile/ConsoleFileReaderIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimFileIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimPackedQuatIW5Xenon.h"
#include "Game/IW5Xenon/Zone/ScriptStringOrderIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "XAnim/CompiledXAnimLoader.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::xanim_quat;

namespace
{
    // The console part types: rotations 0 (none), 1 (about z), 2 (32 bit), 3 (48 bit), 4 (about z, constant),
    // 5 (32 bit, constant), 6 (48 bit, constant), then the four translation types of IW5 PC.
    enum ConsolePartType : unsigned
    {
        CONSOLE_NO_QUAT,
        CONSOLE_SIMPLE_QUAT,
        CONSOLE_QUAT32,
        CONSOLE_QUAT48,
        CONSOLE_SIMPLE_QUAT_NO_SIZE,
        CONSOLE_QUAT32_NO_SIZE,
        CONSOLE_QUAT48_NO_SIZE,
        CONSOLE_SMALL_TRANS,
        CONSOLE_TRANS,
        CONSOLE_TRANS_NO_SIZE,
        CONSOLE_NO_TRANS,
        CONSOLE_PART_TYPE_COUNT
    };

    Quat4 ToQuat4(const xanim::CommonXQuat& quat)
    {
        return {quat.value[0], quat.value[1], quat.value[2], quat.value[3]};
    }

    // A full rotation track takes the 32-bit form when every frame has a 32-bit word that decodes to it, and the
    // 48-bit form otherwise.
    bool FitsQuat32(const xanim::QuatTrack& track)
    {
        return std::ranges::all_of(track.m_frames,
                                   [](const xanim::CommonXQuat& frame)
                                   {
                                       return EncodeQuat32(ToQuat4(frame)).has_value();
                                   });
    }

    bool IsFullQuat(const xanim::QuatType type)
    {
        return type == xanim::QuatType::FULL_QUAT || type == xanim::QuatType::FULL_QUAT_NO_SIZE;
    }

    // Orders the bones like the console part types (the 32-bit tracks of a rotation type before the 48-bit ones)
    // and returns the number of 32-bit tracks and 32-bit constants.
    std::pair<unsigned, unsigned> OrderBoneTracksForConsole(xanim::CommonXAnimParts& parts)
    {
        const auto boneCount = parts.m_bone_tracks.size();
        std::vector<bool> uses48(boneCount);
        for (auto i = 0uz; i < boneCount; i++)
            uses48[i] = IsFullQuat(parts.m_bone_tracks[i].m_quat.m_type) && !FitsQuat32(parts.m_bone_tracks[i].m_quat);

        std::vector<size_t> order(boneCount);
        std::ranges::iota(order, 0uz);
        std::ranges::stable_sort(order,
                                 [&parts, &uses48](const size_t lhs, const size_t rhs)
                                 {
                                     const auto lhsType = std::to_underlying(parts.m_bone_tracks[lhs].m_quat.m_type);
                                     const auto rhsType = std::to_underlying(parts.m_bone_tracks[rhs].m_quat.m_type);
                                     if (lhsType != rhsType)
                                         return lhsType < rhsType;
                                     return !uses48[lhs] && uses48[rhs];
                                 });

        std::vector<xanim::BoneTrack> ordered;
        ordered.reserve(boneCount);
        auto quat32 = 0u;
        auto constant32 = 0u;
        for (const auto index : order)
        {
            const auto type = parts.m_bone_tracks[index].m_quat.m_type;
            if (!uses48[index] && type == xanim::QuatType::FULL_QUAT)
                quat32++;
            if (!uses48[index] && type == xanim::QuatType::FULL_QUAT_NO_SIZE)
                constant32++;
            ordered.emplace_back(std::move(parts.m_bone_tracks[index]));
        }
        parts.m_bone_tracks = std::move(ordered);
        return {quat32, constant32};
    }

    // Builds the console streams from the IW5 PC streams (the inverse of the conversion the dumper makes): the
    // rotation frames are packed, everything else (sizes, frame indices, translations) is stored as on IW5 PC.
    class ConsoleStreamBuilder
    {
    public:
        ConsoleStreamBuilder(const IW5::XAnimParts& pc, const unsigned quat32, const unsigned constant32)
            : m_pc(pc),
              m_quat32(quat32),
              m_constant32(constant32)
        {
        }

        std::optional<std::string> Build()
        {
            const auto byteIndices = m_pc.numframes < 256u;
            const auto simpleTracks = static_cast<unsigned>(m_pc.boneCount[IW5::PART_TYPE_HALF_QUAT]);
            const auto fullTracks = static_cast<unsigned>(m_pc.boneCount[IW5::PART_TYPE_FULL_QUAT]);

            for (auto track = 0u; track < simpleTracks + fullTracks; track++)
            {
                const auto size = PopShort();
                if (!size)
                    return "dataShort ends inside a rotation track";
                m_dataShort.push_back(static_cast<short>(*size));
                if (!byteIndices && !CopyShortIndices(*size))
                    return "dataShort ends inside rotation frame indices";

                const auto frames = static_cast<size_t>(*size) + 1u;
                for (auto frame = 0uz; frame < frames; frame++)
                {
                    if (track < simpleTracks)
                    {
                        Quat2 zw{};
                        if (!PopRandomShorts(zw.data(), zw.size()))
                            return "randomDataShort ends inside a rotation track";
                        m_randomDataShort.push_back(static_cast<short>(EncodeSimple(zw)));
                        continue;
                    }

                    Quat4 quat{};
                    if (!PopRandomShorts(quat.data(), quat.size()))
                        return "randomDataShort ends inside a rotation track";
                    if (track - simpleTracks < m_quat32)
                        m_randomDataInt.push_back(static_cast<int>(*EncodeQuat32(quat)));
                    else
                        PushWords(m_randomDataShort, Encode48(quat));
                }
            }

            for (auto track = 0u; track < m_pc.boneCount[IW5::PART_TYPE_HALF_QUAT_NO_SIZE]; track++)
            {
                Quat2 zw{};
                if (!PopShorts(zw.data(), zw.size()))
                    return "dataShort ends inside the constant rotations";
                m_dataShort.push_back(static_cast<short>(EncodeSimple(zw)));
            }

            std::vector<int> constantInts;
            for (auto track = 0u; track < m_pc.boneCount[IW5::PART_TYPE_FULL_QUAT_NO_SIZE]; track++)
            {
                Quat4 quat{};
                if (!PopShorts(quat.data(), quat.size()))
                    return "dataShort ends inside the constant rotations";
                if (track < m_constant32)
                    constantInts.push_back(static_cast<int>(*EncodeQuat32(quat)));
                else
                    PushWords(m_dataShort, Encode48(quat));
            }

            // The translations: the rest of every stream, after the 32-bit constants in dataInt.
            m_dataShort.insert(m_dataShort.end(), m_pc.dataShort + m_shortPos, m_pc.dataShort + m_pc.dataShortCount);
            m_randomDataShort.insert(m_randomDataShort.end(), m_pc.randomDataShort + m_randomShortPos, m_pc.randomDataShort + m_pc.randomDataShortCount);
            m_dataInt = std::move(constantInts);
            if (m_pc.dataInt)
                m_dataInt.insert(m_dataInt.end(), m_pc.dataInt, m_pc.dataInt + m_pc.dataIntCount);
            return std::nullopt;
        }

        void Store(XAnimParts& parts, MemoryManager& memory) const
        {
            parts.dataShortCount = static_cast<std::uint16_t>(m_dataShort.size());
            parts.dataShort = Copy(memory, m_dataShort);
            parts.dataIntCount = static_cast<std::uint16_t>(m_dataInt.size());
            parts.dataInt = Copy(memory, m_dataInt);
            parts.randomDataShortCount = static_cast<std::uint32_t>(m_randomDataShort.size());
            parts.randomDataShort = Copy(memory, m_randomDataShort);
            parts.randomDataIntCount = static_cast<std::uint16_t>(m_randomDataInt.size());
            parts.randomDataInt = Copy(memory, m_randomDataInt);
        }

        [[nodiscard]] unsigned InexactFrames() const
        {
            return m_inexact;
        }

        [[nodiscard]] bool Fits() const
        {
            return m_dataShort.size() <= 0xFFFFu && m_dataInt.size() <= 0xFFFFu && m_randomDataInt.size() <= 0xFFFFu;
        }

    private:
        template<typename T> static T* Copy(MemoryManager& memory, const std::vector<T>& values)
        {
            if (values.empty())
                return nullptr;
            auto* result = memory.Alloc<T>(values.size());
            std::memcpy(result, values.data(), values.size() * sizeof(T));
            return result;
        }

        static void PushWords(std::vector<short>& out, const Quat48& words)
        {
            for (const auto word : words)
                out.push_back(static_cast<short>(word));
        }

        std::uint16_t EncodeSimple(const Quat2& zw)
        {
            if (const auto word = EncodeSimpleQuat(zw))
                return *word;
            m_inexact++;
            return EncodeSimpleQuatNearest(zw);
        }

        Quat48 Encode48(const Quat4& quat)
        {
            if (const auto words = EncodeQuat48(quat))
                return *words;
            m_inexact++;
            return EncodeQuat48Nearest(quat);
        }

        std::optional<std::uint16_t> PopShort()
        {
            if (m_shortPos >= m_pc.dataShortCount)
                return std::nullopt;
            return static_cast<std::uint16_t>(m_pc.dataShort[m_shortPos++]);
        }

        bool PopShorts(std::int16_t* out, const size_t count)
        {
            if (m_shortPos + count > m_pc.dataShortCount)
                return false;
            std::memcpy(out, m_pc.dataShort + m_shortPos, count * sizeof(std::int16_t));
            m_shortPos += count;
            return true;
        }

        bool PopRandomShorts(std::int16_t* out, const size_t count)
        {
            if (m_randomShortPos + count > m_pc.randomDataShortCount)
                return false;
            std::memcpy(out, m_pc.randomDataShort + m_randomShortPos, count * sizeof(std::int16_t));
            m_randomShortPos += count;
            return true;
        }

        // 16-bit frame indices: inline in dataShort below 64 stored frames, otherwise in the index pool with
        // checkpoints left in dataShort.
        bool CopyShortIndices(const std::uint16_t size)
        {
            const auto count = size >= 64u ? ((static_cast<size_t>(size) - 1u) / 256u) + 2u : static_cast<size_t>(size) + 1u;
            if (m_shortPos + count > m_pc.dataShortCount)
                return false;
            m_dataShort.insert(m_dataShort.end(), m_pc.dataShort + m_shortPos, m_pc.dataShort + m_shortPos + count);
            m_shortPos += count;
            return true;
        }

        const IW5::XAnimParts& m_pc;
        unsigned m_quat32;
        unsigned m_constant32;
        size_t m_shortPos = 0u;
        size_t m_randomShortPos = 0u;
        unsigned m_inexact = 0u;
        std::vector<short> m_dataShort;
        std::vector<int> m_dataInt;
        std::vector<short> m_randomDataShort;
        std::vector<int> m_randomDataInt;
    };

    class XAnimLoader final : public AssetCreator<AssetXAnim>
    {
    public:
        XAnimLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : m_memory(memory),
              m_search_path(searchPath),
              m_script_strings(zone.m_script_strings)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            if (const auto consoleFile = m_search_path.Open(xanim_file::GetFileName(assetName)); consoleFile.IsOpen())
                return LoadConsoleFile(assetName, *consoleFile.m_stream, context);

            const auto file = m_search_path.Open(xanim::GetCompiledFileNameForAssetName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto maybeCommonParts = xanim::LoadCompiledXAnim(*file.m_stream);
            if (!maybeCommonParts.has_value())
            {
                con::error("Failed to load xanim \"{}\": {}", assetName, maybeCommonParts.error());
                return AssetCreationResult::Failure();
            }

            auto* parts = m_memory.Alloc<XAnimParts>();
            parts->name = m_memory.Dup(assetName.c_str());

            // The bone and note names go into the zone's table sorted by value.
            std::vector<std::optional<std::string>> names;
            for (const auto& track : (*maybeCommonParts)->m_bone_tracks)
                names.emplace_back(track.m_name);
            for (const auto& notify : (*maybeCommonParts)->m_notifies)
                names.emplace_back(notify.m_name);
            AddScriptStringsSortedByValue(m_script_strings, names);

            std::vector<scr_string_t> scriptStrings;
            if (const auto error = xanim::ConvertCommonXAnimIW5Xenon(*parts, **maybeCommonParts, m_memory, m_script_strings, scriptStrings))
            {
                con::error("Failed to load xanim \"{}\": {}", assetName, *error);
                return AssetCreationResult::Failure();
            }

            AssetRegistration<AssetXAnim> registration(assetName, parts);
            for (const auto scriptString : scriptStrings)
                registration.AddScriptString(scriptString);

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        // The console animation file (see XAnimFileIW5Xenon.h): the stored data, taken as it is.
        AssetCreationResult LoadConsoleFile(const std::string& assetName, std::istream& stream, AssetCreationContext& context) const
        {
            auto* parts = m_memory.Alloc<XAnimParts>();
            parts->name = m_memory.Dup(assetName.c_str());
            std::vector<scr_string_t> scriptStrings;
            try
            {
                ConsoleFileReader in(stream);
                ReadConsoleAnimation(in, *parts, scriptStrings);
                in.End();
            }
            catch (const ConsoleFileError& e)
            {
                con::error("Failed to load xanim \"{}\" from its console file: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            AssetRegistration<AssetXAnim> registration(assetName, parts);
            for (const auto scriptString : scriptStrings)
                registration.AddScriptString(scriptString);
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

        void ReadConsoleAnimation(ConsoleFileReader& in, XAnimParts& parts, std::vector<scr_string_t>& scriptStrings) const
        {
            in.Magic(xanim_file::MAGIC, xanim_file::VERSION);
            in.U32();
            parts.dataByteCount = in.Be16();
            parts.dataShortCount = in.Be16();
            parts.dataIntCount = in.Be16();
            parts.randomDataByteCount = in.Be16();
            parts.randomDataIntCount = in.Be16();
            parts.numframes = in.Be16();
            parts.flags = in.U8();
            in.Bytes(parts.boneCount, sizeof(parts.boneCount));
            parts.notifyCount = in.U8();
            parts.assetType = in.U8();
            parts.isDefault = in.U8();
            parts.randomDataShortCount = in.Be32();
            parts.indexCount = in.Be32();
            parts.framerate = in.BeFloat();
            parts.frequency = in.BeFloat();

            std::vector<std::optional<std::string>> names;
            const auto hasNames = in.U8() != 0u;
            if (hasNames)
            {
                for (auto i = 0u; i < parts.boneCount[XANIM_PART_TYPE_ALL]; i++)
                    names.emplace_back(in.String());
            }
            std::vector<float> times;
            const auto hasNotify = in.U8() != 0u;
            if (hasNotify)
            {
                for (auto i = 0u; i < parts.notifyCount; i++)
                {
                    names.emplace_back(in.String());
                    times.emplace_back(in.BeFloat());
                }
            }

            // The bone and note names go into the zone's table sorted by value.
            scriptStrings = AddScriptStringsSortedByValue(m_script_strings, names);
            auto next = scriptStrings.begin();
            if (hasNames)
            {
                parts.names = m_memory.Alloc<IW5::ScriptString>(std::max<size_t>(parts.boneCount[XANIM_PART_TYPE_ALL], 1u));
                for (auto i = 0u; i < parts.boneCount[XANIM_PART_TYPE_ALL]; i++)
                    parts.names[i] = static_cast<IW5::ScriptString>(*next++);
            }
            if (hasNotify)
            {
                parts.notify = m_memory.Alloc<IW5::XAnimNotifyInfo>(std::max<size_t>(parts.notifyCount, 1u));
                for (auto i = 0u; i < parts.notifyCount; i++)
                {
                    parts.notify[i].name = static_cast<IW5::ScriptString>(*next++);
                    parts.notify[i].time = times[i];
                }
            }

            parts.dataByte = ReadBytes(in, parts.dataByteCount);
            parts.dataShort = ReadBe16Array<short>(in, parts.dataShortCount);
            parts.dataInt = ReadBe32Array<int>(in, parts.dataIntCount);
            parts.randomDataShort = ReadBe16Array<short>(in, parts.randomDataShortCount);
            parts.randomDataByte = ReadBytes(in, parts.randomDataByteCount);
            parts.randomDataInt = ReadBe32Array<int>(in, parts.randomDataIntCount);
            if (parts.numframes < 256u)
                parts.indices._1 = ReadBytes(in, parts.indexCount);
            else
                parts.indices._2 = ReadBe16Array<std::uint16_t>(in, parts.indexCount);

            if (in.U8() != 0u)
                parts.deltaPart = ReadDeltaPart(in, parts.numframes >= 256u);
        }

        // The delta tracks keep their frame indices in a span at the end of the track structure.
        template<typename Track> Track* AllocTrack(const size_t count, const size_t indexWidth) const
        {
            const auto bytes = sizeof(Track) + (count - 1u) * indexWidth;
            auto* track = static_cast<Track*>(m_memory.AllocRaw(bytes));
            std::memset(track, 0, bytes);
            return track;
        }

        IW5::XAnimDeltaPart* ReadDeltaPart(ConsoleFileReader& in, const bool wide) const
        {
            auto* delta = m_memory.Alloc<IW5::XAnimDeltaPart>();
            const auto indexWidth = wide ? sizeof(std::uint16_t) : sizeof(std::uint8_t);

            if (in.U8() != 0u)
            {
                const auto size = in.Be16();
                const auto count = static_cast<size_t>(size) + 1u;
                auto* trans = AllocTrack<IW5::XAnimPartTrans>(count, indexWidth);
                trans->size = size;
                trans->smallTrans = in.U8();
                if (size == 0u)
                {
                    for (auto& value : trans->u.frame0.v)
                        value = in.BeFloat();
                }
                else
                {
                    auto& frames = trans->u.frames;
                    for (auto& value : frames.mins.v)
                        value = in.BeFloat();
                    for (auto& value : frames.size.v)
                        value = in.BeFloat();
                    ReadDeltaIndices(in, wide ? static_cast<void*>(frames.indices._2) : frames.indices._1, count, wide);
                    if (trans->smallTrans)
                        frames.frames._1 = reinterpret_cast<IW5::ByteVec*>(ReadBytes(in, count * 3u));
                    else
                        frames.frames._2 = reinterpret_cast<IW5::UShortVec*>(ReadBe16Array<std::uint16_t>(in, count * 3u));
                }
                delta->trans = trans;
            }

            if (in.U8() != 0u)
            {
                const auto size = in.Be16();
                const auto count = static_cast<size_t>(size) + 1u;
                auto* quat2 = AllocTrack<IW5::XAnimDeltaPartQuat2>(count, indexWidth);
                quat2->size = size;
                if (size == 0u)
                {
                    for (auto& value : quat2->u.frame0.value)
                        value = static_cast<std::int16_t>(in.Be16());
                }
                else
                {
                    ReadDeltaIndices(in, wide ? static_cast<void*>(quat2->u.frames.indices._2) : quat2->u.frames.indices._1, count, wide);
                    quat2->u.frames.frames = reinterpret_cast<IW5::XQuat2*>(ReadBe16Array<std::int16_t>(in, count * 2u));
                }
                delta->quat2 = quat2;
            }

            if (in.U8() != 0u)
            {
                const auto size = in.Be16();
                const auto count = static_cast<size_t>(size) + 1u;
                auto* quat = AllocTrack<IW5::XAnimDeltaPartQuat>(count, indexWidth);
                quat->size = size;
                if (size == 0u)
                {
                    for (auto& value : quat->u.frame0.value)
                        value = static_cast<std::int16_t>(in.Be16());
                }
                else
                {
                    ReadDeltaIndices(in, wide ? static_cast<void*>(quat->u.frames.indices._2) : quat->u.frames.indices._1, count, wide);
                    quat->u.frames.frames = reinterpret_cast<IW5::XQuat*>(ReadBe16Array<std::int16_t>(in, count * 4u));
                }
                delta->quat = quat;
            }
            return delta;
        }

        static void ReadDeltaIndices(ConsoleFileReader& in, void* indices, const size_t count, const bool wide)
        {
            if (!wide)
            {
                in.Bytes(indices, count);
                return;
            }
            auto* values = static_cast<std::uint16_t*>(indices);
            for (auto i = 0uz; i < count; i++)
                values[i] = in.Be16();
        }

        unsigned char* ReadBytes(ConsoleFileReader& in, const size_t count) const
        {
            if (in.U8() == 0u)
                return nullptr;
            auto* values = m_memory.Alloc<unsigned char>(std::max<size_t>(count, 1u));
            in.Bytes(values, count);
            return values;
        }

        template<typename T> T* ReadBe16Array(ConsoleFileReader& in, const size_t count) const
        {
            if (in.U8() == 0u)
                return nullptr;
            auto* values = m_memory.Alloc<T>(std::max<size_t>(count, 1u));
            for (auto i = 0uz; i < count; i++)
                values[i] = static_cast<T>(in.Be16());
            return values;
        }

        template<typename T> T* ReadBe32Array(ConsoleFileReader& in, const size_t count) const
        {
            if (in.U8() == 0u)
                return nullptr;
            auto* values = m_memory.Alloc<T>(std::max<size_t>(count, 1u));
            for (auto i = 0uz; i < count; i++)
                values[i] = static_cast<T>(in.Be32());
            return values;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        ZoneScriptStrings& m_script_strings;
    };
} // namespace

namespace xanim
{
    std::unique_ptr<AssetCreator<AssetXAnim>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<XAnimLoader>(memory, searchPath, zone);
    }

    std::optional<std::string> ConvertCommonXAnimIW5Xenon(
        XAnimParts& parts, CommonXAnimParts& commonParts, MemoryManager& memory, ZoneScriptStrings& scriptStrings, std::vector<scr_string_t>& usedScriptStrings)
    {
        const auto [quat32, constant32] = OrderBoneTracksForConsole(commonParts);

        IW5::XAnimParts pc{};
        if (auto result = ConvertCommonXAnimIW5(pc, commonParts, memory, scriptStrings, usedScriptStrings); !result.has_value())
            return std::move(result).error();

        ConsoleStreamBuilder builder(pc, quat32, constant32);
        if (auto error = builder.Build())
            return error;
        if (!builder.Fits())
            return "the packed data does not fit the console counts";
        if (builder.InexactFrames() > 0u)
            con::warn(
                "XAnim \"{}\": {} rotation frames have no packed form that decodes to them exactly", parts.name ? parts.name : "", builder.InexactFrames());

        const auto* counts = pc.boneCount;
        parts.flags = pc.flags;
        auto* consoleCounts = parts.boneCount;
        consoleCounts[CONSOLE_NO_QUAT] = counts[IW5::PART_TYPE_NO_QUAT];
        consoleCounts[CONSOLE_SIMPLE_QUAT] = counts[IW5::PART_TYPE_HALF_QUAT];
        consoleCounts[CONSOLE_QUAT32] = static_cast<std::uint8_t>(quat32);
        consoleCounts[CONSOLE_QUAT48] = static_cast<std::uint8_t>(counts[IW5::PART_TYPE_FULL_QUAT] - quat32);
        consoleCounts[CONSOLE_SIMPLE_QUAT_NO_SIZE] = counts[IW5::PART_TYPE_HALF_QUAT_NO_SIZE];
        consoleCounts[CONSOLE_QUAT32_NO_SIZE] = static_cast<std::uint8_t>(constant32);
        consoleCounts[CONSOLE_QUAT48_NO_SIZE] = static_cast<std::uint8_t>(counts[IW5::PART_TYPE_FULL_QUAT_NO_SIZE] - constant32);
        consoleCounts[CONSOLE_SMALL_TRANS] = counts[IW5::PART_TYPE_SMALL_TRANS];
        consoleCounts[CONSOLE_TRANS] = counts[IW5::PART_TYPE_TRANS];
        consoleCounts[CONSOLE_TRANS_NO_SIZE] = counts[IW5::PART_TYPE_TRANS_NO_SIZE];
        consoleCounts[CONSOLE_NO_TRANS] = counts[IW5::PART_TYPE_NO_TRANS];
        static_assert(CONSOLE_PART_TYPE_COUNT == XANIM_PART_TYPE_ALL);
        parts.boneCount[XANIM_PART_TYPE_ALL] = counts[IW5::PART_TYPE_ALL];

        parts.dataByteCount = pc.dataByteCount;
        parts.randomDataByteCount = pc.randomDataByteCount;
        parts.numframes = pc.numframes;
        parts.notifyCount = pc.notifyCount;
        parts.assetType = pc.assetType;
        parts.isDefault = pc.isDefault ? 1u : 0u;
        parts.indexCount = pc.indexCount;
        parts.framerate = pc.framerate;
        parts.frequency = pc.frequency;
        parts.names = pc.names;
        parts.dataByte = pc.dataByte;
        parts.randomDataByte = pc.randomDataByte;
        parts.indices = pc.indices;
        parts.notify = pc.notify;
        parts.deltaPart = pc.deltaPart;
        builder.Store(parts, memory);
        return std::nullopt;
    }
} // namespace xanim
