#include "ZoneLoaderFactoryIW5Xenon.h"

#include "ContentLoaderIW5Xenon.h"
#include "Game/GameLanguage.h"
#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/GameIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "Loading/Processor/ProcessorAuthedBlocks.h"
#include "Loading/Processor/ProcessorCaptureData.h"
#include "Loading/Processor/ProcessorLzx.h"
#include "Loading/Steps/StepAddProcessor.h"
#include "Loading/Steps/StepAllocXBlocks.h"
#include "Loading/Steps/StepLoadHash.h"
#include "Loading/Steps/StepLoadSignature.h"
#include "Loading/Steps/StepLoadZoneContent.h"
#include "Loading/Steps/StepLoadZoneSizes.h"
#include "Loading/Steps/StepRemoveProcessor.h"
#include "Loading/Steps/StepSkipBytes.h"
#include "Loading/Steps/StepSkipZoneImageHeaders.h"
#include "Loading/Steps/StepVerifyFileName.h"
#include "Loading/Steps/StepVerifyHash.h"
#include "Loading/Steps/StepVerifyMagic.h"
#include "Loading/Steps/StepVerifySignature.h"
#include "Utils/ClassUtils.h"
#include "Utils/Endianness.h"
#include "Utils/Logging/Log.h"

#include <bit>
#include <cassert>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    // Keeps the build time (FILETIME, big-endian) of the fastfile header on the zone; the game reads and ignores it.
    class StepReadBuildTime final : public ILoadingStep
    {
    public:
        void PerformStep(ZoneLoader& zoneLoader, ILoadingStream& stream) override
        {
            std::uint64_t time = 0u;
            if (stream.Load(&time, sizeof(time)) != sizeof(time))
                throw UnexpectedEndOfFileException(); // caught by ZoneLoader::LoadZone like every other step
            m_zone->m_build_time = endianness::FromBigEndian(time);
        }

        explicit StepReadBuildTime(Zone* zone)
            : m_zone(zone)
        {
        }

    private:
        Zone* m_zone;
    };

    void SetupBlock(ZoneLoader& zoneLoader)
    {
#define XBLOCK_DEF(name, type) std::make_unique<XBlock>(STR(name), name, type)

        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_TEMP, XBlockType::BLOCK_TYPE_TEMP));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_PHYSICAL, XBlockType::BLOCK_TYPE_NORMAL));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_RUNTIME, XBlockType::BLOCK_TYPE_RUNTIME));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_VIRTUAL, XBlockType::BLOCK_TYPE_NORMAL));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_LARGE, XBlockType::BLOCK_TYPE_NORMAL));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_CALLBACK, XBlockType::BLOCK_TYPE_NORMAL));
        zoneLoader.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_SCRIPT, XBlockType::BLOCK_TYPE_NORMAL));

