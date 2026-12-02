#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/ZMessageResolver.h>

namespace Glacier
{
    class ZAction;
    class ZItem;
}

namespace Hitman
{
    struct sConfiscatedSuitcase : Glacier::ZSerializableBase
    {
        sConfiscatedSuitcase();
        explicit sConfiscatedSuitcase(Glacier::ZREF rSuitcase);
        static Glacier::RTP::ZPropertyInfo Info;

        Glacier::ZVector3 m_vPosition;
        Glacier::ZREF m_rSuitcase;
        bool m_bPlaced;
        RE_ADD_PADDING(3);
        float m_fTime;
    };
    RE_VERIFY_SIZE(sConfiscatedSuitcase, 0x18);
    RE_VERIFY_OFFSET(sConfiscatedSuitcase, m_vPosition, 0x0);
    RE_VERIFY_OFFSET(sConfiscatedSuitcase, m_rSuitcase, 0xC);
    RE_VERIFY_OFFSET(sConfiscatedSuitcase, m_bPlaced, 0x10);
    RE_VERIFY_OFFSET(sConfiscatedSuitcase, m_fTime, 0x14);

    struct SFriskAccess
    {
        Glacier::ZREF rCloth;
        int32_t iDenied;
        int32_t iGranted;
    };
    RE_VERIFY_SIZE(SFriskAccess, 0xC);
    RE_VERIFY_OFFSET(SFriskAccess, rCloth, 0x0);
    RE_VERIFY_OFFSET(SFriskAccess, iDenied, 0x4);
    RE_VERIFY_OFFSET(SFriskAccess, iGranted, 0x8);

