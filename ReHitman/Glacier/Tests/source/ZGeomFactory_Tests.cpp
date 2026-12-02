#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZScatterObj.h>
#include <Glacier/Geom/ZGeomValidator.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/GUI/Font/ZKerningFont.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeControl.h>
#include <BloodMoney/Game/ZPlaceBomb.h>
#include <BloodMoney/Background/ZHFlow.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>
#include <type_traits>
#include <vector>

TEST(ZGeomFactory, PlaceBombRegistrationAndAnonymousPcSchema)
{
    using namespace Glacier;
    using Hitman::ZPlaceBomb;
    EXPECT_EQ(sizeof(ZPlaceBomb), 0x70u);
    for (const char* alias : {"PlaceBomb", "ZGEOM_PlaceBomb"})
    {
        const auto* registration = ZBaseConRout::GetFactory().Find(alias);
        ASSERT_NE(registration, nullptr);
        EXPECT_STREQ(registration->RoutName(), "PlaceBomb");
        EXPECT_STREQ(registration->m_szGeomName, "ZGEOM");
        EXPECT_EQ(registration->Size(), 0x70u);
        EXPECT_EQ(registration->RoutCases(), 32u);
        EXPECT_EQ(registration->m_lPrio, 0);
    }
    EXPECT_EQ(ZPlaceBomb::Info.Name, nullptr);
    EXPECT_EQ(ZPlaceBomb::Info.Super, &ZEventBase::Info);
    const uintptr_t offsets[] = {0x2C, 0x48, 0x4C, 0x50, 0x54, 0x58};
    const unsigned filters[] = {1, 1, 1, 1, 2, 2};
    const void* tables[] = {&RTP::VirtualTables::Data_REFTAB, &RTP::VirtualTables::Data_ZGEOMREF,
        &RTP::VirtualTables::Enum, &RTP::VirtualTables::Data_bool,
        &RTP::VirtualTables::Data_ZAction_ptr, &RTP::VirtualTables::Data_ZGEOM_ptr};
    auto* node = ZPlaceBomb::Info.First;
    for (unsigned i = 0; i < 6; ++i)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, filters[i]);
        const auto* property = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offsets[i]);
        EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[i]);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST(ZGeomFactory, GroupBoxCheckIsSeparateFromInheritedNonConstApi)
{
    using namespace Glacier;
    using GroupCheck = bool (ZGROUP::*)(const ZMat3x3&, const ZVector3&, const float*) const;
    using GeomCheck = bool (ZGEOM::*)(const ZMat3x3&, const ZVector3&, const float*);
    using ObjectCheck = bool (ZSTDOBJ::*)(const ZMat3x3&, const ZVector3&, const float*);
    using BoxCheck = bool (ZBoxPrimitive::*)(const ZMat3x3&, const ZVector3&, const float*);

    EXPECT_TRUE((std::is_same_v<decltype(&ZGROUP::CheckBoxInside), GroupCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZGEOM::CheckBoxInside), GeomCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZSTDOBJ::CheckBoxInside), ObjectCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZBoxPrimitive::CheckBoxInside), BoxCheck>));
}

// Regression harness for file-scope ZFactoryProducer registration.
TEST(ZGeomFactory, ReferencedClassesAreRegistered)
{
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Glacier::ZSNDOBJ::m_TypeId), nullptr);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Glacier::ZLINEOBJ::m_TypeId), nullptr);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Glacier::ZCAMERA::m_TypeId), nullptr);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Glacier::ZScatterObj::m_TypeId), nullptr);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Glacier::ZKerningFont::m_TypeId), nullptr);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(Hitman::ZHM3WeaponUpgradeControl::m_TypeId), nullptr);
}

// Enumerate everything the factory actually holds.
TEST(ZGeomFactory, Enumerate)
{
    int count = 0;
    for (auto it = Glacier::ZGEOM::GetFactory().Begin(); it != Glacier::ZGEOM::GetFactory().End(); ++it)
    {
        printf("  registered: id=0x%X name=%s\n", it->m_lType, it->m_szClassInfoName);
        ++count;
    }
    printf("ZGEOM factory total: %d producers\n", count);
    EXPECT_GT(count, 0);
}

