#include "xanimparts_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::uint16_t ReadU16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8u) | bytes[1]);
    }

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    float ReadFloat(const std::uint8_t* bytes)
    {
        const auto raw = ReadU32(bytes);
        float value;
        std::memcpy(&value, &raw, sizeof(value));
        return value;
    }

    template<typename T> T* WirePointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }

    size_t CheckedByteCount(const std::uint32_t count, const size_t elementSize, const char* field)
    {
        if (count > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
            || (elementSize && static_cast<size_t>(count) > std::numeric_limits<size_t>::max() / elementSize))
            throw InvalidAssetLengthException(ASSET_TYPE_XANIMPARTS, field, -1);
        return static_cast<size_t>(count) * elementSize;
    }
} // namespace

Loader_XAnimParts::Loader_XAnimParts(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_XANIMPARTS, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<XAnimParts>* Loader_XAnimParts::Load(XAnimParts** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);
    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_XANIMPARTS, *asset);
    return m_asset_info;
}

std::vector<std::uint8_t> Loader_XAnimParts::ReadWire(const size_t size)
{
    const auto fill = m_stream.LoadWithFill(size);
    std::vector<std::uint8_t> bytes(size);
    if (size)
        std::memcpy(bytes.data(), fill.BlockBuffer(0u), size);
    return bytes;
}

void Loader_XAnimParts::LoadStructure(XAnimParts& asset)
{
    const auto bytes = ReadWire(XANIMPARTS_WIRE_SIZE);
    asset.name = WirePointer<const char>(&bytes[0x00]);
    asset.dataByteCount = ReadU16(&bytes[0x04]);
    asset.dataShortCount = ReadU16(&bytes[0x06]);
    asset.dataIntCount = ReadU16(&bytes[0x08]);
    asset.randomDataByteCount = ReadU16(&bytes[0x0A]);
    asset.randomDataIntCount = ReadU16(&bytes[0x0C]);
    asset.numframes = ReadU16(&bytes[0x0E]);
    asset.flags = bytes[0x10];
    std::memcpy(asset.boneCount, &bytes[0x11], sizeof(asset.boneCount));
    asset.notifyCount = bytes[0x1D];
    asset.assetType = bytes[0x1E];
    asset.isDefault = bytes[0x1F];
    asset.randomDataShortCount = ReadU32(&bytes[0x20]);
    asset.indexCount = ReadU32(&bytes[0x24]);
    asset.framerate = ReadFloat(&bytes[0x28]);
    asset.frequency = ReadFloat(&bytes[0x2C]);
    asset.names = WirePointer<IW5::ScriptString>(&bytes[0x30]);
    asset.dataByte = WirePointer<unsigned char>(&bytes[0x34]);
    asset.dataShort = WirePointer<short>(&bytes[0x38]);
    asset.dataInt = WirePointer<int>(&bytes[0x3C]);
    asset.randomDataShort = WirePointer<short>(&bytes[0x40]);
    asset.randomDataByte = WirePointer<unsigned char>(&bytes[0x44]);
    asset.randomDataInt = WirePointer<int>(&bytes[0x48]);
    asset.indices.data = WirePointer<void>(&bytes[0x4C]);
    asset.notify = WirePointer<IW5::XAnimNotifyInfo>(&bytes[0x50]);
    asset.deltaPart = WirePointer<IW5::XAnimDeltaPart>(&bytes[0x54]);

    if (!asset.name)
        throw InvalidAssetLengthException(ASSET_TYPE_XANIMPARTS, "name pointer", 0);
    CheckedByteCount(asset.randomDataShortCount, sizeof(short), "random data short count");
    CheckedByteCount(asset.indexCount, asset.numframes < 256u ? 1u : 2u, "index count");
}

void Loader_XAnimParts::LoadNotify(IW5::XAnimNotifyInfo* notify, const size_t count)
{
    m_stream.LoadPartial(notify, count * sizeof(*notify));
    for (size_t index = 0u; index < count; ++index)
    {
        // The console remaps these zone-local IDs into its runtime table. OAT
        // keeps zone-local ScriptString IDs for ZoneScriptStrings and visitors,
        // so loading only converts their serialized big-endian representation.
        EndianSwap(notify[index].name);
        EndianSwap(notify[index].time);
    }
}

