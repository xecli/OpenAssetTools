#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace IW5Xenon
{
    // Builds IW5 structures from IW5 Xbox 360 weapons, attachments, tracers and vehicles so the shared IW5
    // info string and JSON dumpers can write them.
    //
    // The field layouts are the Xbox 360 type records of the Modern Warfare 3 build 419 program database:
    // WeaponCompleteDef (0xB8), WeaponDef (0x7A4), WeaponAttachment (0xA4) and its Att* children, TracerDef (0x70)
    // and VehicleDef (0x3FC). Every pointer offset the TU24 loaders read lies at the offset these records give,
    // and the records name and order their fields like the IW5 structures, so each scalar is read big-endian
    // from its record offset into the IW5 field of the same name.
    //
    // Referenced assets are represented by IW5 objects that only carry the name the dumpers write.
    // Objects created here live as long as the converter.
    class PcStructureConverter
    {
    public:
        const IW5::WeaponCompleteDef* Convert(const WeaponCompleteDef& weapon);
        const IW5::WeaponAttachment* Convert(const WeaponAttachment& attachment);
        const IW5::TracerDef* Convert(const TracerDef& tracer);
        const IW5::VehicleDef* Convert(const Vehicle& vehicle);

    private:
        template<typename T> T* New(const std::size_t count = 1u)
        {
            auto storage = std::make_unique<T[]>(count);
            auto* result = storage.get();
            m_storage.emplace_back(storage.release(),
                                   [](void* ptr)
                                   {
                                       delete[] static_cast<T*>(ptr);
                                   });
            return result;
        }

        IW5::WeaponDef* ConvertWeaponDef(const WeaponDef& weapon);
        IW5::WeaponAttachment** ConvertAttachmentArray(WeaponAttachment* const* attachments, std::size_t count);
        IW5::XModel* Model(const XModel* model);
        IW5::XModel** ModelArray(XModel* const* models, std::size_t count);
        IW5::Material* MaterialRef(const Material* material);
        IW5::FxEffectDef* Effect(const FxEffectDef* effect);
        IW5::PhysCollmap* Collmap(const PhysCollmap* collmap);
        IW5::SndAliasCustom Sound(const char* soundName);
        IW5::SndAliasCustom Sound(const WeaponSoundAlias& sound);
        IW5::SndAliasCustom Sound(const SoundAliasCustom& sound);

        std::vector<std::unique_ptr<void, void (*)(void*)>> m_storage;
        std::unordered_map<const void*, void*> m_converted;
    };
} // namespace IW5Xenon
