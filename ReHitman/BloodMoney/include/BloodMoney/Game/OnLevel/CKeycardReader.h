#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>


namespace Hitman
{
    /**
     * @msg MSG_DETERMINELNKOBJLOC
     */
    struct sQueryLnkObjLocation {
        Glacier::ZREF m_geomToDetermineREF; //in
        bool m_bLocatedNearToKeycardReader; //out
    };

    // PC RequestElevatorInfo: CElevatorButton overwrites sElevatorInfo's +0x8
    // pointer with the elevator REF and writes its additional output at +0x5.
    struct SKeycardElevatorInfo
    {
        EELEVATORSTATE eState;
        bool bDoorsClosed;
        bool bAtTarget;
        RE_ADD_PADDING(2);
        Glacier::ZREF rElevator;
        EElevatorType eType;
    };
    RE_VERIFY_SIZE(SKeycardElevatorInfo, 0x10);
    RE_VERIFY_OFFSET(SKeycardElevatorInfo, bAtTarget, 0x5);
    RE_VERIFY_OFFSET(SKeycardElevatorInfo, rElevator, 0x8);

    enum eControlledObjecttype
    {
        eDoor = 0,
        eElevator = 1,
    };

    class CKeycardReader : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CKeycardReader, ZGEOM, KeycardReader, 48, 0);

        CKeycardReader();
        ~CKeycardReader() override = default;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit2() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void FindControlledObject();
        void RegisterTemplates();
        void RegisterNamedItems();
        Glacier::ZREF GetNamedKeyCard(Glacier::ZItem* item);
        void ValidKeyCardUsed(Glacier::ZREF player);
        void InvalidKeyCardUsed(Glacier::ZREF player);

        // custom API
        Glacier::ZBaseGeom* GetNearestDoor(unsigned int iDoorsCount, Glacier::ZBaseGeom** ppDoorsList);
        void ValidateKeyCard(Glacier::ZREF cardREF);
        void InvalidateKeyCard(Glacier::ZREF cardREF);
        void DetermineLnkObjLocation(sQueryLnkObjLocation* pQuery);
        Glacier::ZREF GetKeyCard(Glacier::ZREF playerREF, bool* hasCard);
        Glacier::ZREF GetItemTemplateFromName(const char* itemName);
        bool IsKeyCardValid(Glacier::ZItem* pItem);

        // data (total size is 0x8C, base size is 0x30)
        Glacier::ZAction* m_pAction;
        Glacier::ZGEOMREF m_rControlledObject;
        Glacier::ZRTString m_szKeyCardTemplates;
        Glacier::ZFILENAME m_szKeyCard;
        Glacier::ZMsg m_msgObjectActivator;
        Glacier::ZAUDIOREF m_sValidCardSound;
        Glacier::ZAUDIOREF m_sInvalidCardSound;
        Glacier::REFTAB m_rValidKeyCardTemplate;
        Glacier::REFTAB m_rValidKeycardItems;
        bool m_bElevRequested;
        bool m_bUseLnkAction;
        eControlledObjecttype m_eObjectType;
    };
    RE_VERIFY_SIZE(sQueryLnkObjLocation, 0x8);
    RE_VERIFY_OFFSET(sQueryLnkObjLocation, m_bLocatedNearToKeycardReader, 0x4);
    RE_VERIFY_SIZE(CKeycardReader, 0x8C);
    RE_VERIFY_OFFSET(CKeycardReader, m_pAction, 0x30);
    RE_VERIFY_OFFSET(CKeycardReader, m_rControlledObject, 0x34);
    RE_VERIFY_OFFSET(CKeycardReader, m_szKeyCardTemplates, 0x38);
    RE_VERIFY_OFFSET(CKeycardReader, m_szKeyCard, 0x3C);
    RE_VERIFY_OFFSET(CKeycardReader, m_msgObjectActivator, 0x40);
    RE_VERIFY_OFFSET(CKeycardReader, m_sValidCardSound, 0x44);
    RE_VERIFY_OFFSET(CKeycardReader, m_sInvalidCardSound, 0x48);
    RE_VERIFY_OFFSET(CKeycardReader, m_rValidKeyCardTemplate, 0x4C);
    RE_VERIFY_OFFSET(CKeycardReader, m_rValidKeycardItems, 0x68);
    RE_VERIFY_OFFSET(CKeycardReader, m_bElevRequested, 0x84);
    RE_VERIFY_OFFSET(CKeycardReader, m_bUseLnkAction, 0x85);
    RE_VERIFY_OFFSET(CKeycardReader, m_eObjectType, 0x88);
}