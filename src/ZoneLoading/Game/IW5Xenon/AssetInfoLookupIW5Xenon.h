#pragma once

#include "Pool/XAssetInfo.h"
#include "Zone/Zone.h"

namespace IW5Xenon
{
    // Name lookup selects the latest registration. A serialized alias can
    // still point at an older object with that name, whose metadata must follow
    // that exact object rather than the current name entry.
    template<typename T> [[nodiscard]] XAssetInfo<T>* FindAssetInfoByPointer(const Zone& zone, const asset_type_t type, const T* asset)
    {
        if (!asset)
            return nullptr;
        for (auto* info : zone.m_pools)
            if (info->m_type == type && info->m_ptr == asset)
                return static_cast<XAssetInfo<T>*>(info);
        return nullptr;
    }
} // namespace IW5Xenon
