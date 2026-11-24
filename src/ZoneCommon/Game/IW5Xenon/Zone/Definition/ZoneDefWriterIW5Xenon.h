#pragma once

#include "Zone/Definition/ZoneDefWriter.h"

namespace IW5Xenon
{
    class ZoneDefWriter final : public AbstractZoneDefWriter
    {
    public:
        [[nodiscard]] AssetList GetExternalAssets(const Zone& zone) const override;

    protected:
        void WriteMetaData(ZoneDefinitionOutputStream& stream, const Zone& zone) const override;
        void WriteContent(ZoneDefinitionOutputStream& stream, const Zone& zone, const ZoneDefFilter& filter) const override;
    };
} // namespace IW5Xenon
