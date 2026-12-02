#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <type_traits>

namespace Hitman::HitmanProperties
{
    static Glacier::ZEnumEntry HideNone{nullptr, 0, "eHideNone"};
    static Glacier::ZEnumEntry HideFront{&HideNone, 1, "eHideFront"};
    static Glacier::ZEnumEntry HideBehind{&HideFront, 2, "eHideBehind"};
    static Glacier::ZEnumEntry HideSide{&HideBehind, 3, "eHideSide"};
    static Glacier::ZEnumInfo HideInfo{&HideSide, "eHideStuffState", 4};

    template<typename T>
    void Geometry(Glacier::ISerializerStream& stream, const char* name, T*& value)
    {
        // PC 0x6A1E70 / 0x6A2200: level references are names; saved-game
        // references are numeric. The generic pointer exchange always reads a REF.
        const bool savedGame = stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame);
        if (stream.IsSaving())
        {
            ZASSERT(savedGame);
            uint32_t ref = value ? value->GetRef() : 0;
            stream.Exchange(name, ref);
            return;
        }

        uint32_t ref = 0;
        if (savedGame)
            stream.Exchange(name, ref);
        else
        {
            const char* refName = nullptr;
            stream.Exchange(name, refName);
            ref = Glacier::g_pEngineData->GetREFByName(refName);
        }
        auto* geom = Glacier::ZGEOM::RefToPtr(ref);
        ZASSERT(!geom || geom->IsDerivedFrom<T>());
        value = static_cast<T*>(geom);
    }
    template<typename T>
    void Value(Glacier::ISerializerStream& stream, const char* name, T& value)
    {
        if constexpr (std::is_same_v<T, int8_t>)
                {
                    // PC 0x8065D4 -> 0x6A2F00: signed-byte data with a char tag.
                    stream.ExchangeHeader(stream.GetToken(name), Glacier::ISerializerStream::PT_Char);
                    stream.ExchangeData(value);
                    stream.ExchangeFooter(Glacier::ISerializerStream::PT_Char);
                }
                else if constexpr (std::is_same_v<T, Glacier::TIMETYPE>) stream.Exchange(name, value.secs);
        else if constexpr (std::is_same_v<T, Glacier::ZVector3>) stream.ExchangeArray(name, value.Get(), 3);
        else if constexpr (std::is_same_v<T, eHideStuffState>) stream.ExchangeEnum(name, &value, 1, HideInfo);
        else if constexpr (std::is_same_v<T, ZHM3WeaponsControl::WeaponInfo>)
        {
            // PC 0x807284: Ground, Reload, Chamber, OneHand in this order.
            Geometry(stream, nullptr, value.m_pGround);
            stream.Exchange(nullptr, value.m_pAnimReloadWeapon);
            stream.Exchange(nullptr, value.m_pAnimChamberWeapon);
            stream.Exchange(nullptr, value.m_pAnimReloadOneHand);
        }
        else if constexpr (std::is_same_v<T, ZStackArrayDualWeaponsTemplateList>)
        {
            uint32_t count = stream.IsSaving() ? value.Count() : 0;
            stream.ExchangeContainer(Glacier::ZToken::Void, &count);
            if (!stream.IsSaving()) value.m_lNrEntries = count;
            for (uint32_t i = 0; i < count; ++i)
            {
                auto& pair = value.m_Array[i];
                Geometry(stream, nullptr, pair.m_pTemplate);
                Geometry(stream, nullptr, pair.m_pRight);
                Geometry(stream, nullptr, pair.m_pLeft);
                stream.Exchange(nullptr, pair.m_nRightAmmo);
                stream.Exchange(nullptr, pair.m_nLeftAmmo);
            }
        }
        else if constexpr (std::is_same_v<T, ZStackArrayPlantedBombs>)
        {
            uint32_t count = stream.IsSaving() ? value.Count() : 0;
            stream.ExchangeContainer(Glacier::ZToken::Void, &count);
            if (!stream.IsSaving()) value.m_lNrEntries = count;
            for (uint32_t i = 0; i < count; ++i) Geometry(stream, nullptr, value.m_Array[i]);
        }
        else if constexpr (std::is_array_v<T>)
        {
            using Element = std::remove_extent_t<T>;
            constexpr uint32_t count = static_cast<uint32_t>(std::extent_v<T>);
            if constexpr (std::is_same_v<Element, SAccessoryGeom>)
            {
                stream.BeginArray(stream.GetToken(name), count);
                for (auto& accessory : value)
                {
                    stream.Exchange(nullptr, accessory.rGeom);
                    stream.Exchange(nullptr, accessory.iBoneId);
                }
                stream.EndArray();
            }
            else if constexpr (std::is_pointer_v<Element>)
            {
                stream.BeginArray(stream.GetToken(name), count);
                for (auto& geom : value) Geometry(stream, name, geom);
                stream.EndArray();
            }
            else stream.ExchangeArray(name, value, count);
        }
        else if constexpr (std::is_pointer_v<T>) Geometry(stream, name, value);
        else stream.Exchange(name, value);
    }
    template<auto Member>
    void Exchange(Glacier::RTP::cNode* node, Glacier::ISerializerStream* stream, Glacier::ZSerializableBase* object)
    { Value(*stream, node->m_Name, static_cast<ZHitman3&>(*object).*Member); }
    template<auto Member>
    struct Binding
    {
        static inline Glacier::RTP::cVirtualTable Table{Exchange<Member>, Exchange<Member>};
    };
}

