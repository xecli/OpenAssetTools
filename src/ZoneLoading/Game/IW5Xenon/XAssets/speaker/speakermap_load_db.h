#pragma once
#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Loading/ContentLoaderBase.h"

namespace IW5Xenon
{
    class Loader_SpeakerMap final : public ContentLoaderBase
    {
    public:
        Loader_SpeakerMap(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        void Load(SpeakerMap** value);

    private:
        LoadContext& m_context;
    };
} // namespace IW5Xenon
