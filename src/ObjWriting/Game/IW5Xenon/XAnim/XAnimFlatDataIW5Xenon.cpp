#include "XAnimFlatDataIW5Xenon.h"

#include "Game/IW5Xenon/XAnim/XAnimPackedQuatIW5Xenon.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    // The Xbox 360 flat animation data (xanim_calc.cpp of the console build) has seven rotation part types where
    // IW5 PC has five, and stores the quaternions packed:
    //   0 no rotation
    //   1 rotation about z, one 16-bit word per frame in randomDataShort
    //   2 full rotation, one 32-bit word per frame in randomDataInt
    //   3 full rotation, three 16-bit words (48 bits) per frame in randomDataShort
    //   4 rotation about z, constant: one 16-bit word in dataShort
    //   5 full rotation, constant: one 32-bit word in dataInt
    //   6 full rotation, constant: three 16-bit words in dataShort
    // followed by the four translation types of IW5 PC. Everything else (sizes, frame indices, translations) is
    // stored as on IW5 PC (the packed forms are described in XAnimPackedQuatIW5Xenon.h). This converts the console data into the IW5 PC layout (half
    // quaternions for 1 and 4, full quaternions for 2, 3, 5 and 6) so the IW5 animation dumper can write it.
    constexpr auto CONSOLE_PART_TYPES = 11u;

    using namespace xanim_quat;

    class FlatDataConverter
    {
    public:
        explicit FlatDataConverter(const XAnimParts& parts)
            : m_parts(parts)
        {
        }

        // Fills the IW5 PC streams; returns an error message when the console streams end early.
        std::optional<std::string> Convert()
        {
            const auto* counts = m_parts.boneCount;
            const auto byteIndices = m_parts.numframes < 256u;

            // dataInt: the type 5 constants come first (they are read before any translation).
            const auto constantInts = counts[5];
            if (constantInts > m_parts.dataIntCount)
                return "dataInt holds fewer words than the constant rotations need";

            for (auto type = 1u; type <= 3u; type++)
            {
                for (auto bone = 0u; bone < counts[type]; bone++)
                {
                    const auto size = PopShort();
                    if (!size)
                        return "dataShort ends inside a rotation track";
                    m_dataShort.push_back(static_cast<std::int16_t>(*size));
                    const auto frames = static_cast<size_t>(*size) + 1u;
                    if (!byteIndices && !CopyShortIndices(*size))
                        return "dataShort ends inside rotation frame indices";

                    for (auto frame = 0uz; frame < frames; frame++)
                    {
                        if (type == 1u)
                        {
                            if (m_randomShortPos >= m_parts.randomDataShortCount)
                                return "randomDataShort ends inside a rotation track";
                            const auto zw = DecodeSimpleQuat(static_cast<std::uint16_t>(m_parts.randomDataShort[m_randomShortPos++]));
                            m_randomDataShort.insert(m_randomDataShort.end(), zw.begin(), zw.end());
                        }
                        else if (type == 2u)
                        {
                            if (m_randomIntPos >= m_parts.randomDataIntCount)
                                return "randomDataInt ends inside a rotation track";
                            PushQuat(m_randomDataShort, DecodeQuat32(static_cast<std::uint32_t>(m_parts.randomDataInt[m_randomIntPos++])));
                        }
                        else
                        {
                            if (m_randomShortPos + 3u > m_parts.randomDataShortCount)
                                return "randomDataShort ends inside a rotation track";
                            const Quat48 words{static_cast<std::uint16_t>(m_parts.randomDataShort[m_randomShortPos]),
                                               static_cast<std::uint16_t>(m_parts.randomDataShort[m_randomShortPos + 1u]),
                                               static_cast<std::uint16_t>(m_parts.randomDataShort[m_randomShortPos + 2u])};
                            m_randomShortPos += 3u;
                            PushQuat(m_randomDataShort, DecodeQuat48(words));
                        }
                    }
                }
            }

            for (auto bone = 0u; bone < counts[4]; bone++)
            {
                const auto word = PopShort();
                if (!word)
                    return "dataShort ends inside the constant rotations";
                const auto zw = DecodeSimpleQuat(*word);
                m_dataShort.insert(m_dataShort.end(), zw.begin(), zw.end());
            }
            for (auto bone = 0u; bone < counts[5]; bone++)
                PushQuat(m_dataShort, DecodeQuat32(static_cast<std::uint32_t>(m_parts.dataInt[bone])));
            for (auto bone = 0u; bone < counts[6]; bone++)
            {
                if (m_shortPos + 3u > m_parts.dataShortCount)
                    return "dataShort ends inside the constant rotations";
                const Quat48 words{static_cast<std::uint16_t>(m_parts.dataShort[m_shortPos]),
                                   static_cast<std::uint16_t>(m_parts.dataShort[m_shortPos + 1u]),
                                   static_cast<std::uint16_t>(m_parts.dataShort[m_shortPos + 2u])};
                m_shortPos += 3u;
                PushQuat(m_dataShort, DecodeQuat48(words));
            }

            // The translations are stored as on IW5 PC: the rest of every stream is copied.
            m_dataShort.insert(m_dataShort.end(), m_parts.dataShort + m_shortPos, m_parts.dataShort + m_parts.dataShortCount);
            m_randomDataShort.insert(
                m_randomDataShort.end(), m_parts.randomDataShort + m_randomShortPos, m_parts.randomDataShort + m_parts.randomDataShortCount);
            if (m_parts.dataInt)
                m_dataInt.assign(m_parts.dataInt + constantInts, m_parts.dataInt + m_parts.dataIntCount);
            if (m_randomIntPos != m_parts.randomDataIntCount)
                return "randomDataInt holds words no rotation track uses";
            return std::nullopt;
        }

        void Take(XAnimPcFlatData& data)
        {
            data.dataShort = std::move(m_dataShort);
            data.dataInt = std::move(m_dataInt);
            data.randomDataShort = std::move(m_randomDataShort);
        }

    private:
        std::optional<std::uint16_t> PopShort()
        {
            if (m_shortPos >= m_parts.dataShortCount)
                return std::nullopt;
            return static_cast<std::uint16_t>(m_parts.dataShort[m_shortPos++]);
        }

        // 16-bit frame indices: inline in dataShort below 64 stored frames, otherwise in the index pool with
        // checkpoints left in dataShort (the IW5 PC rule, which the console shares).
        bool CopyShortIndices(const std::uint16_t size)
        {
            const auto count = size >= 64u ? ((static_cast<size_t>(size) - 1u) / 256u) + 2u : static_cast<size_t>(size) + 1u;
            if (m_shortPos + count > m_parts.dataShortCount)
                return false;
            m_dataShort.insert(m_dataShort.end(), m_parts.dataShort + m_shortPos, m_parts.dataShort + m_shortPos + count);
            m_shortPos += count;
            return true;
        }

        static void PushQuat(std::vector<short>& out, const Quat4& quat)
        {
            out.insert(out.end(), quat.begin(), quat.end());
        }

        const XAnimParts& m_parts;
        size_t m_shortPos = 0u;
        size_t m_randomShortPos = 0u;
        size_t m_randomIntPos = 0u;
        std::vector<short> m_dataShort;
        std::vector<int> m_dataInt;
        std::vector<short> m_randomDataShort;
    };
} // namespace

