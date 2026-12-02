#pragma once

#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier::SoundObject
{
    using ZUpdaterCallback = void (ZUpdater::*)();
    // PC event calls store a single-inheritance member-function pointer in one x86 word.
    static_assert(sizeof(ZUpdaterCallback) == sizeof(void*));

    class ZUpdaterEventCall
    {
    public:
        ZUpdaterEventCall(ZUpdater* object, ZUpdaterCallback callback, bool priority = false);
        // PC 0x785EA8 has Invoke/Clone/MatchesObject/MatchesCallback, no virtual destructor slot.
        virtual void Invoke(void* argument);
        virtual ZUpdaterEventCall* Clone() const;
        virtual bool MatchesObject(const ZUpdater* object) const;
        virtual bool MatchesCallback(ZUpdaterCallback callback) const;

        bool m_Priority;
        RE_ADD_PADDING(3);
        ZUpdater* m_Object;
        ZUpdaterCallback m_Callback;
    };
    RE_VERIFY_OFFSET(ZUpdaterEventCall, m_Priority, 0x4);
    RE_VERIFY_OFFSET(ZUpdaterEventCall, m_Object, 0x8);
    RE_VERIFY_OFFSET(ZUpdaterEventCall, m_Callback, 0xC);
    RE_VERIFY_SIZE(ZUpdaterEventCall, 0x10);

    // Typed PC ZStructEvent<IAudioControllerType::ZUpdater, void> slice, singleton 0x9122B8.
    class ZUpdaterRegistry
    {
    public:
        ZUpdaterRegistry();
        ~ZUpdaterRegistry();
        ZUpdaterRegistry(const ZUpdaterRegistry&) = delete;
        ZUpdaterRegistry& operator=(const ZUpdaterRegistry&) = delete;

        static ZUpdaterRegistry& Instance();
        ZUpdaterEventCall* Register(ZUpdater* object, ZUpdaterCallback callback, bool priority = false);
        bool Unregister(const ZUpdater* object);
        bool Contains(const ZUpdater* object) const;
        void Invoke(void* argument = nullptr);
        void Compact();
        void Clear();

        ZStackArray<1024, ZUpdaterEventCall*> m_Calls;
        bool m_Enabled;
        bool m_PriorityAdded;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_OFFSET(ZUpdaterRegistry, m_Calls, 0x0);
    RE_VERIFY_OFFSET(ZUpdaterRegistry, m_Enabled, 0x1004);
    RE_VERIFY_OFFSET(ZUpdaterRegistry, m_PriorityAdded, 0x1005);
    RE_VERIFY_SIZE(ZUpdaterRegistry, 0x1008);
}
