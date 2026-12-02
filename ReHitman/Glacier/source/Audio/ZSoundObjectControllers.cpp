#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Audio/ZUpdaterRegistry.h>
#include <Glacier/ZUniAssert.h>

#include <Glacier/ZUniMemory.h>

namespace Glacier::SoundObject
{
    // PC 0x9AD7B0, changed only by enabled updater construction/toggling/destruction.
    static int32_t s_EnabledUpdaterCount = 0;

    // PC 0x5A7C10 (allocation 0x5A7C50 proves 0x18 bytes).
    ZUpdater::ZUpdater()
        : m_Values{nullptr, nullptr, nullptr}, m_Type(0), m_Enabled(true)
    {
        ZUpdaterRegistry::Instance().Register(this, &ZUpdater::Update);
        ++s_EnabledUpdaterCount;
    }

    // PC 0x5A7EB0: disabled instances were already unregistered by SetEnabled.
    ZUpdater::~ZUpdater()
    {
        if (m_Enabled)
        {
            m_Enabled = false;
            ZUpdaterRegistry::Instance().Unregister(this);
            --s_EnabledUpdaterCount;
        }
    }

    // These four base implementations are the actual shared no-op body 0x4715C0 in PC 0x7864CC.
    void ZUpdater::PreInit() {}
    void ZUpdater::Init() {}
    void ZUpdater::Update() {}
    void ZUpdater::End() {}

    // PC 0x5A7B10, including its no-change branch and counter updates.
    void ZUpdater::SetEnabled(bool enabled)
    {
        if (m_Enabled == enabled)
            return;
        m_Enabled = enabled;
        if (enabled)
        {
            ZUpdaterRegistry::Instance().Register(this, &ZUpdater::Update);
            ++s_EnabledUpdaterCount;
        }
        else
        {
            ZUpdaterRegistry::Instance().Unregister(this);
            --s_EnabledUpdaterCount;
        }
    }

    int32_t ZUpdater::EnabledCount()
    {
        return s_EnabledUpdaterCount;
    }

    ZUpdaterEventCall::ZUpdaterEventCall(ZUpdater* object, ZUpdaterCallback callback, bool priority)
        : m_Priority(priority), m_Object(object), m_Callback(callback)
    {
    }

    // PC 0x5A5B40 calls the stored member pointer with the stored owner in ECX.
    void ZUpdaterEventCall::Invoke(void*)
    {
        if (m_Callback != nullptr)
            (m_Object->*m_Callback)();
    }

    // PC 0x5A5C50 copies priority/owner/callback into a new 0x10-byte call object.
    ZUpdaterEventCall* ZUpdaterEventCall::Clone() const
    {
        return ZUniMemory::New<ZUpdaterEventCall>(m_Object, m_Callback, m_Priority);
    }

    bool ZUpdaterEventCall::MatchesObject(const ZUpdater* object) const
    {
        return m_Object == object; // PC 0x60D020
    }

    bool ZUpdaterEventCall::MatchesCallback(ZUpdaterCallback callback) const
    {
        return m_Callback == callback; // PC 0x5A5B50
    }

    ZUpdaterRegistry::ZUpdaterRegistry() : m_Enabled(true), m_PriorityAdded(false)
    {
        // PC 0x4C4670: stack-array count constructor, enabled at 0x1004, priority flag at 0x1005.
    }

    ZUpdaterRegistry::~ZUpdaterRegistry()
    {
        Clear(); // PC 0x4FA340 / atexit 0x74BFB0
    }

    ZUpdaterRegistry& ZUpdaterRegistry::Instance()
    {
        static ZUpdaterRegistry registry;
        return registry;
    }

    // PC 0x5A5DE0: reject a null owner or duplicate owner/callback pair.
    ZUpdaterEventCall* ZUpdaterRegistry::Register(ZUpdater* object, ZUpdaterCallback callback, bool priority)
    {
        if (object == nullptr)
            return nullptr;
        for (uint32_t i = 0; i < m_Calls.Count(); ++i)
        {
            auto* call = m_Calls.m_Array[i];
            if (call != nullptr && call->MatchesObject(object) && call->MatchesCallback(callback))
                return nullptr;
        }
        auto* call = ZUniMemory::New<ZUpdaterEventCall>(object, callback, priority);
        if (priority)
        {
            m_PriorityAdded = true;
            ZASSERT(m_Calls.Count() < m_Calls.TotalNrEntries());
            // PC 0x5A5B70 is order-preserving insertion at index zero.
            for (uint32_t i = m_Calls.Count(); i > 0; --i)
                m_Calls.m_Array[i] = m_Calls.m_Array[i - 1];
            m_Calls.m_Array[0] = call;
            ++m_Calls.m_lNrEntries;
        }
        else if (m_Calls.Count() < m_Calls.TotalNrEntries())
            m_Calls.Push(call);
        // At ordinary capacity PC returns the allocated call without storing it; ownership remains with caller.
        return call;
    }

    // PC 0x5A5C00 intentionally preserves count and null holes until Compact/Invoke.
    bool ZUpdaterRegistry::Unregister(const ZUpdater* object)
    {
        bool removed = false;
        for (uint32_t i = 0; i < m_Calls.Count(); ++i)
        {
            auto*& call = m_Calls.m_Array[i];
            if (call != nullptr && call->MatchesObject(object))
            {
                ZUniMemory::Delete(call);
                call = nullptr;
                removed = true;
            }
        }
        return removed;
    }

    bool ZUpdaterRegistry::Contains(const ZUpdater* object) const
    {
        for (uint32_t i = 0; i < m_Calls.Count(); ++i)
        {
            auto* call = m_Calls.m_Array[i];
            if (call != nullptr && call->MatchesObject(object))
                return true;
        }
        return false;
    }

