#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZScatterObj.h>
#include <Glacier/Geom/ZGeomValidator.h>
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
