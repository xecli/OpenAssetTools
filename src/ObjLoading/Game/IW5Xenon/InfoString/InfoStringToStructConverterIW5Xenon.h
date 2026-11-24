#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "InfoString/InfoStringToStructConverterBase.h"

namespace IW5Xenon
{
    // Fills an IW5 structure from an info string with the IW5 field tables, like the IW5 converter, but resolves the
    // referenced assets as IW5 Xbox 360 assets. A pointer field of the IW5 structure then holds the IW5 Xbox 360 asset
    // (FxEffectDef, XModel, Material, TracerDef or PhysCollmap) in place of the IW5 one; ToXenon reads it back. The IW5
    // structure is only an intermediate form for the conversion to the IW5 Xbox 360 structure and is never dereferenced
    // through those fields.
    class InfoStringToStructConverter : public InfoStringToStructConverterBase
    {
    public:
        InfoStringToStructConverter(const InfoString& infoString,
                                    void* structure,
                                    ZoneScriptStrings& zoneScriptStrings,
                                    MemoryManager& memory,
                                    AssetCreationContext& context,
                                    GenericAssetRegistration& registration,
                                    const IW5::cspField_t* fields,
                                    size_t fieldCount);
        bool Convert() override;

    protected:
        virtual bool ConvertExtensionField(const IW5::cspField_t& field, const std::string& value) = 0;
        bool ConvertBaseField(const IW5::cspField_t& field, const std::string& value);

        // Loads an IW5 Xbox 360 asset dependency and stores it in the pointer field at the offset.
        template<AssetDefinition Asset_t> bool ConvertAssetReference(const std::string& value, const size_t offset, const char* typeName)
        {
            auto** slot = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(m_structure) + offset);
            if (value.empty())
            {
                *slot = nullptr;
                return true;
            }

            auto* dependency = m_context.LoadDependency<Asset_t>(value);
            if (dependency == nullptr)
            {
                con::error("Failed to load {} asset \"{}\"", typeName, value);
                return false;
            }

            m_registration.AddDependency(dependency);
            *slot = dependency->Asset();
            return true;
        }

        const IW5::cspField_t* m_fields;
        size_t m_field_count;
    };

    // Reads back an IW5 Xbox 360 asset that InfoStringToStructConverter stored in a pointer field of an IW5 structure.
    template<typename XenonType, typename PcType> XenonType* ToXenon(PcType* pointer)
    {
        return reinterpret_cast<XenonType*>(pointer);
    }

    // The IW5 Xbox 360 forms of an IW5 sound alias reference; both only carry the alias name.
    SoundAliasCustom ToXenonSound(const IW5::SndAliasCustom& sound, MemoryManager& memory);
    WeaponSoundAlias ToXenonWeaponSound(const IW5::SndAliasCustom& sound, MemoryManager& memory);
} // namespace IW5Xenon
