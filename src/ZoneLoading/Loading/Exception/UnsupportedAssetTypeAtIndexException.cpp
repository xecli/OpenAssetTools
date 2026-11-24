#include "UnsupportedAssetTypeAtIndexException.h"

UnsupportedAssetTypeAtIndexException::UnsupportedAssetTypeAtIndexException(const size_t assetIndex, const int assetType)
    : m_asset_index(assetIndex),
      m_asset_type(assetType)
{
}

size_t UnsupportedAssetTypeAtIndexException::AssetIndex() const
{
    return m_asset_index;
}

int UnsupportedAssetTypeAtIndexException::AssetType() const
{
    return m_asset_type;
}

std::string UnsupportedAssetTypeAtIndexException::DetailedMessage()
{
    return "Zone has unsupported asset type " + std::to_string(m_asset_type) + " at asset index " + std::to_string(m_asset_index)
           + " and therefore cannot be loaded.";
}

char const* UnsupportedAssetTypeAtIndexException::what() const noexcept
{
    return "Zone has an unsupported asset type at a known asset index.";
}
