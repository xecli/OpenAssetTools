#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Image/ImageWriter.h"

#include <memory>

namespace image
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetImage>
    {
    public:
        DumperIW5Xenon();

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetImage::Type>& asset) override;

    private:
        std::unique_ptr<ImageWriter> m_writer;
    };
} // namespace image
