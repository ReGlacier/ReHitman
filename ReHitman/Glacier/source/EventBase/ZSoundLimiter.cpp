#include <Glacier/EventBase/ZSoundLimiter.h>

#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    namespace SoundLimiterProperties
    {
        // PC 0x815270: saved-game flag.
        static RTP::ZDataProperty<bool> Flag{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiter, m_bFlag)};

        // PC 0x815284: denied-room table.
        static RTP::ZDataProperty<REFTAB*> Rooms2{
            .m_Node = {.m_Next = Flag, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiter, m_pRooms2)};

        // PC 0x815298: allowed-room table.
        static RTP::ZDataProperty<REFTAB*> Rooms{
            .m_Node = {.m_Next = Rooms2, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiter, m_pRooms)};
    }

    // PC 0x740040: ZSNDOBJ_SoundLimiter, size 0x3C, rout SoundLimiter, geom ZSNDOBJ, priority 0, cases 0.
    DEFINE_ROUT_CLASS_NAMED(ZSoundLimiter, ZSNDOBJ, SoundLimiter, 0, 0, 0x008152AC,
        SoundLimiterProperties::Rooms, ZEventBase, nullptr);

    ZSoundLimiter::ZSoundLimiter()
        : m_pRooms(nullptr)
        , m_pRooms2(nullptr)
        , m_bFlag(false)
    {
    }

    // vtbl slot 12  PC 0x547F00
    const RTP::ZPropertyInfo& ZSoundLimiter::GetProperties() const
    {
        return Info;
    }

    // vtbl slot 16  PC 0x548160
    void ZSoundLimiter::PostInit()
    {
        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (pSound)
        {
            ZSoundDllBase* pSoundDll = g_pSysInterface->GetSoundDll();
            if (m_pRooms)
            {
                for (uint32_t ref : *m_pRooms)
                {
                    pSound->m_lChainIdxCanPlayIn = pSoundDll->AddToRefChain(pSound->m_lChainIdxCanPlayIn, ref);
                    pSound->m_lSoundFlags |= 1u;
                }
            }
            if (m_pRooms2)
            {
                for (uint32_t ref : *m_pRooms2)
                {
                    pSound->m_lChainIdxDontPlayIn = pSoundDll->AddToRefChain(pSound->m_lChainIdxDontPlayIn, ref);
                    pSound->m_lSoundFlags |= 1u;
                }
            }
            if (m_bFlag)
                pSound->m_lSoundFlags &= ~4u;
        }

        // PC 0x548160 tail-calls vtable slot 32 (Remove): the event is one-shot.
        Remove();
    }
}