IW5::XAnimPartTrans* Loader_XAnimParts::LoadDeltaTrans(const std::uint16_t numframes)
{
    // 0x821D5E20 aligns/allocates the child destination before its four-byte
    // wire prefix.  This is destination placement only; ReadWire advances the
    // serialized source exactly by the requested bytes.
    m_stream.Alloc<void>(4u);
    const auto prefix = ReadWire(4u);
    const auto size = ReadU16(prefix.data());
    const auto smallTrans = prefix[2];
    const auto count = static_cast<size_t>(size) + 1u;
    const auto indexWidth = numframes < 256u ? sizeof(char) : sizeof(std::uint16_t);
    const auto indicesBytes = count * indexWidth;
    const auto allocationSize = sizeof(IW5::XAnimPartTrans) + (count - 1u) * indexWidth;
    auto* trans = static_cast<IW5::XAnimPartTrans*>(m_zone.Memory().AllocRaw(allocationSize));
    std::memset(trans, 0, allocationSize);
    trans->size = size;
    trans->smallTrans = smallTrans;
    if (size == 0u)
    {
        // The constant form has no frames pointer or indices.  Its float3
        // follows the child prefix immediately in the serialized stream.
        const auto frame0Wire = ReadWire(sizeof(trans->u.frame0));
        for (size_t index = 0u; index < 3u; ++index)
            trans->u.frame0.v[index] = ReadFloat(&frame0Wire[index * sizeof(float)]);
        return trans;
    }

    const auto framesWire = ReadWire(28u);
    for (size_t index = 0u; index < 3u; ++index)
    {
        trans->u.frames.mins.v[index] = ReadFloat(&framesWire[index * 4u]);
        trans->u.frames.size.v[index] = ReadFloat(&framesWire[(index + 3u) * 4u]);
    }
    const auto framesPointer = ReadU32(&framesWire[24]);

    // The host structures use a one-element flexible-array placeholder.
    // Allocate its variable tail with the owning structure, then load the
    // indices directly into that tail; no wire pointer is present here.
    // TU24's 0x821AB948 reads this inline index span directly from the
    // current source position.  It does not align the source between the
    // pointer prefix and indices; only the later frame leaf has placement.
    const auto indicesWire = ReadWire(indicesBytes);
    if (numframes < 256u)
        std::memcpy(trans->u.frames.indices._1, indicesWire.data(), indicesBytes);
    else
    {
        std::memcpy(trans->u.frames.indices._2, indicesWire.data(), indicesBytes);
        for (size_t index = 0u; index < count; ++index)
            EndianSwap(trans->u.frames.indices._2[index]);
    }

    if (framesPointer)
    {
        if (smallTrans)
        {
            auto* frames = static_cast<IW5::ByteVec*>(m_zone.Memory().AllocRaw(count * sizeof(IW5::ByteVec)));
            const auto framesWirePayload = ReadWire(count * sizeof(IW5::ByteVec));
            std::memcpy(frames, framesWirePayload.data(), framesWirePayload.size());
            trans->u.frames.frames._1 = frames;
        }
        else
        {
            m_stream.Alloc<void>(4u);
            auto* frames = static_cast<IW5::UShortVec*>(m_zone.Memory().AllocRaw(count * sizeof(IW5::UShortVec)));
            const auto framesWirePayload = ReadWire(count * sizeof(IW5::UShortVec));
            std::memcpy(frames, framesWirePayload.data(), framesWirePayload.size());
            for (size_t index = 0u; index < count; ++index)
                for (auto& component : frames[index])
                    EndianSwap(component);
            trans->u.frames.frames._2 = frames;
        }
    }
    return trans;
}

IW5::XAnimDeltaPartQuat2* Loader_XAnimParts::LoadDeltaQuat2(const std::uint16_t numframes)
{
    m_stream.Alloc<void>(4u);
    const auto prefix = ReadWire(4u);
    const auto size = ReadU16(prefix.data());
    const auto count = static_cast<size_t>(size) + 1u;
    const auto indexWidth = numframes < 256u ? sizeof(char) : sizeof(std::uint16_t);
    const auto indicesBytes = count * indexWidth;
    const auto allocationSize = sizeof(IW5::XAnimDeltaPartQuat2) + (count - 1u) * indexWidth;
    auto* quat2 = static_cast<IW5::XAnimDeltaPartQuat2*>(m_zone.Memory().AllocRaw(allocationSize));
    std::memset(quat2, 0, allocationSize);
    quat2->size = size;
    if (size == 0u)
    {
        // The constant form has no frames pointer or indices.  Its two
        // big-endian signed shorts immediately follow the child prefix.
        const auto frame0Wire = ReadWire(sizeof(quat2->u.frame0));
        for (size_t index = 0u; index < 2u; ++index)
            quat2->u.frame0.value[index] = static_cast<std::int16_t>(ReadU16(&frame0Wire[index * sizeof(std::int16_t)]));
        return quat2;
    }

    const auto framesWire = ReadWire(4u);
    const auto framesPointer = ReadU32(framesWire.data());

    const auto indicesWire = ReadWire(indicesBytes);
    if (numframes < 256u)
        std::memcpy(quat2->u.frames.indices._1, indicesWire.data(), indicesBytes);
    else
    {
        std::memcpy(quat2->u.frames.indices._2, indicesWire.data(), indicesBytes);
        for (size_t index = 0u; index < count; ++index)
            EndianSwap(quat2->u.frames.indices._2[index]);
    }

    if (framesPointer)
    {
        m_stream.Alloc<void>(4u);
        auto* frames = static_cast<IW5::XQuat2*>(m_zone.Memory().AllocRaw(count * sizeof(IW5::XQuat2)));
        const auto framesWirePayload = ReadWire(count * sizeof(IW5::XQuat2));
        std::memcpy(frames, framesWirePayload.data(), framesWirePayload.size());
        for (size_t index = 0u; index < count; ++index)
            for (auto& component : frames[index].value)
                EndianSwap(component);
        quat2->u.frames.frames = frames;
    }
    return quat2;
}

