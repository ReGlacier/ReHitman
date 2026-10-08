#include <Glacier/Geom/ZGEOM.h>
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
#include <gtest/gtest.h>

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