// Control probe: ZSTDOBJ.cpp lives in the static library. If this fails too,
// the factory itself is broken rather than the per-TU registration.
TEST(ZGeomFactory, ZSTDOBJ_RegistrationControl)
{
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(0x200002u), nullptr);
}

TEST(ZGeomFactory, ZWINDOWPropertiesMatchPcChain)
{
    using namespace Glacier;

    EXPECT_EQ(ZWINDOW::Info.Super, &ZWINGROUP::Info);
    EXPECT_EQ(ZWINGROUP::Info.First, nullptr);
    EXPECT_EQ(ZWINGROUP::Info.Super, &ZGROUP::Info);

    const auto* defaultFocus = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(ZWINDOW::Info.First);
    ASSERT_NE(defaultFocus, nullptr);
    EXPECT_STREQ(defaultFocus->m_Node.m_Name, "m_rDefaultFocus");
    EXPECT_EQ(defaultFocus->m_Node.m_Filter, 1u);
    EXPECT_EQ(defaultFocus->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(defaultFocus->m_Offset), 0x50u);

    const auto* windows = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(defaultFocus->m_Node.m_Next);
    ASSERT_NE(windows, nullptr);
    EXPECT_STREQ(windows->m_Node.m_Name, "m_rWindows");
    EXPECT_EQ(windows->m_Node.m_Filter, 1u);
    EXPECT_EQ(windows->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(windows->m_Offset), 0x54u);
    EXPECT_EQ(windows->m_Node.m_Next, nullptr);
}

TEST(ZGeomFactory, ZCAMERAPropertiesMatchPcChain)
{
    using namespace Glacier;

    struct ExpectedProperty
    {
        const char* Name;
        uint32_t Filter;
    };

    static constexpr ExpectedProperty Expected[]{
        {"m_AlwaysDrawGeoms", 2}, {"m_lNrAlwaysDrawGeoms", 2}, {"CameraType", 2},
        {"m_vScale", 2}, {"CameraCon", 2}, {"CameraListPri", 2}, {"ScrSize", 2},
        {"Pers", 2}, {"FOVFirstPerson", 2}, {"m_TargetLen", 3}, {"Near", 3},
        {"Far", 3}, {"BackCol", 2}, {"m_uBorderColor", 3}, {"m_fFogNear", 3},
        {"m_fFogFar", 3}, {"m_pCurrentRoom", 2}, {"m_rCameraRoot", 2},
        {"AspectType", 1}, {"DisableGates", 1}, {"FogEnabled", 1}, {"FOV", 1},
        {"WinPos", 1}, {"TargetSubWindow", 1}, {"WindowListPrio", 1},
        {"BackColor", 1}, {"m_fViewport", 2}, {"m_fViewAspect", 2},
        {"m_fLightMultiplier", 2}, {"m_fOldLightMultiplier", 2},
        {"m_pCurrentRoomHint", 2}, {"m_bWideScreen", 2},
    };

    EXPECT_EQ(ZCAMERA::Info.Super, &ZGEOM::Info);
    const RTP::cNode* property = ZCAMERA::Info.First;
    for (const ExpectedProperty& expected : Expected)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_STREQ(property->m_Name, expected.Name);
        EXPECT_EQ(property->m_Filter, expected.Filter) << expected.Name;
        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);
}

