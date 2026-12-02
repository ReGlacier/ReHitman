#include <Glacier/Geom/ZLIST.h>
#include <Glacier/System/ZSysInterface.h>
#include <SI/SI_Zlist.h>
#include <cstdio>


namespace Glacier
{
    namespace
    {
        ZLIST* ZlistResolve(ZREF rList)
        {
            auto* pList = ZGEOM::RefToPtr(rList);
            if (!pList)
            {
                ZERROR("ERROR: couldn't convert ref to list, in ZList.si, You are probably calling list functions, on something that's not a list or hasn't been initialized?");
                return nullptr;
            }
            if (!pList->IsDerivedFrom<ZLIST>())
            {
                ZERROR("ERROR: %s isn't derived from ZLIST", pList->Name());
                return nullptr;
            }
            return static_cast<ZLIST*>(pList);
        }
    }

    ZREF Zlist__Getrndref(ZREF rList)
    {
        auto* pZList = ZlistResolve(rList);
        if (!pZList)
        {
            return 0;
        }

        const int lCount = pZList->m_pZList->Count();
        if (lCount)
        {
            return pZList->m_pZList->GetRefNr(g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__) % lCount);
        }

        return 0;
    }

    int Zlist__Getcount(ZREF rList)
    {
        auto* pZList = ZlistResolve(rList);
        if (!pZList)
        {
            return 0;
        }

        return pZList->m_pZList->Count();
    }

    ZREF Zlist__Getref(ZREF rList, int index)
    {
        auto* pZList = ZlistResolve(rList);
        if (!pZList)
        {
            return 0;
        }

        if (index >= pZList->m_pZList->Count())
                    printf("WARNING: ZLIST::GetRef() overindexing, returning 0\n");
                return pZList->m_pZList->GetRefNr(index);
    }

    int Zlist__Getindex(ZREF rList, ZREF rItem)
    {
        auto* pZList = ZlistResolve(rList);
        if (!pZList)
        {
            return 0;
        }

        return pZList->m_pZList->GetIndex(rItem);
    }

    bool Zlist__Contains(ZREF rList, ZREF rItem)
    {
        auto* pZList = ZlistResolve(rList);
        if (!pZList)
        {
            return true;
        }

        return pZList->m_pZList->GetIndex(rItem) != -1;
    }

    void Zlist__Add(ZREF rList, ZREF rItem)
    {
        if (auto* pZList = ZlistResolve(rList))
        {
            pZList->AddGeom(rItem);
        }
    }

    void Zlist__Remove(ZREF rList, ZREF rItem)
    {
        if (auto* pZList = ZlistResolve(rList))
        {
            pZList->RemoveGeomById(rItem);
        }
    }

    void Zlist__Clear(ZREF rList)
    {
        if (auto* pZList = ZlistResolve(rList))
        {
            pZList->m_pZList->Clear();
        }
    }

    void Zlist__Sendeventtolist(ZREF rList, ZSC_EVENT event)
    {
        if (auto* pZList = ZlistResolve(rList))
        {
            // The original SI forwards only the message ID, not the event payload.
            pZList->SendCommandToList(event.zmsg, nullptr);
        }
    }
}
