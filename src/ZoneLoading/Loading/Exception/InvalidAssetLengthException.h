#pragma once

#include "LoadingException.h"

#include <cstdint>
#include <string>

class InvalidAssetLengthException final : public LoadingException
{
public:
    InvalidAssetLengthException(int assetType, std::string field, std::int32_t value);

    std::string DetailedMessage() override;
    char const* what() const noexcept override;

private:
    int m_asset_type;
    std::string m_field;
    std::int32_t m_value;
};
