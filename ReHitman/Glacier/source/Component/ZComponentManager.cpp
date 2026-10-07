#include <Glacier/Component/ZComponentManager.h>
#include <Glacier/Component/ZComponentManagerBase.h>
#include <Glacier/Component/ZComponentManagerProducer.h>
#include <Glacier/Component/ZGlobalComponentBase.h>
#include <Glacier/Component/ZRuntimeComponentBase.h>
#include <Glacier/Component/ZStandardComponentBase.h>


namespace Glacier
{
    // NOTE: ZComponentManagerBase's out-of-line methods are deliberately defined
    // here instead of a separate TU. Every component's InitializeComponent()
    // references ZComponentManagerBase::Add, which forces the linker to pull this
    // object file out of the static Glacier.lib. Without that reference nothing
    // would pull this TU (the producers below have internal linkage) and the
    // manager components would silently never register with
    // ZComponentGlobalList, leaving ZComponentManager<T>::m_pInstance null.
    ZComponentManagerBase::ZComponentManagerBase() = default;
    ZComponentManagerBase::~ZComponentManagerBase() = default;

    void ZComponentManagerBase::Add(ZComponentBase* pComponent)
    {
        if (m_pLast)
        {
            m_pLast->m_pNext = pComponent;
            pComponent->m_pPrev = m_pLast;
            m_pLast = pComponent;
        }
        else
        {
            m_pFirst = pComponent;
            m_pLast = pComponent;
        }
    }

    ZComponentBase* ZComponentManagerBase::Begin(CallDirection eDirection)
    {
        return eDirection == BACK ? m_pLast : m_pFirst;
    }

    ZComponentBase* ZComponentManagerBase::Next(ZComponentBase* pComponent, CallDirection eDirection)
    {
        return eDirection == BACK ? pComponent->m_pPrev : pComponent->m_pNext;
    }

#ifndef REHITMAN_TESTS
    namespace
    {
        // The original engine registers one manager component per component family,
        // under the family's own id: "ZGlobalComponentBase" (group 1, PC sub_425A00
        // mallocs ZComponentManager<ZGlobalComponentBase> and publishes its
        // m_pInstance), plus "ZRuntimeComponentBase"/"StandardComponent" (group 0).
        // Every component producer adds the inherited ComponentId() as a dependency,
        // so dependency sorting guarantees these managers exist before the first
        // component's InitializeComponent() calls ZComponentManager<T>::Instance().
        ZComponentManagerProducer<ZGlobalComponentBase> g_globalComponentBaseManagerProducer("");
        ZComponentManagerProducer<ZRuntimeComponentBase> g_runtimeComponentBaseManagerProducer("");
        ZComponentManagerProducer<ZStandardComponentBase> g_standardComponentBaseManagerProducer("");
    }
#endif
}
