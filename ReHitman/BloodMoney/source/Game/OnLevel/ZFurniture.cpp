#include <BloodMoney/Game/OnLevel/ZFurniture.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/ZEnum.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/ZSerializable.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Hitman
{
    ZFurniture::ZFurniture()
        : m_iType(CHAIR)
        , m_iMaxNumUser(0)
        , m_iNumUsers(0)
        , m_Bits{}
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZFurniture::GetProperties() const
    {
        return Info;
    }

    void ZFurniture::SetPulledIn(bool bPulledIn)
    {
        ZASSERT(m_iType == MOVEABLECHAIR);
        m_Bits.bPulledIn = bPulledIn;
    }

    void ZFurniture::Init2()
    {
        Glacier::ZGEOM* pGeom = GetGeom();
        ZASSERT(pGeom->BaseGeom());

        Glacier::ZROOM* pOwnerRoom = pGeom->BaseGeom()->GetOwnerRoom();
        ZASSERT(pOwnerRoom);
        pOwnerRoom->m_FurnitureList.Add(pGeom->GetRef());

        static const bool bPrint = Glacier::ZSysInterface::GetOption("DebugFurniture", nullptr);
        static_cast<void>(bPrint);

        switch (m_iType)
        {
        case CHAIR:
        case MOVEABLECHAIR:
        case BARCHAIR:
        case BED:
            m_iMaxNumUser = 1;
            break;
        case SOFA_2PERS:
            m_iMaxNumUser = 2;
            break;
        case SOFA_3PERS:
            m_iMaxNumUser = 3;
            break;
        default:
            ZASSERT(false);
            break;
        }

        m_vResetPos.Reset();
        pGeom->GetRootPoint(m_vResetPos);

        if (m_iType == MOVEABLECHAIR)
            pGeom->MakeDynamic(true);
    }

    void ZFurniture::RemoveUser(ZHM3Actor* pUser)
    {
        ZASSERT(pUser);
        ZASSERT(m_iNumUsers != 0);

        --m_iNumUsers;
        if (m_iType == MOVEABLECHAIR && m_iNumUsers == 0 && m_Bits.bPulledIn)
        {
            Glacier::ZVector3 vCurrentPosition;
            GetGeom()->GetRootPoint(vCurrentPosition);
            if (!(vCurrentPosition == m_vResetPos))
            {
                m_lRoutCases |= 0x20;
                GetGeom()->CameraMessages(true);
            }
        }

        if (m_iType != SOFA_2PERS && m_iType != SOFA_3PERS)
        {
            pUser->m_eSittingDetails = ESittingDetails::eNone;
            return;
        }

        switch (pUser->m_eSittingDetails)
        {
        case ESittingDetails::eLeft:
            ZASSERT(m_Bits.bSofaLeftSideUser);
            m_Bits.bSofaLeftSideUser = false;
            break;
        case ESittingDetails::eCenter:
            ZASSERT(m_iType == SOFA_3PERS);
            ZASSERT(m_Bits.bSofaCenterSideUser);
            m_Bits.bSofaCenterSideUser = false;
            break;
        case ESittingDetails::eRight:
            ZASSERT(m_Bits.bSofaRightSideUser);
            m_Bits.bSofaRightSideUser = false;
            break;
        default:
            ZASSERT(false);
            break;
        }

        pUser->m_eSittingDetails = ESittingDetails::eNone;
    }

    bool ZFurniture::IsDeadActorInsideBounds() const
    {
        static const bool bDebugFurniture = Glacier::ZSysInterface::GetOption("DebugFurniture", nullptr);
        static_cast<void>(bDebugFurniture);

        Glacier::ZMat3x3 mRoot;
        Glacier::ZVector3 vCenter;
        Glacier::ZVector3 vSize;
        m_pBaseGeom->GetRootTM(mRoot, vCenter);
        m_pBaseGeom->GetSize(vSize);
        vCenter.y += vSize.y;

        Glacier::ZBaseGeom* aFoundGeoms[32]{};
        const uint32_t iFoundGeomCount = Glacier::ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            aFoundGeoms,
            aFoundGeoms + 32,
            Glacier::GT_StdObjs,
            mRoot.data,
            vCenter.Get(),
            vSize.Get(),
            2,
            false,
            true,
            true);

        for (uint32_t i = 0; i < iFoundGeomCount; ++i)
        {
            Glacier::ZBaseGeom* pFoundBaseGeom = aFoundGeoms[i];
            if (!pFoundBaseGeom)
                continue;

            Glacier::ZGEOM* pFoundGeom = pFoundBaseGeom->GetGeom();
            const bool bIsActor = pFoundGeom
                ? pFoundGeom->IsDerivedFrom<ZHM3Actor>()
                : pFoundBaseGeom->IsDerivedFromStdObj(ZHM3Actor::m_Id);
            if (!bIsActor || !pFoundGeom)
                continue;

            auto* pActor = static_cast<ZHM3Actor*>(pFoundGeom);
            if (pActor->GetActorState() == Glacier::ZActor::ACTORSTATE_AWAKE)
                continue;

            Glacier::ZVector3 vActorPosition;
            pFoundGeom->GetRootPoint(vActorPosition);
            Glacier::vsub(vActorPosition.Get(), vCenter.Get());
            Glacier::vmtmul(vActorPosition.Get(), mRoot.data);

            if (std::fabs(vActorPosition.x) <= vSize.x + 5.0f
                && std::fabs(vActorPosition.y) <= vSize.y + 5.0f)
            {
                return true;
            }
        }

        return false;
    }

    int ZFurniture::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (command == 0x805 && !IsDeadActorInsideBounds())
        {
            GetGeom()->SetWorldPosition(m_vResetPos);
            m_Bits.bPulledIn = false;
            m_lRoutCases &= ~0x20u;
            GetGeom()->CameraMessages(false);
        }

        return 0;
    }

    bool ZFurniture::IsOccupied() const
    {
        return m_iNumUsers >= m_iMaxNumUser || m_Bits.bPulledIn || IsDeadActorInsideBounds();
    }

    uint8_t ZFurniture::AddUser(ZHM3Actor* pActor, Glacier::ZVector3& vPosition)
    {
        ZASSERT(pActor);
        ZASSERT(!IsOccupied());

        ++m_iNumUsers;
        switch (m_iType)
        {
        case CHAIR:
        case MOVEABLECHAIR:
            return static_cast<uint8_t>(eSittingDown);
        case BARCHAIR:
            return static_cast<uint8_t>(eSittingDownBar);
        case SOFA_2PERS:
            if (!m_Bits.bSofaLeftSideUser)
            {
                m_Bits.bSofaLeftSideUser = true;
                vPosition.x -= 35.0f;
                pActor->m_eSittingDetails = ESittingDetails::eLeft;
            }
            else
            {
                ZASSERT(!m_Bits.bSofaRightSideUser);
                m_Bits.bSofaRightSideUser = true;
                vPosition.x += 35.0f;
                pActor->m_eSittingDetails = ESittingDetails::eRight;
            }
            return static_cast<uint8_t>(eSittingDown);
        case SOFA_3PERS:
            if (!m_Bits.bSofaLeftSideUser)
            {
                m_Bits.bSofaLeftSideUser = true;
                vPosition.x -= 60.0f;
                pActor->m_eSittingDetails = ESittingDetails::eLeft;
            }
            else if (!m_Bits.bSofaRightSideUser)
            {
                m_Bits.bSofaRightSideUser = true;
                vPosition.x += 60.0f;
                pActor->m_eSittingDetails = ESittingDetails::eRight;
            }
            else
            {
                ZASSERT(!m_Bits.bSofaCenterSideUser);
                m_Bits.bSofaCenterSideUser = true;
                pActor->m_eSittingDetails = ESittingDetails::eCenter;
            }
            return static_cast<uint8_t>(eSittingDown);
        case BED:
            return static_cast<uint8_t>(eLyingDown);
        default:
            return 0;
        }
    }