    // PC 0x4CA070 compacts null entries without reordering surviving calls.
    void ZUpdaterRegistry::Compact()
    {
        uint32_t write = 0;
        const uint32_t count = m_Calls.Count();
        for (uint32_t read = 0; read < count; ++read)
        {
            if (auto* call = m_Calls.m_Array[read])
                m_Calls.m_Array[write++] = call;
        }
        m_Calls.m_lNrEntries = write;
    }

    // PC 0x4CA0F0: enabled gate, fixed dispatch end, priority-added interruption, post-call compaction.
    void ZUpdaterRegistry::Invoke(void* argument)
    {
        Compact();
        if (!m_Enabled)
            return;
        const uint32_t count = m_Calls.Count();
        m_PriorityAdded = false;
        for (uint32_t i = 0; i < count && !m_PriorityAdded && m_Enabled; ++i)
        {
            if (auto* call = m_Calls.m_Array[i])
            {
                call->Invoke(argument);
                // Invoke may unregister/delete the current call; re-read the slot, as PC does.
                if (auto* current = m_Calls.m_Array[i]; current != nullptr && current->m_Priority)
                    m_Calls.m_Array[i] = nullptr;
            }
        }
        m_PriorityAdded = false;
        Compact();
    }

    // PC scene/reset and registry destructor free call records, not updater owners.
    void ZUpdaterRegistry::Clear()
    {
        for (uint32_t i = 0; i < m_Calls.Count(); ++i)
            ZUniMemory::Delete(m_Calls.m_Array[i]);
        m_Calls.Clear();
    }

    ZControllers::ZControllers() = default;

    ZControllers::~ZControllers()
    {
        Clear();
    }

    void ZControllers::Clear()
    {
        for (ZControllerOwner* owner : m_Controllers)
            m_RemoveThese.push_back(owner);
        m_Controllers.clear();

        for (ZControllerOwner* owner : m_RemoveThese)
        {
            if (!owner)
                continue;
            for (ZUpdater* updater : owner->m_Controllers)
                ZUniMemory::Delete(updater);
            ZUniMemory::Delete(owner);
        }
        m_RemoveThese.clear();
    }

    // PC 0x4C43A0 / 0x4C3D10 / 0x4486E0: virtual End only for enabled updaters.
    void ZControllers::EndEnabled()
    {
        const size_t ownerCount = m_Controllers.size();
        for (size_t i = 0; i < ownerCount; ++i)
        {
            if (auto* owner = m_Controllers[i])
            {
                const size_t updaterCount = owner->m_Controllers.size();
                for (size_t j = 0; j < updaterCount; ++j)
                {
                    if (auto* updater = owner->m_Controllers[j]; updater != nullptr && updater->m_Enabled)
                        updater->End();
                    if (owner->m_Controllers.size() != updaterCount)
                        break;
                }
            }
            if (m_Controllers.size() != ownerCount)
                break;
        }
        CollectRemoved();
    }

    // PC 0x4C43A0 / 0x4C3D10. Events may resize either vector or queue removals.
    void ZControllers::CallEvent(void (ZUpdater::*event)())
    {
        const size_t ownerCount = m_Controllers.size();
        for (size_t i = 0; i < ownerCount; ++i)
        {
            if (auto* owner = m_Controllers[i])
            {
                const size_t updaterCount = owner->m_Controllers.size();
                for (size_t j = 0; j < updaterCount; ++j)
                {
                    if (auto* updater = owner->m_Controllers[j]; updater && updater->m_Enabled)
                        (updater->*event)();
                    if (owner->m_Controllers.size() != updaterCount)
                        break;
                }
            }
            if (m_Controllers.size() != ownerCount)
                break;
        }
        CollectRemoved();
    }

    // PC 0x4C4130 / 0x4C40E0: group updaters by their packed audio owner.
    void ZControllers::Add(ZAudioTypeBase::ZPackedBase& packed, ZUpdater* updater)
    {
        for (auto* owner : m_Controllers)
        {
            if (owner && owner->m_pPackedAudioObject == &packed)
            {
                if (updater && updater->m_Type != 0)
                    owner->m_Controllers.push_back(updater);
                return;
            }
        }
        auto* owner = ZUniMemory::New<ZControllerOwner>();
        owner->m_pPackedAudioObject = &packed;
        if (updater && updater->m_Type != 0)
            owner->m_Controllers.push_back(updater);
        m_Controllers.push_back(owner);
    }

    // PC 0x4C4310: delete the deferred owners, then compact null owner slots.
    void ZControllers::CollectRemoved()
    {
        for (auto* owner : m_RemoveThese)
        {
            if (owner == nullptr)
                continue;
            for (auto* updater : owner->m_Controllers)
                ZUniMemory::Delete(updater);
            ZUniMemory::Delete(owner);
        }
        m_RemoveThese.clear();
        for (auto it = m_Controllers.begin(); it != m_Controllers.end();)
        {
            if (*it == nullptr)
                it = m_Controllers.erase(it);
            else
                ++it;
        }
    }

    // PC 0x4C4240 queues non-original owners; collection is deliberately deferred.
    void ZControllers::RemoveExcept(const ZAudioTypeBase::ZPackedBase& packed)
    {
        for (auto*& owner : m_Controllers)
        {
            if (owner != nullptr && owner->m_pPackedAudioObject != &packed)
            {
                m_RemoveThese.push_back(owner);
                owner = nullptr;
            }
        }
    }

    bool ZControllers::Exists(ZAudioTypeBase::ZPackedBase& _packed) const
    {
        for (const ZControllerOwner* owner : m_Controllers)
        {
            if (owner && owner->m_pPackedAudioObject == &_packed)
                return true;
        }
        return false;
    }
}
