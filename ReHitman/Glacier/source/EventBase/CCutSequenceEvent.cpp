#include <Glacier/EventBase/CCutSequenceEvent.h>
#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <string.h>

namespace Glacier
{
    namespace
    {
        template <class T>
        bool IsDerivedFrom(const ZBaseGeom* object)
        {
            return object->GetGeom() ? object->GetGeom()->IsDerivedFrom<T>() : object->IsDerivedFromStdObj(T::m_Id);
        }

        ZBaseGeom* ResolveGroup(ZBaseGeom* object)
        {
            if (!object || !IsDerivedFrom<ZGROUP>(object))
                return object;

            auto* group = static_cast<ZGROUP*>(object->GetGeom());
            for (auto* child = group->LastChild(); ForNotGroupsCheck(child); child = child->GetPrev())
            {
                if (IsDerivedFrom<ZIKLNKOBJ>(child))
                    return child;
            }
            return object;
        }

        ZBaseGeom* FindNamedObject(REFTAB* objects, const char* name, bool rejectTemplates)
        {
            ZBaseGeom* result = nullptr;
            if (objects)
            {
                for (ZREF reference : *objects)
                {
                    auto* object = ZBaseGeom::RefToPtr(reference);
                    if (object && !_stricmp(name, object->Name()) &&
                        (!rejectTemplates || !(object->Control() & 0x400)))
                        result = object;
                }
            }
            return result;
        }

        RTP::ZDataProperty<int32_t> TimeProperty{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(CCutSequenceEvent, m_iTime),
        };
    }

    ZEventBase::EEventPriority CCutSequenceEvent::GetEventPriority()
    {
        return PRIORITY_AboveNormal;
    }

    int32_t CCutSequenceEvent::GetTime()
    {
        return m_iTime;
    }

    void CCutSequenceEvent::SetTime(int32_t time)
    {
        m_iTime = time;
    }

    void CCutSequenceEvent::Init2()
    {
        ZASSERT(m_pBaseGeom);
        auto* list = static_cast<CCutSequenceList*>(m_pBaseGeom->FindEvent("CutSequenceList"));
        if (!list)
        {
            Remove();
            return;
        }
        if (m_iTime >= 0)
            list->AddEvent(this);

        int reference = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCutSequenceObjects", &reference);
        m_pCutSequenceObjects = static_cast<ZLIST*>(ZGEOM::RefToPtr(reference));
    }

    ZBaseGeom* CCutSequenceEvent::FindObjectByName(REFTAB* objects, REFTAB* secondaryObjects, const char* name)
    {
        auto* result = FindNamedObject(objects, name, false);
        if (!result)
            result = FindNamedObject(secondaryObjects, name, true);
        if (!result && m_pCutSequenceObjects && m_pCutSequenceObjects->m_pZList)
            result = FindNamedObject(m_pCutSequenceObjects->m_pZList, name, true);
        return ResolveGroup(result);
    }

    ZBaseGeom* CCutSequenceEvent::FindObjectByRef(REFTAB* objects, ZREF reference)
    {
        ZBaseGeom* result = nullptr;
        if (objects)
        {
            RefRun run;
            objects->RunInitNxtRef(&run);
            while (auto* entry = reinterpret_cast<CCutSequenceList::ObjectRecord*>(objects->RunNxtRefPtr(&run)))
            {
                if (entry->m_Data.m_Original == reference)
                {
                    result = ZBaseGeom::RefToPtr(entry->m_Ref);
                    if (result)
                        break;
                }
            }
        }

        auto* original = ZBaseGeom::RefToPtr(reference);
        if (!result && original && objects)
        {
            auto* parent = original->Parent();
            RefRun run;
            objects->RunInitNxtRef(&run);
            while (auto* entry = reinterpret_cast<CCutSequenceList::ObjectRecord*>(objects->RunNxtRefPtr(&run)))
            {
                if ((parent ? parent->GetRef() : 0) == entry->m_Data.m_Original)
                {
                    auto* group = static_cast<ZGROUP*>(ZGEOM::RefToPtr(entry->m_Ref));
                    result = group->FirstChild();
                    if (result)
                        break;
                }
            }
        }
        if (!result)
            result = original;

        if (m_pCutSequenceObjects && result && (result->Control() & 0x400) && m_pCutSequenceObjects->m_pZList)
        {
            for (ZREF candidateRef : *m_pCutSequenceObjects->m_pZList)
            {
                auto* candidate = ZBaseGeom::RefToPtr(candidateRef);
                if (candidate && !_stricmp(result->Name(), candidate->Name()))
                {
                    result = candidate;
                    break;
                }
                if (IsDerivedFrom<ZLNKOBJ>(result) &&
                    !_stricmp(result->ParentGroup()->m_baseGeom->Name(), candidate->Name()))
                {
                    result = candidate;
                    break;
                }
            }
        }
        return ResolveGroup(result);
    }

    STATIC_CLASS_VAR_IMPL(CCutSequenceEvent, RTP::ZPropertyInfo, Info, 0x0081485C,
        (RTP::ZPropertyInfo{TimeProperty, &ZEventBase::Info, nullptr}));
}