TEST(ZGeomFactory, ZSNDOBJPropertiesMatchPcTable)
{
    using namespace Glacier;

    EXPECT_EQ(ZSNDOBJ::Info.Super, &ZSTDOBJ::Info);

    const auto* audioRef = reinterpret_cast<const RTP::ZDataProperty<ZAUDIOREF>*>(ZSNDOBJ::Info.First);
    ASSERT_NE(audioRef, nullptr);
    EXPECT_EQ(audioRef->m_Node.m_Filter, 3u);
    EXPECT_EQ(audioRef->m_VirtualTable, &RTP::VirtualTables::Data_ZAUDIOREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(audioRef->m_Offset), 0xCu);

    const auto* soundRef = reinterpret_cast<const RTP::ZDataProperty<uint32_t>*>(audioRef->m_Node.m_Next);
    ASSERT_NE(soundRef, nullptr);
    EXPECT_EQ(soundRef->m_Node.m_Filter, 2u);
    EXPECT_EQ(soundRef->m_VirtualTable, &RTP::VirtualTables::Data_uint);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(soundRef->m_Offset), 0x10u);

    const auto* playable = reinterpret_cast<const RTP::ZDataProperty<bool>*>(soundRef->m_Node.m_Next);
    ASSERT_NE(playable, nullptr);
    EXPECT_EQ(playable->m_Node.m_Filter, 2u);
    EXPECT_EQ(playable->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(playable->m_Offset), 0x14u);

    const auto* active = reinterpret_cast<const RTP::ZDataProperty<bool>*>(playable->m_Node.m_Next);
    ASSERT_NE(active, nullptr);
    EXPECT_EQ(active->m_Node.m_Filter, 2u);
    EXPECT_EQ(active->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(active->m_Offset), 0x15u);
    EXPECT_EQ(active->m_Node.m_Next, nullptr);
}

TEST(ZGeomFactory, Hm3WeaponFamilyRegistrationsAndPropertyBasesMatchPc)
{
    using namespace Hitman;
    auto& factory = Glacier::ZGEOM::GetFactory();
    EXPECT_NE(factory.Find(ZHM3ItemWeapon::m_TypeId), nullptr);
    EXPECT_NE(factory.Find(ZHM3ItemBomb::m_TypeId), nullptr);
    EXPECT_NE(factory.Find(ZHM3ItemWeaponCustom::m_TypeId), nullptr);
    EXPECT_EQ(ZHM3ItemBomb::Info.Super, &ZHM3ItemWeapon::Info);
    EXPECT_EQ(ZHM3ItemWeaponCustom::Info.Super, &ZHM3ItemWeapon::Info);
    EXPECT_EQ(ZHM3ItemWeapon::Info.Super, &Glacier::ZItemWeapon::Info);
}

TEST(ZGeomFactory, Hm3WeaponFamilyLayoutsMatchPc)
{
    using namespace Hitman;
    EXPECT_EQ(sizeof(Glacier::ZItemWeapon), 0xDCu);
    EXPECT_EQ(sizeof(ZHM3ItemWeapon), 0x15Cu);
    EXPECT_EQ(sizeof(ZHM3ItemBomb), 0x2A0u);
    EXPECT_EQ(sizeof(ZHM3ItemWeaponCustom), 0x1C0u);
    EXPECT_EQ(offsetof(ZHM3ItemWeapon, m_pGround), 0x124u);
    EXPECT_EQ(offsetof(ZHM3ItemBomb, m_bExploded), 0x15Cu);
    EXPECT_EQ(offsetof(ZHM3ItemBomb, m_pTargets), 0x164u);
    EXPECT_EQ(offsetof(ZHM3ItemBomb, m_Lines), 0x1E8u);
    EXPECT_EQ(offsetof(ZHM3ItemBomb, m_pPlaceBombActionGeom), 0x294u);
    EXPECT_EQ(offsetof(ZHM3ItemWeaponCustom, m_VisibleBones), 0x15Cu);
    EXPECT_EQ(offsetof(ZHM3ItemWeaponCustom, m_nNumOfReloads), 0x1BCu);
    EXPECT_EQ(sizeof(ZHFlow), 0x1B60u);
    EXPECT_EQ(sizeof(ZHFlow::ZFlowInstance), 0x24u);
    EXPECT_EQ(sizeof(ZHFlow::ZStateBase), 4u);
    EXPECT_EQ(offsetof(ZHFlow::ZFlowInstance, m_iScheduleInterval), 8u);
}

