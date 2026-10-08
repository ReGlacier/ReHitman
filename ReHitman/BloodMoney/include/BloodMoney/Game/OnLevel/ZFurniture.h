#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    enum EFurnitureType
    {
        CHAIR = 0,
        MOVEABLECHAIR = 1,
        BARCHAIR = 2,
        SOFA_2PERS = 3,
        SOFA_3PERS = 4,
        BED = 5,
    };

    class ZFurniture : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        struct ZBits
        {
            bool bPulledIn;
            bool bSofaLeftSideUser;
            bool bSofaRightSideUser;
            bool bSofaCenterSideUser;
        };

        DECLARE_ROUT_CLASS(ZFurniture, ZGEOM, Furniture, 0, 0);

        ZFurniture();

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void SetPulledIn(bool bPulledIn);
        void RemoveUser(ZHM3Actor* pUser);
        bool IsDeadActorInsideBounds() const;
        bool IsOccupied() const;
        uint8_t AddUser(ZHM3Actor* pActor, Glacier::ZVector3& vPosition);

        EFurnitureType m_iType;
        uint8_t m_iMaxNumUser;
        RE_ADD_PADDING(3);
        Glacier::ZVector3 m_vResetPos;
        uint8_t m_iNumUsers;
        ZBits m_Bits;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZFurniture::ZBits, 0x4);
    RE_VERIFY_SIZE(ZFurniture, 0x4C);
    RE_VERIFY_OFFSET(ZFurniture, m_iType, 0x30);
    RE_VERIFY_OFFSET(ZFurniture, m_iMaxNumUser, 0x34);
    RE_VERIFY_OFFSET(ZFurniture, m_vResetPos, 0x38);
    RE_VERIFY_OFFSET(ZFurniture, m_iNumUsers, 0x44);
    RE_VERIFY_OFFSET(ZFurniture, m_Bits, 0x45);
}