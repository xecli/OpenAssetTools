#include "InvalidAssetLengthException.h"

#include <utility>

InvalidAssetLengthException::InvalidAssetLengthException(const int assetType, std::string field, const std::int32_t value)
    : m_asset_type(assetType),
      m_field(std::move(field)),
      m_value(value)
{
}

std::string InvalidAssetLengthException::DetailedMessage()
{
    return "Asset type " + std::to_string(m_asset_type) + " has invalid " + m_field + " " + std::to_string(m_value) + ".";
}

char const* InvalidAssetLengthException::what() const noexcept
{
    return "Asset has an invalid length.";
}