IW5::XAnimDeltaPartQuat* Loader_XAnimParts::LoadDeltaQuat(const std::uint16_t numframes)
{
    // The parent delta loader places the child at align-4. 0x821AB788 reads
    // its prefix and selects the constant form or 0x821AB420's dynamic form.
    m_stream.Alloc<void>(4u);
    const auto prefix = ReadWire(4u);
    const auto size = ReadU16(prefix.data());
    const auto count = static_cast<size_t>(size) + 1u;
    const auto indexWidth = numframes < 256u ? sizeof(char) : sizeof(std::uint16_t);
    const auto indicesBytes = count * indexWidth;
    const auto allocationSize = sizeof(IW5::XAnimDeltaPartQuat) + (count - 1u) * indexWidth;
    auto* quat = static_cast<IW5::XAnimDeltaPartQuat*>(m_zone.Memory().AllocRaw(allocationSize));
    std::memset(quat, 0, allocationSize);
    quat->size = size;
    if (size == 0u)
    {
        const auto frame0Wire = ReadWire(sizeof(quat->u.frame0));
        for (size_t index = 0u; index < 4u; ++index)
            quat->u.frame0.value[index] = static_cast<std::int16_t>(ReadU16(&frame0Wire[index * sizeof(std::int16_t)]));
        return quat;
    }

    // 0x821AB420 reads the wire pointer, then inline indices without source
    // alignment.  A non-null pointer alone causes the aligned frame leaf.
    const auto framesWire = ReadWire(4u);
    const auto framesPointer = ReadU32(framesWire.data());
    const auto indicesWire = ReadWire(indicesBytes);
    if (numframes < 256u)
        std::memcpy(quat->u.frames.indices._1, indicesWire.data(), indicesBytes);
    else
    {
        std::memcpy(quat->u.frames.indices._2, indicesWire.data(), indicesBytes);
        for (size_t index = 0u; index < count; ++index)
            EndianSwap(quat->u.frames.indices._2[index]);
    }

    if (framesPointer)
    {
        m_stream.Alloc<void>(4u);
        auto* frames = static_cast<IW5::XQuat*>(m_zone.Memory().AllocRaw(count * sizeof(IW5::XQuat)));
        const auto framesWirePayload = ReadWire(count * sizeof(IW5::XQuat));
        std::memcpy(frames, framesWirePayload.data(), framesWirePayload.size());
        for (size_t index = 0u; index < count; ++index)
            for (auto& component : frames[index].value)
                EndianSwap(component);
        quat->u.frames.frames = frames;
    }
    return quat;
}

void Loader_XAnimParts::LoadDeltaPart(XAnimParts& asset)
{
    m_stream.Alloc<void>(4u);
    const auto root = ReadWire(12u);
    const auto transPointer = ReadU32(&root[0]);
    const auto quat2Pointer = ReadU32(&root[4]);
    const auto quatPointer = ReadU32(&root[8]);
    auto* delta = static_cast<IW5::XAnimDeltaPart*>(m_zone.Memory().AllocRaw(sizeof(IW5::XAnimDeltaPart)));
    std::memset(delta, 0, sizeof(IW5::XAnimDeltaPart));
    delta->trans = transPointer ? LoadDeltaTrans(asset.numframes) : nullptr;
    delta->quat2 = quat2Pointer ? LoadDeltaQuat2(asset.numframes) : nullptr;
    delta->quat = quatPointer ? LoadDeltaQuat(asset.numframes) : nullptr;
    asset.deltaPart = delta;
}