TEST(ZGeomFactory, Hm3WeaponFamilyOverrideSignaturesRemainCompatible)
{
    using namespace Hitman;
    using BombCommand = int32_t (ZHM3ItemBomb::*)(Glacier::ZMSGID, void*);
    using WeaponCommand = int32_t (ZHM3ItemWeapon::*)(Glacier::ZMSGID, void*);
    using BombState = bool (ZHM3ItemBomb::*)(Glacier::ITEMSTATE, Glacier::CCom*);
    using WeaponState = bool (Glacier::ZItemWeapon::*)(Glacier::ITEMSTATE, Glacier::CCom*);
    using WeaponCopy = void (ZHM3ItemWeapon::*)(const Glacier::ZGEOM*);
    using ReloadName = const char* (ZHM3ItemWeapon::*)(int);
    using FireCallback = bool (ZHM3ItemWeapon::*)(Glacier::Animation::ActiveAnimation*, float, float, uint32_t);
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemBomb::ClassCommand), BombCommand>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemWeapon::ClassCommand), WeaponCommand>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemWeaponCustom::ClassCommand), WeaponCommand>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemBomb::SetState), BombState>));
    EXPECT_TRUE((std::is_same_v<decltype(&Glacier::ZItemWeapon::SetState), WeaponState>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemBomb::CopyData), WeaponCopy>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemWeapon::GetAnimNameActorReload), ReloadName>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZHM3ItemWeapon::FireAnimCallback), FireCallback>));
}

TEST(ZGeomFactory, Hm3BombPropertiesMatchPcChain)
{
    static constexpr const char* names[]{
        "m_bExploded", "m_bExploding", "m_bTimerActivated", "m_iNumberOfTargets",
        "m_pTargets", "m_iTargetCheck", "m_ttTimeToExplode", "m_iNumberOfLines",
        "m_Lines", "m_pPlaceBombActionGeom", "m_nTopEvCamId", "m_ttTopViewCamStartTime",
    };
    const auto* property = Hitman::ZHM3ItemBomb::Info.First;
    for (const char* name : names)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_STREQ(property->m_Name, name);
        EXPECT_EQ(property->m_Filter, 2u) << name;
        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);
}

TEST(ZGeomFactory, Hm3BombTargetArrayPropertyUsesBaseGeomPointers)
{
    using TargetArray = Glacier::ZBaseGeom*[30];
    const auto* node = Hitman::ZHM3ItemBomb::Info.First;
    while (node != nullptr && std::strcmp(node->m_Name, "m_pTargets") != 0)
        node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* property = reinterpret_cast<const Glacier::RTP::ZDataProperty<TargetArray>*>(node);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(Hitman::ZHM3ItemBomb, m_pTargets));
    EXPECT_EQ(std::extent_v<TargetArray>, 30u);
    EXPECT_EQ(sizeof(TargetArray), 120u);
    ASSERT_NE(property->m_VirtualTable, nullptr);
    EXPECT_NE(property->m_VirtualTable->Load, nullptr);
    EXPECT_NE(property->m_VirtualTable->Save, nullptr);
}

TEST(ZGeomFactory, Hm3BombActionGeomPropertyUsesTypedPointer)
{
    const auto* node = Hitman::ZHM3ItemBomb::Info.First;
    while (node != nullptr && std::strcmp(node->m_Name, "m_pPlaceBombActionGeom") != 0)
        node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* property = reinterpret_cast<const Glacier::RTP::ZDataProperty<Glacier::ZGEOM*>*>(node);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(Hitman::ZHM3ItemBomb, m_pPlaceBombActionGeom));
    ASSERT_NE(property->m_VirtualTable, nullptr);
    EXPECT_NE(property->m_VirtualTable->Load, nullptr);
    EXPECT_NE(property->m_VirtualTable->Save, nullptr);
}

TEST(ZGeomFactory, Hm3CustomTemplateRegistrationAndPropertyBaseMatchPc)
{
    using namespace Hitman;
    EXPECT_EQ(ZHM3ItemWeaponCustomTemplate::m_TypeId, 0x10042Cu);
    EXPECT_NE(Glacier::ZGEOM::GetFactory().Find(ZHM3ItemWeaponCustomTemplate::m_TypeId), nullptr);
    EXPECT_EQ(ZHM3ItemWeaponCustomTemplate::Info.Super, &ZHM3ItemTemplateWeapon::Info);
    EXPECT_EQ(ZHM3ItemTemplateWeapon::Info.Super, &Glacier::ZItemTemplateWeapon::Info);
}