// PC 0x811348: all 105 own properties, in native linked-list order.
namespace Hitman::HitmanProperties
{
    RE_VERIFY_OFFSET(ZHitman3, m_lostBodyGeoms, 0x1450);
    static Glacier::RTP::cProperty Node_810B0C{{nullptr, nullptr, 2}, &Binding<&ZHitman3::m_lostBodyGeoms>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_lostBodyState, 0x144C);
    static Glacier::RTP::cProperty Node_810B20{{&Node_810B0C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_lostBodyState>::Table};
    RE_VERIFY_OFFSET(ZHitman3, fLastTransTime, 0x1448);
    static Glacier::RTP::cProperty Node_810B34{{&Node_810B20.m_Node, nullptr, 2}, &Binding<&ZHitman3::fLastTransTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_eHideAnimState, 0x1444);
    static Glacier::RTP::cProperty Node_810B48{{&Node_810B34.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_eHideAnimState>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_eHideState, 0x1440);
    static Glacier::RTP::cProperty Node_810B60{{&Node_810B48.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_eHideState>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fLastHeadShotTime, 0x143C);
    static Glacier::RTP::cProperty Node_810B78{{&Node_810B60.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fLastHeadShotTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bAutoCrouchWhenTighteningFiberWire, 0x143B);
    static Glacier::RTP::cProperty Node_810B8C{{&Node_810B78.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bAutoCrouchWhenTighteningFiberWire>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bMountingWallFromBelow, 0x143A);
    static Glacier::RTP::cProperty Node_810BA0{{&Node_810B8C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bMountingWallFromBelow>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bTighteningFiberWire, 0x1439);
    static Glacier::RTP::cProperty Node_810BB4{{&Node_810BA0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bTighteningFiberWire>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bLandingOnLedge, 0x1438);
    static Glacier::RTP::cProperty Node_810BC8{{&Node_810BB4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bLandingOnLedge>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_vForceDragpos, 0x142C);
    static Glacier::RTP::cProperty Node_810BDC{{&Node_810BC8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_vForceDragpos>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bEnableControlUseOneAloneNextFrame, 0x1425);
    static Glacier::RTP::cProperty Node_810BF0{{&Node_810BDC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bEnableControlUseOneAloneNextFrame>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bControlUseOneAloneDisabled, 0x1424);
    static Glacier::RTP::cProperty Node_810C04{{&Node_810BF0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bControlUseOneAloneDisabled>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pHitmanDeathSequenceIngame, 0x13FC);
    static Glacier::RTP::cProperty Node_810C18{{&Node_810C04.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pHitmanDeathSequenceIngame>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fOldMovePoolWeight, 0x1380);
    static Glacier::RTP::cProperty Node_810C2C{{&Node_810C18.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fOldMovePoolWeight>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bHMIsOnTopOfElevator, 0x137C);
    static Glacier::RTP::cProperty Node_810C40{{&Node_810C2C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bHMIsOnTopOfElevator>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fCurrentTrailSize, 0x1370);
    static Glacier::RTP::cProperty Node_810C54{{&Node_810C40.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fCurrentTrailSize>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iNumTrailsInCurrentTrail, 0x136C);
    static Glacier::RTP::cProperty Node_810C68{{&Node_810C54.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iNumTrailsInCurrentTrail>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_NextWaitTimeBloodTrails, 0x1368);
    static Glacier::RTP::cProperty Node_810C7C{{&Node_810C68.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_NextWaitTimeBloodTrails>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_LastUpdateBloodTrails, 0x1364);
    static Glacier::RTP::cProperty Node_810C90{{&Node_810C7C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_LastUpdateBloodTrails>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_BloodTrailStartPos, 0x1358);
    static Glacier::RTP::cProperty Node_810CA4{{&Node_810C90.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_BloodTrailStartPos>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_BloodTrailStartFlag, 0x1354);
    static Glacier::RTP::cProperty Node_810CB8{{&Node_810CA4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_BloodTrailStartFlag>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bLeftDualWeaponUnequipInProgress, 0x1346);
    static Glacier::RTP::cProperty Node_810CCC{{&Node_810CB8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bLeftDualWeaponUnequipInProgress>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bRightDualWeaponUnequipInProgress, 0x1345);
    static Glacier::RTP::cProperty Node_810CE0{{&Node_810CCC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bRightDualWeaponUnequipInProgress>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pPickLockDoor, 0x1340);
    static Glacier::RTP::cProperty Node_810CF4{{&Node_810CE0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pPickLockDoor>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fVisionRangeMultiplier, 0x133C);
    static Glacier::RTP::cProperty Node_810D08{{&Node_810CF4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fVisionRangeMultiplier>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fLightMultiplier, 0x1338);
    static Glacier::RTP::cProperty Node_810D1C{{&Node_810D08.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fLightMultiplier>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ActorAimOffset, 0x132C);
    static Glacier::RTP::cProperty Node_810D30{{&Node_810D1C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ActorAimOffset>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ActorAimPoint, 0x1320);
    static Glacier::RTP::cProperty Node_810D44{{&Node_810D30.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ActorAimPoint>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pLastDoor, 0x131C);
    static Glacier::RTP::cProperty Node_810D58{{&Node_810D44.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pLastDoor>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bIsInValidComponent, 0x1318);
    static Glacier::RTP::cProperty Node_810D6C{{&Node_810D58.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bIsInValidComponent>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_vLastValidPFPos, 0x130C);
    static Glacier::RTP::cProperty Node_810D80{{&Node_810D6C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_vLastValidPFPos>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pCloset, 0x12F8);
    static Glacier::RTP::cProperty Node_810D94{{&Node_810D80.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pCloset>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pBedGeom, 0x12F4);
    static Glacier::RTP::cProperty Node_810DA8{{&Node_810D94.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pBedGeom>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pChuteColiGeom, 0x12F0);
    static Glacier::RTP::cProperty Node_810DBC{{&Node_810DA8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pChuteColiGeom>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pBackdropRoom, 0x12EC);
    static Glacier::RTP::cProperty Node_810DD0{{&Node_810DBC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pBackdropRoom>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pZoneControl, 0x12E8);
    static Glacier::RTP::cProperty Node_810DE4{{&Node_810DD0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pZoneControl>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pRequiredAttachedItem, 0x12E4);
    static Glacier::RTP::cProperty Node_810DF8{{&Node_810DE4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pRequiredAttachedItem>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pRequiredHeadwear, 0x12E0);
    static Glacier::RTP::cProperty Node_810E0C{{&Node_810DF8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pRequiredHeadwear>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bRequestZoneValidate, 0x12DD);
    static Glacier::RTP::cProperty Node_810E20{{&Node_810E0C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bRequestZoneValidate>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bZoneClear, 0x12DC);
    static Glacier::RTP::cProperty Node_810E34{{&Node_810E20.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bZoneClear>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pCurrentRoom, 0x12D0);
    static Glacier::RTP::cProperty Node_810E48{{&Node_810E34.m_Node, nullptr, 1}, &Binding<&ZHitman3::m_pCurrentRoom>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pLastPlaceBombGeom, 0x12C8);
    static Glacier::RTP::cProperty Node_810E5C{{&Node_810E48.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pLastPlaceBombGeom>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_PlantedBombs, 0x12B8);
    static Glacier::RTP::cProperty Node_810E70{{&Node_810E5C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_PlantedBombs>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bIsInOutsideLocation, 0x12B4);
    static Glacier::RTP::cProperty Node_810E84{{&Node_810E70.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bIsInOutsideLocation>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pBreathEmitter, 0x12B0);
    static Glacier::RTP::cProperty Node_810E98{{&Node_810E84.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pBreathEmitter>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bBreathIn, 0x12AC);
    static Glacier::RTP::cProperty Node_810EAC{{&Node_810E98.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bBreathIn>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fBreathTime, 0x12A8);
    static Glacier::RTP::cProperty Node_810EC0{{&Node_810EAC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fBreathTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttStartBreathTime, 0x12A4);
    static Glacier::RTP::cProperty Node_810ED4{{&Node_810EC0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttStartBreathTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pUnPackFlightCase, 0x12A0);
    static Glacier::RTP::cProperty Node_810EE8{{&Node_810ED4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pUnPackFlightCase>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pPackFlightCase, 0x129C);
    static Glacier::RTP::cProperty Node_810EFC{{&Node_810EE8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pPackFlightCase>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pSuitcasePackSniper, 0x1298);
    static Glacier::RTP::cProperty Node_810F10{{&Node_810EFC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pSuitcasePackSniper>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pSuitcaseUnpackSniper, 0x1294);
    static Glacier::RTP::cProperty Node_810F24{{&Node_810F10.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pSuitcaseUnpackSniper>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtendedBuffer, 0x1258);
    static Glacier::RTP::cProperty Node_810F38{{&Node_810F24.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_CurrentStatusExtendedBuffer>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusBuffer, 0x121C);
    static Glacier::RTP::cProperty Node_810F4C{{&Node_810F38.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_CurrentStatusBuffer>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bPackSuitcase, 0x1218);
    static Glacier::RTP::cProperty Node_810F60{{&Node_810F4C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bPackSuitcase>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pSuitcasePackUnpackItemSuitcase, 0x1214);
    static Glacier::RTP::cProperty Node_810F74{{&Node_810F60.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pSuitcasePackUnpackItemSuitcase>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pSuitcasePackUnpackItemSniper, 0x1210);
    static Glacier::RTP::cProperty Node_810F88{{&Node_810F74.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pSuitcasePackUnpackItemSniper>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bSuitcasePackUnpackInitialPosReached, 0x120D);
    static Glacier::RTP::cProperty Node_810F9C{{&Node_810F88.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bSuitcasePackUnpackInitialPosReached>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bSuitcasePackUnpackActive, 0x120C);
    static Glacier::RTP::cProperty Node_810FB0{{&Node_810F9C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bSuitcasePackUnpackActive>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_DualWeaponsTemplateList, 0x1140);
    static Glacier::RTP::cProperty Node_810FC4{{&Node_810FB0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_DualWeaponsTemplateList>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pDualWeaponsPickupItem, 0x113C);
    static Glacier::RTP::cProperty Node_810FD8{{&Node_810FC4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pDualWeaponsPickupItem>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pCurrentVictim, 0x1054);
    static Glacier::RTP::cProperty Node_810FEC{{&Node_810FD8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pCurrentVictim>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pHumanShieldTarget, 0x1050);
    static Glacier::RTP::cProperty Node_811000{{&Node_810FEC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pHumanShieldTarget>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bCameraToggleAllowed, 0x104D);
    static Glacier::RTP::cProperty Node_811014{{&Node_811000.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bCameraToggleAllowed>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bFirstPersonModeBones, 0x104C);
    static Glacier::RTP::cProperty Node_811028{{&Node_811014.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bFirstPersonModeBones>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bVisibleToCameraUpdate, 0x104B);
    static Glacier::RTP::cProperty Node_81103C{{&Node_811028.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bVisibleToCameraUpdate>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bLastCutsequence, 0x104A);
    static Glacier::RTP::cProperty Node_811050{{&Node_81103C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bLastCutsequence>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_LHandWeaponInfo, 0x7EC);
    static Glacier::RTP::cProperty Node_811064{{&Node_811050.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_LHandWeaponInfo>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_RHandWeaponInfo, 0x7DC);
    static Glacier::RTP::cProperty Node_811078{{&Node_811064.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_RHandWeaponInfo>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bReloadIng, 0x102B);
    static Glacier::RTP::cProperty Node_81108C{{&Node_811078.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bReloadIng>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bOneHandReloading, 0x102A);
    static Glacier::RTP::cProperty Node_8110A0{{&Node_81108C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bOneHandReloading>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bUseItemUBAnim, 0x1029);
    static Glacier::RTP::cProperty Node_8110B4{{&Node_8110A0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bUseItemUBAnim>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bFireTargetCallBackWait, 0x1028);
    static Glacier::RTP::cProperty Node_8110C8{{&Node_8110B4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bFireTargetCallBackWait>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pEscort, 0x1024);
    static Glacier::RTP::cProperty Node_8110DC{{&Node_8110C8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pEscort>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iOnFirstPersonModeForceThirdPersonModeCount, 0xFF5);
    static Glacier::RTP::cProperty Node_8110F0{{&Node_8110DC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iOnFirstPersonModeForceThirdPersonModeCount>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iNumAccessoryGeoms, 0xFF4);
    static Glacier::RTP::cProperty Node_811104{{&Node_8110F0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iNumAccessoryGeoms>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_aAccessoryGeoms, 0xFDC);
    static Glacier::RTP::cProperty Node_811118{{&Node_811104.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_aAccessoryGeoms>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_pCurrentSuit, 0xFD0);
    static Glacier::RTP::cProperty Node_81112C{{&Node_811118.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_pCurrentSuit>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bAllowHeadShotsAgainstHitman, 0xFCC);
    static Glacier::RTP::cProperty Node_811140{{&Node_81112C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bAllowHeadShotsAgainstHitman>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iHitmanHitpoints, 0xFC8);
    static Glacier::RTP::cProperty Node_811154{{&Node_811140.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iHitmanHitpoints>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fLockPickTimeMultiplier, 0xFC4);
    static Glacier::RTP::cProperty Node_811168{{&Node_811154.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fLockPickTimeMultiplier>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fFallingDamageMultiplier, 0xFC0);
    static Glacier::RTP::cProperty Node_81117C{{&Node_811168.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fFallingDamageMultiplier>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iStrangleCount, 0xFBC);
    static Glacier::RTP::cProperty Node_811190{{&Node_81117C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iStrangleCount>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iKnifeCount, 0xFB8);
    static Glacier::RTP::cProperty Node_8111A4{{&Node_811190.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iKnifeCount>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bPostInit, 0xFB4);
    static Glacier::RTP::cProperty Node_8111B8{{&Node_8111A4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bPostInit>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fAdrenalineTimer, 0xFB0);
    static Glacier::RTP::cProperty Node_8111CC{{&Node_8111B8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fAdrenalineTimer>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fAdrenalineHitpoints, 0xFAC);
    static Glacier::RTP::cProperty Node_8111E0{{&Node_8111CC.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fAdrenalineHitpoints>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fHitpointsMax, 0xFA8);
    static Glacier::RTP::cProperty Node_8111F4{{&Node_8111E0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fHitpointsMax>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fHitpoints, 0xFA4);
    static Glacier::RTP::cProperty Node_811208{{&Node_8111F4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fHitpoints>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fTurnSpeed, 0xFA0);
    static Glacier::RTP::cProperty Node_81121C{{&Node_811208.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fTurnSpeed>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttLastUpdateActionControl, 0xF9C);
    static Glacier::RTP::cProperty Node_811230{{&Node_81121C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttLastUpdateActionControl>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttLastHitAnimTime, 0xF98);
    static Glacier::RTP::cProperty Node_811244{{&Node_811230.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttLastHitAnimTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttCrouchSneakStartTime, 0xF94);
    static Glacier::RTP::cProperty Node_811258{{&Node_811244.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttCrouchSneakStartTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttDeathCutsequenceTime, 0xF90);
    static Glacier::RTP::cProperty Node_81126C{{&Node_811258.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttDeathCutsequenceTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_ttDamageGraceTime, 0xF8C);
    static Glacier::RTP::cProperty Node_811280{{&Node_81126C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_ttDamageGraceTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_fMapClosedTime, 0xF88);
    static Glacier::RTP::cProperty Node_811294{{&Node_811280.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_fMapClosedTime>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iLastObjectVisibleFlags, 0xB84);
    static Glacier::RTP::cProperty Node_8112A8{{&Node_811294.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iLastObjectVisibleFlags>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_iObjectVisibleFlags, 0xB7C);
    static Glacier::RTP::cProperty Node_8112BC{{&Node_8112A8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_iObjectVisibleFlags>::Table};
    RE_VERIFY_OFFSET(ZHitman3, bSwapBack, 0xB78);
    static Glacier::RTP::cProperty Node_8112D0{{&Node_8112BC.m_Node, nullptr, 2}, &Binding<&ZHitman3::bSwapBack>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_rThis, 0xB74);
    static Glacier::RTP::cProperty Node_8112E4{{&Node_8112D0.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_rThis>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_bFakeScopeMode, 0xB70);
    static Glacier::RTP::cProperty Node_8112F8{{&Node_8112E4.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_bFakeScopeMode>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_LastStatus, 0xB6C);
    static Glacier::RTP::cProperty Node_81130C{{&Node_8112F8.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_LastStatus>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_LastStatusExtended, 0xB68);
    static Glacier::RTP::cProperty Node_811320{{&Node_81130C.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_LastStatusExtended>::Table};
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtended, 0xB64);
    static Glacier::RTP::cProperty Node_811334{{&Node_811320.m_Node, nullptr, 2}, &Binding<&ZHitman3::m_CurrentStatusExtended>::Table};
}
namespace Hitman
{
    Glacier::RTP::cNode* GetHitmanPropertyHead() { return &HitmanProperties::Node_811334.m_Node; }
    const Glacier::RTP::ZPropertyInfo& ZHitman3::GetProperties() const { return Info; }
}
