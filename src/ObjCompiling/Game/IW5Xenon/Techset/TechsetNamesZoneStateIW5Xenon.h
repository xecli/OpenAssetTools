#pragma once

#include "Asset/IZoneAssetCreationState.h"

#include <string>
#include <unordered_map>

namespace techset
{
    // The game's zones store each technique set, technique and shader name once: a technique set, a technique and the
    // vertex and pixel shaders built from one source all point to the same string. Names compiled from files go
    // through this table so that the zone is written the same way.
    class TechsetNamesZoneStateIW5Xenon final : public IZoneAssetCreationState
    {
    public:
        void Inject(ZoneAssetCreationInjection& inject) override
        {
            m_memory = &inject.m_zone.Memory();
        }

        // Returns the zone's string for this name, allocating it on first use.
        const char* GetName(const std::string& name)
        {
            const auto existing = m_names.find(name);
            if (existing != m_names.end())
                return existing->second;

            const char* allocated = m_memory->Dup(name.c_str());
            m_names.emplace(name, allocated);
            return allocated;
        }

        // Returns the zone's string for this name; an unknown name adopts the given string.
        const char* ShareName(const char* name)
        {
            const auto [entry, inserted] = m_names.try_emplace(name, name);
            return entry->second;
        }

    private:
        MemoryManager* m_memory = nullptr;
        std::unordered_map<std::string, const char*> m_names;
    };
} // namespace techset