TEST(ZGeomFactory, Hm3CustomTemplateLayoutsMatchPc)
{
    using Template = Hitman::ZHM3ItemWeaponCustomTemplate;
    EXPECT_EQ(sizeof(Hitman::ZHM3ItemTemplateWeapon), 0x1A0u);
    EXPECT_EQ(sizeof(Template), 0x1FCu);
    EXPECT_EQ(sizeof(Template::SCustomWeaponData), 0x14u);
    EXPECT_EQ(sizeof(Template::SDefaultValues), 0x38u);
    EXPECT_EQ(sizeof(Glacier::ZAnimVariationHandle), 2u);
    EXPECT_EQ(offsetof(Template, m_pUpgrades), 0x1A0u);
    EXPECT_EQ(offsetof(Template, m_pLargeClipParticleControl), 0x1A4u);
    EXPECT_EQ(offsetof(Template, m_pShellParticleControl), 0x1A8u);
    EXPECT_EQ(offsetof(Template, m_CustomData), 0x1ACu);
    EXPECT_EQ(offsetof(Template, m_DefaultValues), 0x1C0u);
    EXPECT_EQ(offsetof(Template, m_CustomHBAnimHandle), 0x1F8u);
    EXPECT_EQ(offsetof(Template::SCustomWeaponData, m_eAmmoType), 0x0Cu);
    EXPECT_EQ(offsetof(Template::SDefaultValues, m_bCanHaveMagazines), 0x21u);
    EXPECT_EQ(offsetof(Template::SDefaultValues, m_eHM3RecoilRandom), 0x24u);
    EXPECT_EQ(offsetof(Template::SDefaultValues, m_eSilencerType), 0x34u);
}

TEST(ZGeomFactory, Hm3CustomTemplatePropertiesAndPmfOffsetsMatchPc)
{
    using Template = Hitman::ZHM3ItemWeaponCustomTemplate;
    using ReferenceProperty = Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF>;
    const int subobjectDelta = Glacier::RTP::SerializableSubobjectDelta<Template>();
    const auto* upgrades = reinterpret_cast<const Glacier::RTP::ZDataProperty<Glacier::REFTAB*>*>(Template::Info.First);
    ASSERT_NE(upgrades, nullptr);
    EXPECT_STREQ(upgrades->m_Node.m_Name, "m_pUpgrades");
    EXPECT_EQ(upgrades->m_Node.m_Filter, 2u);
    EXPECT_EQ(upgrades->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_REFTAB_ptr);
    EXPECT_EQ(upgrades->m_Offset, CLASS_PROPERTY(Template, m_pUpgrades));
    EXPECT_EQ(reinterpret_cast<uintptr_t>(upgrades->m_Offset) + subobjectDelta, 0x1A0u);

    const auto* largeClip = reinterpret_cast<const ReferenceProperty*>(upgrades->m_Node.m_Next);
    ASSERT_NE(largeClip, nullptr);
    EXPECT_EQ(largeClip->m_Node.m_Name, nullptr);
    EXPECT_EQ(largeClip->m_Node.m_Filter, 1u);
    EXPECT_EQ(largeClip->m_VirtualTable, &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF);
    const ReferenceProperty::GetPMF largeGet(&Template::GetLargeClipParticle);
    const ReferenceProperty::SetPMF largeSet(&Template::SetLargeClipParticle);
    EXPECT_EQ(largeClip->m_Get.__pfn, largeGet.__pfn);
    EXPECT_EQ(largeClip->m_Set.__pfn, largeSet.__pfn);
    EXPECT_EQ(largeClip->m_Get.__delta, -subobjectDelta);
    EXPECT_EQ(largeClip->m_Set.__delta, -subobjectDelta);

    const auto* shell = reinterpret_cast<const ReferenceProperty*>(largeClip->m_Node.m_Next);
    ASSERT_NE(shell, nullptr);
    EXPECT_EQ(shell->m_Node.m_Name, nullptr);
    EXPECT_EQ(shell->m_Node.m_Filter, 1u);
    EXPECT_EQ(shell->m_VirtualTable, &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF);
    const ReferenceProperty::GetPMF shellGet(&Template::GetShellParticle);
    const ReferenceProperty::SetPMF shellSet(&Template::SetShellParticle);
    EXPECT_EQ(shell->m_Get.__pfn, shellGet.__pfn);
    EXPECT_EQ(shell->m_Set.__pfn, shellSet.__pfn);
    EXPECT_EQ(shell->m_Get.__delta, -subobjectDelta);
    EXPECT_EQ(shell->m_Set.__delta, -subobjectDelta);
    EXPECT_EQ(shell->m_Node.m_Next, nullptr);
}