    class ZFriskBox : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZFriskBox, 0x200444u);
        STATIC_CLASS_VAR(ZFriskBox, Glacier::ZMessageResolver, s_msgFriskAccessDenied);
        STATIC_CLASS_VAR(ZFriskBox, Glacier::ZMessageResolver, s_msgDoorProtect);
        STATIC_CLASS_VAR(ZFriskBox, Glacier::ZMessageResolver, s_msgDoorProtectOpen);

        enum EFriskOp : int32_t
        {
            eFriskOp_Attack = 0,
            eFriskOp_DefendAreaNormal = 1,
            eFriskOp_DefendAreaAggressive = 2,
            eFriskOp_TakeWeapons = 3
        };
        enum EVars : uint16_t
        {
            EnterBox = 0x1, ExitBox = 0x2, OuterBox = 0x4, WholeBox = 0x8,
            FriskInitiated = 0x10, EnterDirection = 0x20, ExitDirection = 0x40,
            Enabled = 0x80, SurrendWeapon = 0x100, PickupWeaponsItems = 0x200,
            SuitcaseChecked = 0x400
        };
        using Suitcases = Glacier::ZStackArray<10, sConfiscatedSuitcase>;

        ZFriskBox(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZFriskBox() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void PostSave(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CalcCenSize() override;
        bool CheckPointInside(Glacier::ZVector3& position, float distance) override;
        void CopyData(const Glacier::ZGEOM* source) override;
        void PostClassInit2() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(Glacier::ZMSGID message, void* data) override;

        static uint32_t GetClassId();
        void InitFriskBox();
        void AddGuardToFriskBox(Glacier::ZREF guard);
        void RemoveGuardFromFriskBox(Glacier::ZREF guard);
        Glacier::ZAction* GetSurrendWeaponAction(Glacier::ZGEOM* guard);
        bool IsIgnoredWeapon(Glacier::ZREF weapon);
        bool PlayFriskOKAnimMirrored(Glacier::ZREF actor);
        void AddSuitcase(Glacier::ZREF suitcase);
        void RemoveSuitcase(Glacier::ZREF suitcase);
        void SetSuitcasePlaced(Glacier::ZREF suitcase);
        bool IsHitmanCarryingConfSuitcase();
        void UpdateSuitcaseStates();
        bool IsEnabled() const;
        void SetEnabled(bool enabled);
        bool IsSurrendWeaponEnabled() const;
        bool CanPickupWeaponsItems() const;
        void SetHitmansSuitcaseChecked(bool checked);
        void GetscaleX(float& value);
        void SetscaleX(const float& value);
        void GetscaleY(float& value);
        void SetscaleY(const float& value);
        void GetscaleZ(float& value);
        void SetscaleZ(const float& value);
        void GetEnableSurrendWeapon(bool& value);
        void SetEnableSurrendWeapon(const bool& value);
        void GetEnablePickupWeaponsItems(bool& value);
        void SetEnablePickupWeaponsItems(const bool& value);

        bool CheckGeomInsideEnterBox(Glacier::ZGEOM* geom, float distance);
        bool CheckGeomInsideExitBox(Glacier::ZGEOM* geom, float distance);
        bool CheckGeomInsideOuterBox(Glacier::ZGEOM* geom, float distance);
        void UpdateOuterBox();
        void UpdateWholeBox();
        void UpdateBiDirectionalBox();
        void InitiateFrisk(Glacier::ZGEOM* geom, int direction);
        Glacier::ZREF GetClosestGuard(Glacier::ZGEOM* geom);
        bool IsIgnoredHMA(Glacier::ZGEOM* geom);
        bool IsForbiddenHMA(Glacier::ZGEOM* geom);
        Glacier::ZREF IsHMHasModifiableCloth(Glacier::ZGEOM* geom);
        int AccesDenied(Glacier::ZGEOM* geom, bool increment);
        void ResetAccessGranted(Glacier::ZGEOM* geom);
        void AccessGranted(Glacier::ZGEOM* geom);
        bool IsAccessGranted(Glacier::ZGEOM* geom);
        void SetHitmanIntrudedFriskBox();
        void SendDirectIntrudedPerception(Glacier::ZGEOM* guard);

        float m_fOuterExtra10;                   // 0x10
        float m_fOuterExtra14;                   // 0x14
        float m_fOuterExtra18;                   // 0x18
        Glacier::REFTAB m_Guards;                // 0x1C
        Glacier::REFTAB m_IgnoredHMA;            // 0x38
        Glacier::REFTAB m_ForbiddenHMA;          // 0x54
        Glacier::REFTAB m_ModifiableCloths;      // 0x70
        Glacier::REFTAB m_Refs8C;                // 0x8C
        Glacier::REFTAB m_IgnoredWeapons;        // 0xA8
        Glacier::ZREF m_rProtectedDoor;          // 0xC4
        Suitcases m_AConfSuitCases;              // 0xC8
        Glacier::REFTAB m_Access;                // 0x1BC
        uint16_t m_Vars;                         // 0x1D8
        RE_ADD_PADDING(2);
        Glacier::ZVector3 m_vBoxSize;            // 0x1DC
        EFriskOp m_eFriskOp;                     // 0x1E8
        Glacier::ZVector3 m_vOuterBoxSize;       // 0x1EC
        Glacier::ZVector3 m_vHalfBoxSize;        // 0x1F8
    };
    RE_VERIFY_SIZE(ZFriskBox::Suitcases, 0xF4);
    RE_VERIFY_SIZE(ZFriskBox, 0x204);
    RE_VERIFY_OFFSET(ZFriskBox, m_fOuterExtra10, 0x10);
    RE_VERIFY_OFFSET(ZFriskBox, m_fOuterExtra14, 0x14);
    RE_VERIFY_OFFSET(ZFriskBox, m_fOuterExtra18, 0x18);
    RE_VERIFY_OFFSET(ZFriskBox, m_Guards, 0x1C);
    RE_VERIFY_OFFSET(ZFriskBox, m_IgnoredHMA, 0x38);
    RE_VERIFY_OFFSET(ZFriskBox, m_ForbiddenHMA, 0x54);
    RE_VERIFY_OFFSET(ZFriskBox, m_ModifiableCloths, 0x70);
    RE_VERIFY_OFFSET(ZFriskBox, m_Refs8C, 0x8C);
    RE_VERIFY_OFFSET(ZFriskBox, m_IgnoredWeapons, 0xA8);
    RE_VERIFY_OFFSET(ZFriskBox, m_rProtectedDoor, 0xC4);
    RE_VERIFY_OFFSET(ZFriskBox, m_AConfSuitCases, 0xC8);
    RE_VERIFY_OFFSET(ZFriskBox, m_Access, 0x1BC);
    RE_VERIFY_OFFSET(ZFriskBox, m_Vars, 0x1D8);
    RE_VERIFY_OFFSET(ZFriskBox, m_vBoxSize, 0x1DC);
    RE_VERIFY_OFFSET(ZFriskBox, m_eFriskOp, 0x1E8);
    RE_VERIFY_OFFSET(ZFriskBox, m_vOuterBoxSize, 0x1EC);
    RE_VERIFY_OFFSET(ZFriskBox, m_vHalfBoxSize, 0x1F8);
}