void Loader_XAnimParts::LoadBody(XAnimParts& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset.name;
    LoadXString(false);

    if (asset.names)
    {
        asset.names = m_stream.Alloc<IW5::ScriptString>(2u);
        m_stream.Load(asset.names, asset.boneCount[XANIM_PART_TYPE_ALL]);
        for (size_t index = 0u; index < asset.boneCount[XANIM_PART_TYPE_ALL]; ++index)
            // Preserve OAT's zone-local ScriptString ID; see LoadNotify.
            EndianSwap(asset.names[index]);
    }

    if (asset.notify)
    {
        asset.notify = m_stream.Alloc<IW5::XAnimNotifyInfo>(4u);
        LoadNotify(asset.notify, asset.notifyCount);
    }

    if (asset.deltaPart)
        LoadDeltaPart(asset);

    if (asset.dataByte)
    {
        asset.dataByte = m_stream.Alloc<unsigned char>(1u);
        m_stream.Load(asset.dataByte, asset.dataByteCount);
    }

    if (asset.dataShort)
    {
        asset.dataShort = m_stream.Alloc<short>(2u);
        m_stream.Load(asset.dataShort, asset.dataShortCount);
        for (size_t index = 0u; index < asset.dataShortCount; ++index)
            EndianSwap(asset.dataShort[index]);
    }

    if (asset.dataInt)
    {
        asset.dataInt = m_stream.Alloc<int>(4u);
        m_stream.Load(asset.dataInt, asset.dataIntCount);
        for (size_t index = 0u; index < asset.dataIntCount; ++index)
            EndianSwap(asset.dataInt[index]);
    }

    if (asset.randomDataShort)
    {
        const auto count = static_cast<size_t>(asset.randomDataShortCount);
        asset.randomDataShort = m_stream.Alloc<short>(2u);
        m_stream.Load(asset.randomDataShort, count);
        for (size_t index = 0u; index < count; ++index)
            EndianSwap(asset.randomDataShort[index]);
    }

    if (asset.randomDataByte)
    {
        asset.randomDataByte = m_stream.Alloc<unsigned char>(1u);
        m_stream.Load(asset.randomDataByte, asset.randomDataByteCount);
    }

    if (asset.randomDataInt)
    {
        asset.randomDataInt = m_stream.Alloc<int>(4u);
        m_stream.Load(asset.randomDataInt, asset.randomDataIntCount);
        for (size_t index = 0u; index < asset.randomDataIntCount; ++index)
            EndianSwap(asset.randomDataInt[index]);
    }

    if (asset.indices.data)
    {
        if (asset.numframes < 256u)
        {
            asset.indices._1 = m_stream.Alloc<unsigned char>(1u);
            m_stream.Load(asset.indices._1, asset.indexCount);
        }
        else
        {
            asset.indices._2 = m_stream.Alloc<unsigned short>(2u);
            m_stream.Load(asset.indices._2, asset.indexCount);
            for (size_t index = 0u; index < asset.indexCount; ++index)
                EndianSwap(asset.indices._2[index]);
        }
    }
    m_stream.PopBlock();
}

void Loader_XAnimParts::LoadPointer(XAnimParts** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
#ifdef ARCH_x86
            *asset = m_stream.Alloc<XAnimParts>(4u);
#else
            *asset = m_stream.AllocOutOfBlock<XAnimParts>(4u);
#endif
            XAnimParts** inserted = nullptr;
#ifndef ARCH_x86
            uintptr_t insertedLookup = 0u;
#endif
            if (pointerType == ZonePointerType::INSERT)
#ifdef ARCH_x86
                inserted = m_stream.InsertPointerNative<XAnimParts>();
#else
                insertedLookup = m_stream.InsertPointerAliasLookup();
#endif
            LoadStructure(**asset);
            LoadBody(**asset);
            Link(asset);
            if (inserted)
                *inserted = *asset;
#ifndef ARCH_x86
            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
#endif
        }
        else
        {
#ifdef ARCH_x86
            *asset = m_stream.ConvertOffsetToAliasNative(*asset);
#else
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
#endif
        }
    }
    m_stream.PopBlock();
}

XAssetInfo<XAnimParts>* Loader_XAnimParts::Link(XAnimParts** asset)
{
    auto* copy = m_zone.Memory().Alloc<XAnimParts>();
    std::memcpy(copy, *asset, sizeof(*copy));

    // The bone names and notetrack names are the script strings of the animation.
    std::vector<scr_string_t> scriptStrings;
    const auto use = [&scriptStrings](const scr_string_t value)
    {
        if (std::ranges::find(scriptStrings, value) == scriptStrings.end())
            scriptStrings.push_back(value);
    };
    for (size_t index = 0u; copy->names && index < copy->boneCount[XANIM_PART_TYPE_ALL]; ++index)
        use(copy->names[index]);
    for (size_t index = 0u; copy->notify && index < copy->notifyCount; ++index)
        use(copy->notify[index].name);

    m_asset_info = reinterpret_cast<XAssetInfo<XAnimParts>*>(LinkAsset(copy->name, copy, {}, std::move(scriptStrings), {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
