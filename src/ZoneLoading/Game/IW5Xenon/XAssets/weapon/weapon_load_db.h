#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace IW5Xenon
{
    class Loader_Weapon final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_Weapon(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<WeaponCompleteDef>* Load(WeaponCompleteDef** asset);

    private:
        void LoadRoot(WeaponCompleteDef** asset);
        void LoadWeaponDef(WeaponCompleteDef& complete, WeaponDef*& weapon);
        void LoadTracer(TracerDef*& tracer);
        void LoadAlias(WeaponSoundAlias& alias, const std::uint8_t* source);
        void LoadAliasArray(WeaponSoundAlias* aliases, const std::uint8_t* source, std::size_t count);
        void LoadAliasPointerArray(WeaponSoundAlias*& aliases, const std::uint8_t* source, std::size_t count);
        void LoadModelArray(XModel**& models, const std::uint8_t* source, std::size_t count);
        void LoadAttachmentArray(WeaponAttachment**& attachments, const std::uint8_t* source, std::size_t count, bool registerParent = true);
        void LoadScriptStringArray(IW5::ScriptString*& values, const std::uint8_t* source, std::size_t count, bool registerParent = true);
        void LoadStringArray(const char**& values, const std::uint8_t* source, std::size_t count, bool registerParent = true);
        void LoadFloatArray(float*& values, const std::uint8_t* source, std::size_t count);
        void LoadVec2Array(IW5::vec2_t*& values, const std::uint8_t* source, std::size_t count, bool registerParent = true);
        void LoadMaterial(Material*& material, const std::uint8_t* source, bool registerParent = true);
        void LoadModel(XModel*& model, const std::uint8_t* source);
        void LoadEffect(FxEffectDef*& effect, const std::uint8_t* source);
        void LoadCompleteArrays(WeaponCompleteDef& complete, const std::uint8_t* source);

        XAssetInfo<WeaponCompleteDef>* Link(WeaponCompleteDef** asset);
        XAssetInfo<WeaponCompleteDef>* m_asset_info;
        WeaponCompleteDef* m_complete;
        std::vector<XAssetInfoGeneric*> m_dependencies;
        std::vector<scr_string_t> m_script_strings;
    };
} // namespace IW5Xenon
