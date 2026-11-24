#pragma once

#include "ObjWriter.h"

namespace IW5Xenon
{
    class ObjWriter final : public IObjWriter
    {
    protected:
        void RegisterAssetDumpers(AssetDumpingContext& context) override;
    };
} // namespace IW5Xenon