TEST(ZGeomFactory, Hm3CustomPropertiesAndOffsetsMatchPc)
{
    using Custom = Hitman::ZHM3ItemWeaponCustom;
    using Bones = Hitman::ZStackArrayVisibleBones;
    EXPECT_EQ(sizeof(Bones), 0x54u);
    EXPECT_TRUE((std::is_same_v<decltype(Bones::m_Array), uint32_t[20]>));
    const int subobjectDelta = Glacier::RTP::SerializableSubobjectDelta<Custom>();
    const auto* visible = reinterpret_cast<const Glacier::RTP::ZDataProperty<Bones>*>(Custom::Info.First);
    ASSERT_NE(visible, nullptr);
    EXPECT_STREQ(visible->m_Node.m_Name, "m_VisibleBones");
    EXPECT_EQ(visible->m_Node.m_Filter, 2u);
    EXPECT_EQ(visible->m_Offset, CLASS_PROPERTY(Custom, m_VisibleBones));
    EXPECT_EQ(reinterpret_cast<uintptr_t>(visible->m_Offset) + subobjectDelta, 0x15Cu);
    ASSERT_NE(visible->m_VirtualTable, nullptr);
    EXPECT_NE(visible->m_VirtualTable->Load, nullptr);
    EXPECT_NE(visible->m_VirtualTable->Save, nullptr);
    EXPECT_NE(static_cast<const void*>(visible->m_VirtualTable),
        static_cast<const void*>(&Glacier::RTP::VirtualTables::Data_ZGEOMREF_6));

    const auto* reloads = reinterpret_cast<const Glacier::RTP::ZDataProperty<int32_t>*>(visible->m_Node.m_Next);
    ASSERT_NE(reloads, nullptr);
    EXPECT_EQ(reloads->m_Node.m_Name, nullptr);
    EXPECT_EQ(reloads->m_Node.m_Filter, 2u);
    EXPECT_EQ(reloads->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_int);
    EXPECT_EQ(reloads->m_Offset, CLASS_PROPERTY(Custom, m_nNumOfReloads));
    EXPECT_EQ(reinterpret_cast<uintptr_t>(reloads->m_Offset) + subobjectDelta, 0x1BCu);
    EXPECT_EQ(reloads->m_Node.m_Next, nullptr);
}

TEST(ZGeomFactory, Hm3CustomTemplateChangedSignaturesRemainCompatible)
{
    using Template = Hitman::ZHM3ItemWeaponCustomTemplate;
    using Parent = Hitman::ZHM3ItemTemplateWeapon;
    using Custom = Hitman::ZHM3ItemWeaponCustom;
    using TemplateFlag = bool (Template::*)();
    using ParentFlag = bool (Parent::*)();
    using RecoilHandle = Glacier::ZAnimVariationHandle (Template::*)();
    using AimHandle = Glacier::ZAnimVariationHandle (Parent::*)();
    using ReloadName = const char* (Template::*)(int);
    using ParticleControl = void* (Template::*)(bool);
    using ItemClass = uint32_t (Template::*)() const;
    using TemplateVelocity = void (Template::*)(float);
    using CustomVelocity = void (Custom::*)(float);
    EXPECT_TRUE((std::is_same_v<decltype(&Template::GetLaserIndicator), TemplateFlag>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::GetRedDot), TemplateFlag>));
    EXPECT_TRUE((std::is_same_v<decltype(&Parent::GetLaserIndicator), ParentFlag>));
    EXPECT_TRUE((std::is_same_v<decltype(&Parent::GetRedDot), ParentFlag>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::Get1stPersonRecoilId), RecoilHandle>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::Get1stPersonAimId), AimHandle>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::GetAnimNameActorReload), ReloadName>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::GetClipParticleControl), ParticleControl>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::GetItemClassId), ItemClass>));
    EXPECT_TRUE((std::is_same_v<decltype(&Template::SetMuzzleVelocity), TemplateVelocity>));
    EXPECT_TRUE((std::is_same_v<decltype(&Custom::SetMuzzleVelocity), CustomVelocity>));
}

