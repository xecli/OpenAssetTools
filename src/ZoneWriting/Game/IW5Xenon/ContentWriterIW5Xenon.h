#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Writing/ContentWriterBase.h"
#include "Writing/IContentWritingEntryPoint.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace IW5Xenon
{
    // Reuse keys: one byte of a shared model/surface/world buffer, and one shader
    // literal (float[4]). Distinct types keep their reuse ranges apart.
    struct SharedBufferByte
    {
        uint8_t value;
    };

    struct LiteralConstant
    {
        float value[4];
    };

    class ContentWriter final : public ContentWriterBase, public IContentWritingEntryPoint
    {
    public:
        explicit ContentWriter(const Zone& zone);

        // Streamed images in the order they were written inline; the header step emits
        // their streamed-image table records in this order.
        [[nodiscard]] const std::vector<const Image*>& StreamedImages() const
        {
            return m_streamed_images;
        }

        void WriteContent(ZoneOutputStream& stream) override;

        // The used size of the CALLBACK block after the game takes size bytes with the given alignment from it.
        [[nodiscard]] static size_t CallbackRequest(size_t used, size_t size, size_t alignment);
        // The used size of the CALLBACK block after the game creates the D3D vertex declarations of a declaration.
        [[nodiscard]] static size_t CallbackVertexDeclaration(size_t used, const VertexDeclaration& declaration);

    private:
        void CreateXAssetList(IW5::XAssetList& xAssetList, MemoryManager& memory) const;
        void IndexZoneAssets();
        void* ResolveZoneAsset(void* ptr, int type, const char* name) const;

        // While an asset taken from another zone is written, its script strings are written through that zone's table.
        class AssetZoneScope
        {
        public:
            AssetZoneScope(ContentWriter& writer, const void* asset);
            ~AssetZoneScope();
            AssetZoneScope(const AssetZoneScope& other) = delete;
            AssetZoneScope(AssetZoneScope&& other) noexcept = delete;
            AssetZoneScope& operator=(const AssetZoneScope& other) = delete;
            AssetZoneScope& operator=(AssetZoneScope&& other) noexcept = delete;

        private:
            ContentWriter& m_writer;
            const Zone* m_previous;
        };

        [[nodiscard]] IW5::ScriptString ZoneScriptString(IW5::ScriptString value) const;
        void WriteZoneScriptStrings(void* dest, size_t count) const;
        void ReserveCallbackBlock();
        void CallbackAlloc(size_t size, size_t alignment);
        void CallbackAllocVertexDeclaration(const VertexDeclaration& declaration);
        void WriteXString(bool atStreamStart);
        void WriteScriptStringList(bool atStreamStart);
        void WriteXAsset(bool atStreamStart);
        void WriteXAssetArray(bool atStreamStart, size_t count);

        void WriteBigEndianXStringArray(bool atStreamStart, size_t count);

        void WriteSurfaceBuffer(uint8_t* data, size_t count, size_t stride, unsigned alignment);
        void WriteSurfaceChildren(XSurface& surface, ZoneOutputOffset surfOffset);
        void WriteSoundFiles(SoundFile* files, unsigned variantCount, ZoneOutputOffset ptrWritten);
        void WriteSpeakerMap(SpeakerMap* speakers, ZoneOutputOffset ptrWritten);
        void WriteMapTriggers(const IW5::MapTriggers& triggers, ZoneOutputOffset rootOffset, size_t baseOffset);
        void WriteStructuredDataDef(IW5::StructuredDataDef& def);
        void WriteStructuredDataEnum(IW5::StructuredDataEnum& e);
        void WriteStructuredDataStruct(IW5::StructuredDataStruct& s);

        void WriteClipInfo(const ClipInfo& info, ZoneOutputOffset wireOff);
        void MarkClipInfoFollowing(ZoneOutputOffset ptrWritten);
        void RejectTempClipInfoSelfReferences(const ClipInfo& info, const char* clipMapName) const;
        void WriteTempClipInfo(ClipInfo* info, ZoneOutputOffset ptrWritten, const char* clipMapName);
        void WriteBlockClipInfo(ClipInfo* info, ZoneOutputOffset ptrWritten);
        void WriteClipMapPlaneRef(ClipMapPlane* plane, ZoneOutputOffset ptrWritten);
        void* WriteSharedBuffer(uint8_t* data, size_t bytes, unsigned alignment, ZoneOutputOffset ptrWritten);
        uint8_t* FirstEqualSurfaceBuffer(unsigned kind, uint8_t* data, size_t bytes);
        void WriteMenuString(const char* const& value, ZoneOutputOffset ptrWritten);
        void WriteWindowChildren(const IW5::windowDef_t& window, ZoneOutputOffset windowOffset);
        void WriteStatementPtr(IW5::Statement_s* statement, ZoneOutputOffset ptrWritten);
        void WriteSupportingData(IW5::ExpressionSupportingData& data, ZoneOutputOffset ptrWritten);
        void WriteEventHandlerSet(const IW5::MenuEventHandlerSet& set, ZoneOutputOffset ptrWritten);
        void WriteEventHandlerSetPtr(const IW5::MenuEventHandlerSet* set, ZoneOutputOffset ptrWritten);
        void WriteItemKeyHandler(const IW5::ItemKeyHandler& handler, ZoneOutputOffset ptrWritten);
        void WriteMenuData(const IW5::menuData_t& data, ZoneOutputOffset ptrWritten);
        void WriteItemTypeData(const IW5::itemDef_s& item, ZoneOutputOffset ptrWritten);
        void WriteItemDef(const IW5::itemDef_s& item, const IW5::menuDef_t& menu, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_MenuDef(IW5::menuDef_t* ptr, ZoneOutputOffset ptrWritten);
        void WriteSndAliasCustom(const SoundAliasCustom& value, ZoneOutputOffset slot);
        bool WriteSoundNameRecord(const void* record, const char* const& soundName, ZoneOutputOffset slot);
        void WriteModelPointerArray(XModel** models, size_t count, ZoneOutputOffset slot);
        void WriteWeaponStringArray(const char** values, size_t count, ZoneOutputOffset slot);
        void WriteWeaponScriptStringArray(IW5::ScriptString* values, size_t count, ZoneOutputOffset slot);
        void WriteWeaponFloatArray(float* values, size_t count, ZoneOutputOffset slot);
        void WriteWeaponVec2Array(IW5::vec2_t* values, size_t count, ZoneOutputOffset slot);
        void WriteWeaponSoundAlias(const WeaponSoundAlias& alias, ZoneOutputOffset slot);
        void WriteWeaponSoundAliasArray(WeaponSoundAlias* aliases, size_t count, ZoneOutputOffset slot);
        void WriteWeaponAttachmentArray(WeaponAttachment** attachments, size_t count, ZoneOutputOffset slot);
        void WriteWeaponDef(WeaponCompleteDef& complete, WeaponDef& weapon);
        void WriteClipMapStageTrigger(const ClipMapTriggers& triggers, ZoneOutputOffset wireOff);

        void WriteAsset_PhysPreset(IW5::PhysPreset* asset);
        void WriteAsset_PhysCollmap(PhysCollmap* asset);
        void WriteAsset_XAnimParts(XAnimParts* asset);
        void WriteAsset_XModelSurfs(XModelSurfs* asset);
        void WriteAsset_XModel(XModel* asset);
        void WriteAsset_Material(Material* asset);
        void WriteAsset_PixelShader(PixelShader* asset);
        void WriteAsset_TechniqueSet(TechniqueSet* asset);
        void WriteAsset_Image(Image* asset);
        void WriteAsset_Sound(Sound* asset);
        void WriteAsset_SoundCurve(SoundCurve* asset);
        void WriteAsset_LoadedSound(LoadedSound* asset);
        void WriteAsset_ClipMap(ClipMap* asset);
        void WriteAsset_ComWorld(ComWorld* asset);
        void WriteAsset_GlassWorld(GlassWorld* asset);
        void WriteAsset_PathData(IW5::PathData* asset);
        void WriteAsset_MapEnts(IW5::MapEnts* asset);
        void WriteAsset_FxWorld(FxWorld* asset);
        void WriteAsset_GfxWorld(GfxWorld* asset);
        void WriteAsset_LightDef(LightDef* asset);
        void WriteAsset_Font(Font* asset);
        void WriteAsset_MenuList(IW5::MenuList* asset);
        void WriteAsset_MenuDef(IW5::menuDef_t* asset);
        void WriteAsset_WeaponAttachment(WeaponAttachment* asset);
        void WriteAsset_WeaponCompleteDef(WeaponCompleteDef* asset);
        void WriteAsset_FxEffectDef(FxEffectDef* asset);
        void WriteAsset_FxImpactTable(FxImpactTable* asset);
        void WriteAsset_SurfaceFxTable(SurfaceFxTable* asset);
        void WriteAsset_VehicleTrack(IW5::VehicleTrack* asset);
        template<typename T> void WriteBE16Array(const T* values, size_t count);
        template<typename T> void WriteBE32Array(const T* values, size_t count);
        void WriteXAnimDeltaIndices(const void* indices, size_t count, bool wide);
        void WriteXAnimDeltaPart(const XAnimParts& asset, ZoneOutputOffset slot);
        void WriteVehicleTrackSegmentRecord(const IW5::VehicleTrackSegment& segment, uint8_t* wire);
        void WriteVehicleTrackSegmentBody(IW5::VehicleTrackSegment& segment, ZoneOutputOffset record);
        void WriteVehicleTrackBranches(IW5::VehicleTrackSegment** branches, unsigned count, ZoneOutputOffset slot);
        void WriteAsset_SndDriverGlobals(SndDriverGlobals* asset);
        void WriteAsset_TracerDef(TracerDef* asset);
        void WriteAsset_Vehicle(Vehicle* asset);
        void WriteAsset_StructuredDataDefSet(IW5::StructuredDataDefSet* asset);
        void WriteAsset_AddonMapEnts(AddonMapEnts* asset);

        void WriteAssetPtr_Material(Material* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_Image(Image* ptr, ZoneOutputOffset ptrWritten);
        void WriteMaterialWater(Water* water, ZoneOutputOffset slot);
        void WriteAssetPtr_WeaponAttachment(WeaponAttachment* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_TechniqueSet(TechniqueSet* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_PixelShader(PixelShader* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_VertexShader(VertexShader* ptr, ZoneOutputOffset ptrWritten);
        void WriteInlineVertexShader(VertexShader* ptr, ZoneOutputOffset ptrWritten);
        void WriteInlinePixelShader(PixelShader* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_PhysPreset(IW5::PhysPreset* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_PhysCollmap(PhysCollmap* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_XModel(XModel* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_XModelSurfs(XModelSurfs* ptr, ZoneOutputOffset ptrWritten);
        void WriteFxVisual(FxVisual& visual, ZoneOutputOffset ptrWritten, unsigned type);
        void WriteFxElement(FxElement& e, ZoneOutputOffset ewire);
        void WriteAssetPtr_FxEffectDef(FxEffectDef* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_Sound(Sound* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_SoundCurve(SoundCurve* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_LoadedSound(LoadedSound* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_LightDef(LightDef* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_TracerDef(TracerDef* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_WeaponCompleteDef(WeaponCompleteDef* ptr, ZoneOutputOffset ptrWritten);
        void WriteAssetPtr_MapEnts(IW5::MapEnts* ptr, ZoneOutputOffset ptrWritten);

        IW5::XAssetList* varXAssetList;
        IW5::XAsset* varXAsset;
        IW5::ScriptStringList* varScriptStringList;

        ZoneOutputOffset varXAssetListWritten;
        ZoneOutputOffset varXAssetWritten;
        ZoneOutputOffset varScriptStringListWritten;

        // Top-level zone assets by (type, name without the reference comma). Sub-asset
        // pointers are redirected to these so a shared asset is written once and aliased.
        std::unordered_map<std::string, void*> m_zone_assets[ASSET_TYPE_COUNT];

        // Each string value written, mapped to the string that is written for it: the game's linker writes a value once.
        std::unordered_map<std::string, const char*> m_string_values;

        // The first sound alias name record written for each sound name: the game's linker writes the record of a sound
        // name once, for weapons, attachments and vehicles alike.
        std::unordered_map<std::string, const void*> m_sound_name_records;

        // The first surface vertex and triangle buffers of each content: the game's linker stores equal vertex or triangle
        // buffers of the zone's surfaces once (blend buffers are stored per surface).
        std::unordered_map<std::string_view, uint8_t*> m_surface_buffers[2];
        bool m_writing_script_strings = false;

        // The zone each asset of this zone was loaded from, and the one of the asset being written when that is another zone.
        std::unordered_map<const void*, const Zone*> m_asset_zones;
        const Zone* m_script_string_zone = nullptr;

        // CALLBACK memory the game takes while this zone loads, replayed in load order (see ReserveCallbackBlock).
        size_t m_callback_size = 0;
        std::vector<const Image*> m_streamed_images;
        bool m_clip_info_in_temp = false;
    };
} // namespace IW5Xenon
