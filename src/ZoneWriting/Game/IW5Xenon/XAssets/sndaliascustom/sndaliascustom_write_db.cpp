#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>
#include <typeindex>
#include <typeinfo>

using namespace IW5Xenon;

// ============================================================
// Weapon attachments. Mirrors Loader_WeaponAttachment: a 0xA4 root kept as
// source bytes, model pointer arrays (reusable by alias), then each child
// record inline (aligned as the loader allocates it) with its own pointers.
// ============================================================

// TU24 SndAliasCustom slot: 0, an inline 4-byte name record + XString, or an
// alias to an earlier name record (the loader registers each record).
void ContentWriter::WriteSndAliasCustom(const SoundAliasCustom& value, ZoneOutputOffset slot)
{
    if (value.name)
        WriteSoundNameRecord(value.name, value.name->soundName, slot);
}

// Writes a sound alias name record (a 4-byte record holding the sound name) or points the slot at the record written
// before for the same sound name, whichever asset type held it.
bool ContentWriter::WriteSoundNameRecord(const void* record, const char* const& soundName, ZoneOutputOffset slot)
{
    if (soundName)
        record = m_sound_name_records.emplace(soundName, record).first->second;

    auto* key = const_cast<void*>(record);
    if (!m_stream->ReusableShouldWrite(key, slot, 4u, std::type_index(typeid(WeaponSoundAliasName))))
        return false;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(key, 4u, 1u, 4u, std::type_index(typeid(WeaponSoundAliasName)));
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(4u);
    std::memset(fill.Offset().Offset(), 0, 4u);
    varXString = const_cast<const char**>(&soundName);
    varXStringWritten = fill.Offset();
    WriteXString(false);
    return true;
}