#undef XBLOCK_DEF
    }

    std::unique_ptr<cryptography::IPublicKeyAlgorithm> SetupRsa(const bool isOfficial)
    {
        if (isOfficial)
        {
            auto rsa = cryptography::CreateRsa(cryptography::HashingAlgorithm::RSA_HASH_SHA256, cryptography::RsaPaddingMode::RSA_PADDING_PSS);

            if (!rsa->SetKey(ZoneConstants::RSA_PUBLIC_KEY_INFINITY_WARD, sizeof(ZoneConstants::RSA_PUBLIC_KEY_INFINITY_WARD)))
            {
                con::error("Invalid public key for signature checking");
                return nullptr;
            }

            return std::move(rsa);
        }
        else
        {
            assert(false);

            // Only the official public key is supported; zones signed with another key cannot be loaded
            return nullptr;
        }
    }

    // The auth header layout is identical to the PC build; its hashes and signature cover raw bytes.
    void AddAuthHeaderSteps(const ZoneLoaderInspectionResult& inspectResult, ZoneLoader& zoneLoader, const std::string& fileName)
    {
        // Unsigned zones do not have an auth header
        if (!inspectResult.m_is_signed)
            return;

        // If file is signed setup a RSA instance.
        auto rsa = SetupRsa(inspectResult.m_is_official);

        zoneLoader.AddLoadingStep(step::CreateStepVerifyMagic(ZoneConstants::MAGIC_AUTH_HEADER));
        zoneLoader.AddLoadingStep(step::CreateStepSkipBytes(4)); // Skip reserved

        auto subHeaderHash = step::CreateStepLoadHash(sizeof(IW5::DB_AuthHash::bytes), 1);
        auto* subHeaderHashPtr = subHeaderHash.get();
        zoneLoader.AddLoadingStep(std::move(subHeaderHash));

        auto subHeaderHashSignature = step::CreateStepLoadSignature(sizeof(IW5::DB_AuthSignature::bytes));
        auto* subHeaderHashSignaturePtr = subHeaderHashSignature.get();
        zoneLoader.AddLoadingStep(std::move(subHeaderHashSignature));

        zoneLoader.AddLoadingStep(step::CreateStepVerifySignature(std::move(rsa), subHeaderHashSignaturePtr, subHeaderHashPtr));

        auto subHeaderCapture = processor::CreateProcessorCaptureData(sizeof(IW5::DB_AuthSubHeader));
        auto* subHeaderCapturePtr = subHeaderCapture.get();
        zoneLoader.AddLoadingStep(step::CreateStepAddProcessor(std::move(subHeaderCapture)));

        zoneLoader.AddLoadingStep(step::CreateStepVerifyFileName(fileName, sizeof(IW5::DB_AuthSubHeader::fastfileName)));
        zoneLoader.AddLoadingStep(step::CreateStepSkipBytes(4)); // Skip reserved

        auto masterBlockHashes =
            step::CreateStepLoadHash(sizeof(IW5::DB_AuthHash::bytes), static_cast<unsigned>(std::extent_v<decltype(IW5::DB_AuthSubHeader::masterBlockHashes)>));
        auto* masterBlockHashesPtr = masterBlockHashes.get();
        zoneLoader.AddLoadingStep(std::move(masterBlockHashes));

        zoneLoader.AddLoadingStep(step::CreateStepVerifyHash(cryptography::CreateSha256(), 0, subHeaderHashPtr, subHeaderCapturePtr));
        zoneLoader.AddLoadingStep(step::CreateStepRemoveProcessor(subHeaderCapturePtr));

        // Skip the rest of the first chunk
        zoneLoader.AddLoadingStep(step::CreateStepSkipBytes(ZoneConstants::AUTHED_CHUNK_SIZE - sizeof(IW5::DB_AuthHeader)));

        zoneLoader.AddLoadingStep(step::CreateStepAddProcessor(
            processor::CreateProcessorAuthedBlocks(ZoneConstants::AUTHED_CHUNK_COUNT_PER_GROUP,
                                                   ZoneConstants::AUTHED_CHUNK_SIZE,
                                                   static_cast<unsigned>(std::extent_v<decltype(IW5::DB_AuthSubHeader::masterBlockHashes)>),
                                                   cryptography::CreateSha256(),
                                                   masterBlockHashesPtr)));
    }
} // namespace

std::optional<ZoneLoaderInspectionResult> ZoneLoaderFactory::InspectZoneHeader(ZoneDataPeeking& filePeek) const
{
    const auto& header = filePeek.PeekStruct<ZoneHeader>();

    // The Xbox 360 build stores its version big-endian; the PC build uses version 1 little-endian.
    if (endianness::FromBigEndian(header.m_version) != ZoneConstants::ZONE_VERSION)
        return std::nullopt;

    if (!memcmp(header.m_magic, ZoneConstants::MAGIC_SIGNED_INFINITY_WARD, std::char_traits<char>::length(ZoneConstants::MAGIC_SIGNED_INFINITY_WARD)))
    {
        return ZoneLoaderInspectionResult{
            .m_game_id = GameId::IW5XENON,
            .m_endianness = GameEndianness::BE,
            .m_word_size = GameWordSize::ARCH_32,
            .m_platform = GamePlatform::XBOX,
            .m_is_official = true,
            .m_is_signed = true,
            .m_is_encrypted = false,
        };
    }

    if (!memcmp(header.m_magic, ZoneConstants::MAGIC_UNSIGNED, std::char_traits<char>::length(ZoneConstants::MAGIC_UNSIGNED)))
    {
        return ZoneLoaderInspectionResult{
            .m_game_id = GameId::IW5XENON,
            .m_endianness = GameEndianness::BE,
            .m_word_size = GameWordSize::ARCH_32,
            .m_platform = GamePlatform::XBOX,
            .m_is_official = false,
            .m_is_signed = false,
            .m_is_encrypted = false,
        };
    }

    return std::nullopt;
}