TEST(ZGeomFactory, BaseVerifyItemTemplateSignaturesUseBoolAndConstTemplate)
{
    using ItemCheck = bool (Glacier::ZItem::*)(const Glacier::ZItemTemplate*);
    using WeaponCheck = bool (Glacier::ZItemWeapon::*)(const Glacier::ZItemTemplate*);
    using AmmoCheck = bool (Glacier::ZItemAmmo::*)(const Glacier::ZItemTemplate*);
    EXPECT_TRUE((std::is_same_v<decltype(&Glacier::ZItem::VerifyItemTemplate), ItemCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&Glacier::ZItemWeapon::VerifyItemTemplate), WeaponCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&Glacier::ZItemAmmo::VerifyItemTemplate), AmmoCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&Hitman::ZHM3ItemWeapon::VerifyItemTemplate), WeaponCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&Hitman::ZHM3ItemWeaponCustom::VerifyItemTemplate), WeaponCheck>));
    EXPECT_TRUE((std::is_same_v<decltype(&Hitman::ZHM3ItemBomb::VerifyItemTemplate), WeaponCheck>));
}

namespace
{
    // Matches the existing SerializerHelpers recording-stream pattern; no engine objects are created.
    struct Hm3UInt32ArrayOutputStream final : Glacier::IOutputSerializerStream
    {
        std::vector<uint32_t> Values;
        std::vector<EPropertyType> Headers;
        std::vector<EPropertyType> Footers;
        std::vector<Glacier::ZToken> HeaderTokens;
        Glacier::ZToken ArrayToken{Glacier::ZToken::Void};
        uint32_t ArrayCount{};
        uint32_t BeginCalls{};
        uint32_t EndCalls{};

