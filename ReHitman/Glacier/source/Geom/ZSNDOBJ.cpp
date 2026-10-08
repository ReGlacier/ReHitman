#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/RTP/VirtualTables.h>


namespace Glacier
{
    namespace cProperties
    {
        static RTP::ZDataProperty<bool> Active {
            .m_Node = { .m_Next = nullptr, .m_Name = "m_bActive", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_bActive)
        };

        static RTP::ZDataProperty<bool> Playable {
            .m_Node = { .m_Next = Active, .m_Name = "m_bPlayable", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_bPlayable)
        };

        static RTP::ZDataProperty<uint32_t> SoundRef {
            .m_Node = { .m_Next = Playable, .m_Name = "m_rZSoundRef", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_rZSoundRef)
        };

        static RTP::ZDataProperty<ZAUDIOREF> AudioRef {
            .m_Node = { .m_Next = SoundRef, .m_Name = "m_AudioRef", .m_Filter = 3 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<ZAUDIOREF*>(CLASS_PROPERTY(ZSNDOBJ, m_AudioRef))
        };
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZSNDOBJ, ZSTDOBJ, 0, "ZSNDOBJ", 0,
        cProperties::AudioRef, 0x008093E0, 0x0097B5F8, 0x0097B5FC
    );

    ZSNDOBJ::ZSNDOBJ(const char* psName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
        , m_AudioRef(0)
        , m_rZSoundRef(0)
        , m_bPlayable(false)
        , m_bActive(false)
    {
    }

    const RTP::ZPropertyInfo& ZSNDOBJ::GetProperties() const
    {
        return ZSNDOBJ::Info;
    }

    uint32_t ZSNDOBJ::GetObjectId() const
    {
        return ZSNDOBJ::m_Id;
    }

    void ZSNDOBJ::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZSNDOBJ::m_Id;
        mask = ZSNDOBJ::m_Mask;
    }

    ZGEOMCLASSINFO* ZSNDOBJ::GetOldClassInfo() const
    {
        return ZSNDOBJ::m_OldClassInfo;
    }

    // PC 0x4F9C30. The sound object drops its collision bits unconditionally.
    void ZSNDOBJ::ModifyGeomCon(int /*AddBits*/, int /*RemoveBits*/)
    {
        m_baseGeom->SetControl(0, 0x38003);
    }

    bool ZSNDOBJ::AttachToDefaultRoom(bool bOverride)
    {
        // PC 0x4FA240.
        if (!bOverride)
        {
            if (const ZGROUP* pParentGroup = m_baseGeom->ParentGroup())
            {
                if (!pParentGroup->IsRoot())
                    return false;
            }
        }

        // TODO: Finish me after ZCollisionBase::GetInnerRoomsLst is reversed
        // (PC queries the inner room at the object transform/size via
        // ZCollisionBase::s_pCollisionBase->GetInnerRoomsLst, attaches the base
        // geom into it via AttachGeom(baseGeom, true) and reparents the sound
        // through SetNewParent(room->GetRef())).
        return false;
    }

    void ZSNDOBJ::SetNewParent(Glacier::ZREF parentREF)
    {
        // PC 0x4FA160.
        ZSoundObject* pSound = g_pEngineData->SRefToPtr(m_rZSoundRef);
        if (!pSound)
            return;

        ZMat3x3 mat;
        ZVector3 pos;
        GetRootTM(mat, pos);

        ZBaseGeom* pParentBaseGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(parentREF);
        m_baseGeom->SetParent(pParentBaseGeom);

        if (ZGROUP* pParentGroup = m_baseGeom->ParentGroup())
            pParentGroup->GetLocalMatPos(mat, pos);

        SetWorldPosition(pos);

        pSound->m_rParent = parentREF;
        pSound->m_vLocalPos = m_baseGeom->m_vPos;
        pSound->m_vLocalOrient.x = m_baseGeom->m_mMat.data[2];
        pSound->m_vLocalOrient.y = m_baseGeom->m_mMat.data[3];
        pSound->m_vLocalOrient.z = m_baseGeom->m_mMat.data[4];
    }

    ZSoundObject* ZSNDOBJ::GetSoundObject()
    {
        return g_pEngineData->SRefToPtr(m_rZSoundRef);
    }
}
