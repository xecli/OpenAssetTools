#pragma once

#include "LoadingException.h"

#include <cstddef>

class UnsupportedAssetTypeAtIndexException final : public LoadingException
{
public:
    UnsupportedAssetTypeAtIndexException(size_t assetIndex, int assetType);

    [[nodiscard]] size_t AssetIndex() const;
    [[nodiscard]] int AssetType() const;
    std::string DetailedMessage() override;
    char const* what() const noexcept override;

private:
    size_t m_asset_index;
    int m_asset_type;
};
