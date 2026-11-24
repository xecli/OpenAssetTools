#include "LoaderLocalizeIW5Xenon.h"

#include "Localize/CommonLocalizeLoader.h"
#include "Localize/LocalizeCommon.h"
#include "Localize/Parsing/LocalizeFileReader.h"

#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class LocalizeLoader final : public AssetCreator<AssetLocalize>, public CommonLocalizeLoader
    {
    public:
        LocalizeLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : CommonLocalizeLoader(searchPath, zone),
              m_memory(memory),
              m_search_path(searchPath),
              m_zone(zone)
        {
        }

        // A name is a string file whose entries are all created, or one entry of the zone's own string file: a zone
        // definition dumped from a fastfile names each entry where the fastfile lists it.
        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            auto result = CreateLocalizeAsset(assetName, context);
            if (result.HasTakenAction())
                return result;

            if (!m_zone_entries)
                ReadZoneEntries();
            const auto entry = m_zone_entries->find(assetName);
            if (entry == m_zone_entries->end())
                return AssetCreationResult::NoAction();

            return CreateAssetFromCommonAsset(entry->second, context);
        }

    protected:
        AssetCreationResult CreateAssetFromCommonAsset(const CommonLocalizeEntry& localizeEntry, AssetCreationContext& context) override
        {
            auto* asset = m_memory.Alloc<IW5::LocalizeEntry>();
            asset->name = m_memory.Dup(localizeEntry.m_key.c_str());
            asset->value = m_memory.Dup(localizeEntry.m_value.c_str());

            return AssetCreationResult::Success(context.AddAsset<AssetLocalize>(localizeEntry.m_key, asset));
        }

    private:
        class AcceptAllKeys final : public ::ILocalizeFileDuplicationChecker
        {
        public:
            bool CheckLocalizeEntryForDuplicates(const std::string& key) override
            {
                return m_keys.emplace(key).second;
            }

        private:
            std::unordered_set<std::string> m_keys;
        };

        void ReadZoneEntries()
        {
            m_zone_entries.emplace();
            const auto fileName = std::format("{}/localizedstrings/{}.str", LocalizeCommon::GetNameOfLanguage(m_zone.m_language), m_zone.m_name);
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return;

            AcceptAllKeys keys;
            LocalizeFileReader reader(*file.m_stream, fileName, m_zone.m_language, keys);
            std::vector<CommonLocalizeEntry> entries;
            if (!reader.ReadLocalizeFile(entries))
                return;
            for (auto& entry : entries)
                m_zone_entries->emplace(entry.m_key, std::move(entry));
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        Zone& m_zone;
        std::optional<std::unordered_map<std::string, CommonLocalizeEntry>> m_zone_entries;
    };
} // namespace

namespace localize
{
    std::unique_ptr<AssetCreator<AssetLocalize>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<LocalizeLoader>(memory, searchPath, zone);
    }
} // namespace localize