#   pragma region " --- RTTI --- "
    namespace cFurnitureProperties
    {
        template <typename T>
        T* GetPropertyAddress(Glacier::RTP::ZDataProperty<T>* pProperty, Glacier::ZSerializableBase& object)
        {
            return reinterpret_cast<T*>(
                reinterpret_cast<uint8_t*>(&object) + reinterpret_cast<uintptr_t>(pProperty->m_Offset));
        }

        void LoadUnnamedByte(
            Glacier::RTP::ZDataProperty<uint8_t>* pProperty,
            Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            stream.Exchange(Glacier::ZToken::Void, *GetPropertyAddress(pProperty, object));
        }

        void SaveUnnamedByte(
            Glacier::RTP::ZDataProperty<uint8_t>* pProperty,
            Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            stream.Exchange(Glacier::ZToken::Void, *GetPropertyAddress(pProperty, object));
        }

        void LoadUnnamedEnum(
            Glacier::RTP::ZEnumProperty* pProperty,
            Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            void* pValue = reinterpret_cast<uint8_t*>(&object)
                + reinterpret_cast<uintptr_t>(pProperty->m_Offset);
            stream.ExchangeEnum(Glacier::ZToken::Void, pValue, 1, *pProperty->m_Info);
        }

        void SaveUnnamedEnum(
            Glacier::RTP::ZEnumProperty* pProperty,
            Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            void* pValue = reinterpret_cast<uint8_t*>(&object)
                + reinterpret_cast<uintptr_t>(pProperty->m_Offset);
            stream.ExchangeEnum(Glacier::ZToken::Void, pValue, 1, *pProperty->m_Info);
        }

        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<uint8_t>> UnnamedByteTable{
            LoadUnnamedByte, SaveUnnamedByte};
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZEnumProperty> UnnamedEnumTable{
            LoadUnnamedEnum, SaveUnnamedEnum};

        static Glacier::RTP::ZDataProperty<uint8_t> NumUsers{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &UnnamedByteTable,
            .m_Offset = CLASS_PROPERTY(ZFurniture, m_iNumUsers)};

        static Glacier::RTP::ZDataProperty<uint8_t> MaxNumUsers{
            .m_Node = {.m_Next = NumUsers, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &UnnamedByteTable,
            .m_Offset = CLASS_PROPERTY(ZFurniture, m_iMaxNumUser)};

        static Glacier::ZEnumEntry FurnitureTypeEntries[] = {
            {nullptr, CHAIR, "CHAIR"},
            {&FurnitureTypeEntries[0], MOVEABLECHAIR, "MOVEABLECHAIR"},
            {&FurnitureTypeEntries[1], BARCHAIR, "BARCHAIR"},
            {&FurnitureTypeEntries[2], SOFA_2PERS, "SOFA_2PERS"},
            {&FurnitureTypeEntries[3], SOFA_3PERS, "SOFA_3PERS"},
            {&FurnitureTypeEntries[4], BED, "BED"}};
        static Glacier::ZEnumInfo FurnitureTypeInfo{
            &FurnitureTypeEntries[5], "ZFurniture::EFurnitureType", sizeof(EFurnitureType)};

        static Glacier::RTP::ZEnumProperty Type{
            .m_Node = {.m_Next = MaxNumUsers, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &UnnamedEnumTable,
            .m_Offset = CLASS_PROPERTY(ZFurniture, m_iType),
            .m_Info = &FurnitureTypeInfo};
    }

    DEFINE_ROUT_CLASS(
        ZFurniture,
        ZGEOM,
        Furniture,
        0,
        0,
        0x0080E100,
        cFurnitureProperties::Type,
        Glacier::ZEventBase
    );
#   pragma endregion
}
