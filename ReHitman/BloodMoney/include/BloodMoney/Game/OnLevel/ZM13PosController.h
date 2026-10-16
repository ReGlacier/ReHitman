#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>


namespace Hitman
{
    class ZM13PosController : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        // vtbl
        // methods
        void AddActor(Glacier::ZGEOM* pActor)
        {
            for (int i = 0; i < m_iNrOfActors; ++i)
            {
                if (m_aActors[i] == pActor)
                    return;
            }

            if (m_iNrOfActors < 10)
                m_aActors[m_iNrOfActors++] = pActor;
        }

        void RemoveActor(Glacier::ZGEOM* pActor)
        {
            for (int i = 0; i < m_iNrOfActors; ++i)
            {
                if (m_aActors[i] != pActor)
                    continue;

                m_aActors[i] = nullptr;
                --m_iNrOfActors;
                if (m_iNrOfActors > 0 && i != m_iNrOfActors)
                {
                    m_aActors[i] = m_aActors[m_iNrOfActors];
                    m_aActors[m_iNrOfActors] = nullptr;
                }
                return;
            }
        }

        // data
        Glacier::ZGEOM* m_aActors[10];
        int m_iNrOfActors;
    }; // Size 0x5C
    RE_VERIFY_SIZE(ZM13PosController, 0x5C);
}