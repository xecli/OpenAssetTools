#pragma once

#include "Dumping/IAssetDumper.h"

namespace script_string_table
{
    class DumperIW5Xenon final : public IAssetDumper
    {
    public:
        [[nodiscard]] size_t GetProgressTotalCount(AssetDumpingContext& context) const override;
        void Dump(AssetDumpingContext& context) override;
    };
} // namespace script_string_table
