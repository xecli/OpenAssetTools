#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstdint>
#include <vector>

namespace IW5Xenon
{
    class Loader_XAnimParts final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_XAnimParts(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<XAnimParts>* Load(XAnimParts** asset);

    private:
        void LoadPointer(XAnimParts** asset);
        void LoadStructure(XAnimParts& asset);
        void LoadBody(XAnimParts& asset);
        void LoadNotify(IW5::XAnimNotifyInfo* notify, size_t count);
        void LoadDeltaPart(XAnimParts& asset);
        IW5::XAnimPartTrans* LoadDeltaTrans(std::uint16_t numframes);
        IW5::XAnimDeltaPartQuat2* LoadDeltaQuat2(std::uint16_t numframes);
        IW5::XAnimDeltaPartQuat* LoadDeltaQuat(std::uint16_t numframes);
        std::vector<std::uint8_t> ReadWire(size_t size);
        XAssetInfo<XAnimParts>* Link(XAnimParts** asset);

        XAssetInfo<XAnimParts>* m_asset_info;
    };
} // namespace IW5Xenon