std::unique_ptr<ZoneLoader> ZoneLoaderFactory::CreateLoaderForHeader(ZoneDataPeeking& filePeek,
                                                                     const std::string& fileName,
                                                                     std::optional<std::unique_ptr<ProgressCallback>> progressCallback) const
{
    const auto inspectResult = InspectZoneHeader(filePeek);
    if (!inspectResult)
        return nullptr;

    // Create new zone
    auto zone = std::make_unique<Zone>(fileName, 0, GameId::IW5XENON, inspectResult->m_platform);
    auto* zonePtr = zone.get();
    zone->m_language = GameLanguage::LANGUAGE_NONE;

    // Loading-time state shared by the image header step and the content loader
    auto loadContext = std::make_shared<LoadContext>();

    // File is supported. Now setup all required steps for loading this file.
    auto zoneLoader = std::make_unique<ZoneLoader>(std::move(zone));

    SetupBlock(*zoneLoader);

    // Skip the initial header that we peeked at before
    zoneLoader->AddLoadingStep(step::CreateStepSkipBytes(sizeof(ZoneHeader)));

    // Skip unknown 1 byte field that the game ignores as well
    zoneLoader->AddLoadingStep(step::CreateStepSkipBytes(1));

    zoneLoader->AddLoadingStep(std::make_unique<StepReadBuildTime>(zonePtr));

    // Xbox fastfiles have an additional header of all streamed images outside the zone data.
    // Its language flags decide how many SoundFile variants each alias carries, and its
    // records belong to the streamed images in load order, so keep both.
    zoneLoader->AddLoadingStep(step::CreateStepReadZoneImageHeaders(
        [loadContext, zonePtr](ZoneImageHeaders&& headers)
        {
            // IW5 language bit = 1 << (GameLanguage - 1); the zone takes its lowest language, which is
            // what a zone definition declares with ">language,<name>".
            const auto languageBits = headers.languageFlags & 0x7FFFu;
            if (languageBits != 0u)
                zonePtr->m_language = static_cast<GameLanguage>(std::countr_zero(languageBits) + 1);
            loadContext->m_file_language_context.emplace(headers.languageFlags);
            loadContext->m_image_stream_count = headers.imageCount;
            loadContext->m_image_stream_languages = static_cast<unsigned>(std::popcount(headers.languageFlags & 0x7FFFu));
            loadContext->m_image_stream_table = std::move(headers.records);
            loadContext->m_image_stream_tail = headers.tail;
        }));

    // Add steps for loading the auth header which also contain the signature of the zone if it is signed.
    AddAuthHeaderSteps(*inspectResult, *zoneLoader, fileName);

    // Zone data is a single XMemCompress LZX stream instead of zlib
    zoneLoader->AddLoadingStep(step::CreateStepAddProcessor(processor::CreateProcessorLzx(ZoneConstants::LZX_WINDOW_BITS)));

    // Start of the XFile struct (big-endian sizes)
    zoneLoader->AddLoadingStep(step::CreateStepLoadZoneSizes(GameEndianness::BE));
    zoneLoader->AddLoadingStep(step::CreateStepAllocXBlocks(GameEndianness::BE));

    // Start of the zone content
    zoneLoader->AddLoadingStep(step::CreateStepLoadZoneContent(
        [zonePtr, loadContext](ZoneInputStream& stream)
        {
            return std::make_unique<ContentLoader>(*zonePtr, stream, *loadContext);
        },
        32u,
        ZoneConstants::OFFSET_BLOCK_BIT_COUNT,
        ZoneConstants::INSERT_BLOCK,
        zonePtr->Memory(),
        std::move(progressCallback)));

    return zoneLoader;
}