        Hm3UInt32ArrayOutputStream() : IOutputSerializerStream(TYPE_TagsAndDictionary, CONTENT_SavedGame) {}
        ~Hm3UInt32ArrayOutputStream() override { if (!m_Finished) End(); }
        void Skip() override { ADD_FAILURE() << "Unexpected skip"; }
        void ExchangeContainer(Glacier::ZToken, unsigned int*) override { ADD_FAILURE() << "Unexpected container"; }
        void ExchangeRaw(Glacier::ZToken, void*, unsigned int) override { ADD_FAILURE() << "Unexpected raw exchange"; }
        Glacier::ZToken GetToken(const char*) override
        {
            ADD_FAILURE() << "Array exchange should use the supplied token";
            return Glacier::ZToken::Void;
        }
        void BeginArray(Glacier::ZToken token, unsigned int count) override
        {
            ArrayToken = token;
            ArrayCount = count;
            ++BeginCalls;
        }
        void EndArray() override { ++EndCalls; }
        void ExchangeHeader(Glacier::ZToken token, EPropertyType type) override
        {
            HeaderTokens.push_back(token);
            Headers.push_back(type);
        }
        void ExchangeFooter(EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(uint32_t& value) override { Values.push_back(value); }
        void ExchangeData(Glacier::ZSerializable*) override { ADD_FAILURE() << "Unexpected object"; }
        void ExchangeData(Glacier::ZBitfieldBase*, const Glacier::ZEnumInfo*) override { ADD_FAILURE() << "Unexpected bitfield"; }
        void ExchangeData(void*, const Glacier::ZEnumInfo*) override { ADD_FAILURE() << "Unexpected enum"; }
        void ExchangeData(Glacier::zstring&) override { ADD_FAILURE() << "Unexpected string"; }
        void ExchangeData(const char*&) override { ADD_FAILURE() << "Unexpected string"; }
        void ExchangeData(double&) override { ADD_FAILURE() << "Unexpected double"; }
        void ExchangeData(float&) override { ADD_FAILURE() << "Unexpected float"; }
        void ExchangeData(uint8_t&) override { ADD_FAILURE() << "Unexpected uint8"; }
        void ExchangeData(int8_t&) override { ADD_FAILURE() << "Unexpected int8"; }
        void ExchangeData(uint16_t&) override { ADD_FAILURE() << "Unexpected uint16"; }
        void ExchangeData(int16_t&) override { ADD_FAILURE() << "Unexpected int16"; }
        void ExchangeData(int32_t&) override { ADD_FAILURE() << "Unexpected signed int32"; }
        void ExchangeData(bool&) override { ADD_FAILURE() << "Unexpected bool"; }
    };
}

TEST(ZGeomFactory, Hm3VisibleBoneUInt32ArraySerializationPreservesHighBitsAndLiveCount)
{
    Hitman::ZStackArrayVisibleBones bones;
    for (auto& bone : bones.m_Array)
        bone = 0xA5A5A5A5u;
    const uint32_t expected[]{0u, 0x80000000u, 0xFFFFFFFFu, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u};
    for (uint32_t value : expected)
        bones.Push(value);

    Hm3UInt32ArrayOutputStream stream;
    stream.ExchangeArray(Glacier::ZToken(17), bones.m_Array, bones.Count());
    EXPECT_EQ(stream.BeginCalls, 1u);
    EXPECT_EQ(stream.EndCalls, 1u);
    EXPECT_EQ(stream.ArrayToken, Glacier::ZToken(17));
    EXPECT_EQ(stream.ArrayCount, 13u);
    ASSERT_EQ(stream.Values.size(), 13u);
    ASSERT_EQ(stream.Headers.size(), 13u);
    ASSERT_EQ(stream.Footers.size(), 13u);
    ASSERT_EQ(stream.HeaderTokens.size(), 13u);
    for (size_t i = 0; i < stream.Values.size(); ++i)
    {
        EXPECT_EQ(stream.Values[i], expected[i]);
        EXPECT_EQ(stream.Headers[i], Glacier::ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.Footers[i], Glacier::ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.HeaderTokens[i], Glacier::ZToken(17));
    }
    EXPECT_EQ(bones.Count(), 13u);
    EXPECT_EQ(bones.m_Array[13], 0xA5A5A5A5u);
}

TEST(ZGeomFactory, Hm3VisibleBoneEmptyUInt32ArraySerializationWritesNoElements)
{
    Hitman::ZStackArrayVisibleBones bones;
    Hm3UInt32ArrayOutputStream stream;
    stream.ExchangeArray(Glacier::ZToken::Void, bones.m_Array, bones.Count());
    EXPECT_EQ(stream.BeginCalls, 1u);
    EXPECT_EQ(stream.EndCalls, 1u);
    EXPECT_EQ(stream.ArrayToken, Glacier::ZToken::Void);
    EXPECT_EQ(stream.ArrayCount, 0u);
    EXPECT_TRUE(stream.Values.empty());
    EXPECT_TRUE(stream.Headers.empty());
    EXPECT_TRUE(stream.Footers.empty());
    EXPECT_TRUE(stream.HeaderTokens.empty());
    EXPECT_EQ(bones.Count(), 0u);
}

TEST(ZGeomFactory, Hm3VisibleBoneUInt32ArraySerializationHandlesFullCapacity)
{
    Hitman::ZStackArrayVisibleBones bones;
    for (uint32_t i = 0; i < bones.TotalNrEntries(); ++i)
        bones.Push(0x80000000u + i);
    Hm3UInt32ArrayOutputStream stream;
    stream.ExchangeArray(Glacier::ZToken::Void, bones.m_Array, bones.Count());
    EXPECT_EQ(stream.ArrayCount, 20u);
    ASSERT_EQ(stream.Values.size(), 20u);
    ASSERT_EQ(stream.Headers.size(), 20u);
    ASSERT_EQ(stream.Footers.size(), 20u);
    for (uint32_t i = 0; i < bones.TotalNrEntries(); ++i)
    {
        EXPECT_EQ(stream.Values[i], 0x80000000u + i);
        EXPECT_EQ(stream.Headers[i], Glacier::ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.Footers[i], Glacier::ISerializerStream::PT_UInt32);
    }
    EXPECT_EQ(stream.BeginCalls, 1u);
    EXPECT_EQ(stream.EndCalls, 1u);
    EXPECT_EQ(bones.Count(), 20u);
}