namespace IW5Xenon
{
    std::optional<std::string> ConvertXAnimFlatData(const XAnimParts& parts, XAnimPcFlatData& data, IW5::XAnimParts& out)
    {
        static_assert(CONSOLE_PART_TYPES == XANIM_PART_TYPE_ALL);
        FlatDataConverter converter(parts);
        if (auto error = converter.Convert())
            return error;
        converter.Take(data);

        out = {};
        out.name = parts.name;
        out.dataByteCount = parts.dataByteCount;
        out.randomDataByteCount = parts.randomDataByteCount;
        out.numframes = parts.numframes;
        out.notifyCount = parts.notifyCount;
        out.assetType = parts.assetType;
        out.isDefault = parts.isDefault != 0u;
        out.indexCount = parts.indexCount;
        out.framerate = parts.framerate;
        out.frequency = parts.frequency;
        out.names = parts.names;
        out.dataByte = parts.dataByte;
        out.randomDataByte = parts.randomDataByte;
        out.indices = parts.indices;
        out.notify = parts.notify;
        out.deltaPart = parts.deltaPart;

        const auto* counts = parts.boneCount;
        out.flags = parts.flags;
        out.boneCount[IW5::PART_TYPE_NO_QUAT] = counts[0];
        out.boneCount[IW5::PART_TYPE_HALF_QUAT] = counts[1];
        out.boneCount[IW5::PART_TYPE_FULL_QUAT] = static_cast<unsigned char>(counts[2] + counts[3]);
        out.boneCount[IW5::PART_TYPE_HALF_QUAT_NO_SIZE] = counts[4];
        out.boneCount[IW5::PART_TYPE_FULL_QUAT_NO_SIZE] = static_cast<unsigned char>(counts[5] + counts[6]);
        out.boneCount[IW5::PART_TYPE_SMALL_TRANS] = counts[7];
        out.boneCount[IW5::PART_TYPE_TRANS] = counts[8];
        out.boneCount[IW5::PART_TYPE_TRANS_NO_SIZE] = counts[9];
        out.boneCount[IW5::PART_TYPE_NO_TRANS] = counts[10];
        out.boneCount[IW5::PART_TYPE_ALL] = parts.boneCount[XANIM_PART_TYPE_ALL];
        out.dataShort = data.dataShort.data();
        out.dataShortCount = static_cast<unsigned short>(data.dataShort.size());
        out.dataInt = data.dataInt.data();
        out.dataIntCount = static_cast<unsigned short>(data.dataInt.size());
        out.randomDataShort = data.randomDataShort.data();
        out.randomDataShortCount = static_cast<unsigned>(data.randomDataShort.size());
        return std::nullopt;
    }
} // namespace IW5Xenon
