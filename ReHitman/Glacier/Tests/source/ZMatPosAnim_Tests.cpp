#include <Glacier/Animation/ZMatPosAnim.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

using namespace Glacier;

namespace Glacier
{
    extern ZROUTCLASSINFO ZGEOM_MatPosAnim_ClassInfo;
}

class ZMatPosAnimTest : public Tests::EngineFixture
{
};

TEST_F(ZMatPosAnimTest, ConstructorMatchesPcDefaults)
{
    ZEventBuffer eventBuffer(1024);
    ZMatPosAnim animation;
    animation.InitBaseConRout(&ZGEOM_MatPosAnim_ClassInfo);

    EXPECT_EQ(animation.m_msgActivate, 0);
    EXPECT_EQ(animation.m_vOffset, ZVector3());
    EXPECT_TRUE(animation.m_bDelete);
    EXPECT_FALSE(animation.m_bDeactivate);
    EXPECT_FALSE(animation.m_bDeleteEmptyParent);
    EXPECT_FALSE(animation.m_bRunOffScreen);
    EXPECT_FALSE(animation.m_bRotFix);
    EXPECT_TRUE(animation.m_bLoop);
    EXPECT_FALSE(animation.m_bGetMatPos);
    EXPECT_TRUE(animation.m_bRelative);
    EXPECT_TRUE(animation.m_bAutoStart);
    EXPECT_TRUE(animation.m_bActive);
    EXPECT_EQ(animation.m_fStopTime.secs, 0);
    EXPECT_FLOAT_EQ(animation.m_fElapsedTime, 0.0f);
    EXPECT_FLOAT_EQ(animation.m_fMaxKeyDistOnCam, 0.0f);
    EXPECT_FLOAT_EQ(animation.m_fFPS, 25.0f);
    EXPECT_EQ(animation.m_lFrameStart, 0);
    EXPECT_EQ(animation.m_lFrameEnd, 0);
    EXPECT_EQ(animation.m_Phase, ZMatPosAnim::eNeutral);
}

TEST_F(ZMatPosAnimTest, SetRotMatCopiesMatrix)
{
    ZEventBuffer eventBuffer(1024);
    ZMatPosAnim animation;
    animation.InitBaseConRout(&ZGEOM_MatPosAnim_ClassInfo);
    ZMat3x3 matrix(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f);

    animation.SetRotMat(matrix.data);

    EXPECT_EQ(animation.m_mRotMat, matrix);
}

TEST_F(ZMatPosAnimTest, PropertyChainHasAllPcEntries)
{
    const RTP::cNode* property = ZMatPosAnim::Info.First;
    int count = 0;
    while (property)
    {
        ++count;
        property = property->m_Next;
    }

    EXPECT_EQ(count, 22);
    ASSERT_NE(ZMatPosAnim::Info.First, nullptr);
    EXPECT_STREQ(ZMatPosAnim::Info.First->m_Name, "m_msgActivate");
}

TEST_F(ZMatPosAnimTest, CopyDataMatchesPcCopiedFields)
{
    ZEventBuffer eventBuffer(1024);
    ZMatPosAnim source;
    ZMatPosAnim target;
    source.InitBaseConRout(&ZGEOM_MatPosAnim_ClassInfo);
    target.InitBaseConRout(&ZGEOM_MatPosAnim_ClassInfo);
    source.m_msgActivate = 123;
    source.m_vOffset = ZVector3(1.0f, 2.0f, 3.0f);
    source.m_bDelete = false;
    source.m_bDeactivate = true;
    source.m_bRunOffScreen = true;
    source.m_bLoop = false;
    source.m_bGetMatPos = true;
    source.m_bRelative = false;
    source.m_bAutoStart = false;
    source.m_bActive = false;
    source.m_fStopTime.secs = 77;
    source.m_fElapsedTime = 4.0f;
    source.m_fMaxKeyDistOnCam = 8.0f;
    source.m_fFPS = 30.0f;
    source.m_lFrameStart = 2;
    source.m_lFrameEnd = 12;

    target.CopyData(&source);

    EXPECT_EQ(target.m_msgActivate, 123);
    EXPECT_EQ(target.m_vOffset, source.m_vOffset);
    EXPECT_EQ(target.m_bDelete, source.m_bDelete);
    EXPECT_EQ(target.m_bDeactivate, source.m_bDeactivate);
    EXPECT_EQ(target.m_bRunOffScreen, source.m_bRunOffScreen);
    EXPECT_EQ(target.m_bLoop, source.m_bLoop);
    EXPECT_EQ(target.m_bGetMatPos, source.m_bGetMatPos);
    EXPECT_EQ(target.m_bRelative, source.m_bRelative);
    EXPECT_EQ(target.m_bAutoStart, source.m_bAutoStart);
    EXPECT_EQ(target.m_bActive, source.m_bActive);
    EXPECT_EQ(target.m_fStopTime.secs, 77);
    EXPECT_FLOAT_EQ(target.m_fElapsedTime, 4.0f);
    EXPECT_FLOAT_EQ(target.m_fMaxKeyDistOnCam, 8.0f);
    EXPECT_FLOAT_EQ(target.m_fFPS, 30.0f);
    EXPECT_EQ(target.m_lFrameStart, 2);
    EXPECT_EQ(target.m_lFrameEnd, 12);
}
