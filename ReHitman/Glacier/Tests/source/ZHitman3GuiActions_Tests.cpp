#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <Glacier/IK/ZCTRLIKLNKOBJ.h>
#include <gtest/gtest.h>
#include <type_traits>

namespace Hitman::GuiActions
{
    double AngleDegrees(double dot);
}

namespace
{
    using Hitman::ZHitman3;
    using Glacier::ZAction;
    using Glacier::ZMat3x3;
    using Glacier::ZVector3;

    // These must name declarations on Hitman, not silently inherited base members.
    static_assert(std::is_same_v<decltype(&ZHitman3::CanOperateObject),
        bool (ZHitman3::*)(ZAction*, ZMat3x3&, ZVector3&, bool)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::OperateObject),
        void (ZHitman3::*)(ZAction*)>);
    static_assert(std::is_same_v<decltype(&Glacier::ZCTRLIKLNKOBJ::CanOperateObject),
        bool (Glacier::ZCTRLIKLNKOBJ::*)(ZAction*, ZMat3x3&, ZVector3&, bool)>);
    static_assert(std::is_same_v<decltype(&Glacier::ZCTRLIKLNKOBJ::OperateObject),
        void (Glacier::ZCTRLIKLNKOBJ::*)(ZAction*)>);
    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(Glacier::SBodyGMR) == 0x24);
    static_assert(sizeof(Hitman::SPeekKeyHoleRequest) == 0x3C);
    static_assert(sizeof(Hitman::SDoorPickLockRequest) == 0x18);

    RE_VERIFY_OFFSET(ZHitman3, m_pGrab, 0xFF8);
    RE_VERIFY_OFFSET(ZHitman3, m_GrabData, 0xFFC);
    RE_VERIFY_OFFSET(ZHitman3, m_BoneGrabIndex, 0x1020);
    RE_VERIFY_OFFSET(ZHitman3, m_pElevatorStrangleTarget, 0x1378);
    RE_VERIFY_OFFSET(Glacier::SBodyGMR, target, 0xC);
    RE_VERIFY_OFFSET(Glacier::SBodyGMR, grabbing, 0x1C);
    RE_VERIFY_OFFSET(Glacier::SBodyGMR, par, 0x1E);
    RE_VERIFY_OFFSET(Hitman::SPeekKeyHoleRequest, bDeny, 0x38);
    RE_VERIFY_OFFSET(Hitman::SDoorPickLockRequest, bUnlocked, 0x14);

    TEST(ZHitman3GuiActions, ForwardAngleIsZero)
    {
        EXPECT_DOUBLE_EQ(Hitman::GuiActions::AngleDegrees(1.0), 0.0);
        EXPECT_DOUBLE_EQ(Hitman::GuiActions::AngleDegrees(1.000001), 0.0);
    }

    TEST(ZHitman3GuiActions, SideAndBackAnglesUseNativeScale)
    {
        EXPECT_NEAR(Hitman::GuiActions::AngleDegrees(0.0), 90.0, 0.00002);
        EXPECT_NEAR(Hitman::GuiActions::AngleDegrees(-1.0), 180.0, 0.00003);
        EXPECT_NEAR(Hitman::GuiActions::AngleDegrees(-1.000001), 180.0, 0.00003);
    }

    TEST(ZHitman3GuiActions, AcosConsumesTheStoredFloat)
    {
        const double dot = 0.5000000001;
        EXPECT_DOUBLE_EQ(Hitman::GuiActions::AngleDegrees(dot), Hitman::GuiActions::AngleDegrees(0.5));
        EXPECT_NEAR(Hitman::GuiActions::AngleDegrees(dot), 60.0, 0.00002);
    }
}
