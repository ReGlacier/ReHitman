#include <Glacier/RTP/Base.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <gtest/gtest.h>

#include <cstring>
#include <cstdint>

TEST(ZRawData, SetSizeAllocatesAndReleasesRawStorage)
{
    Glacier::ZRawData data;

    data.SetSize(11273);
    ASSERT_NE(data.m_Data, nullptr);
    EXPECT_EQ(data.m_Size, 11273u);
    std::memset(data.m_Data, 0x5A, data.m_Size);

    data.SetSize(32);
    ASSERT_NE(data.m_Data, nullptr);
    EXPECT_EQ(data.m_Size, 32u);
    std::memset(data.m_Data, 0xA5, data.m_Size);

    data.SetSize(0);
    EXPECT_EQ(data.m_Data, nullptr);
    EXPECT_EQ(data.m_Size, 0u);
}

// Regression guard for the {pfn, delta} virtual-property ABI. The loaders call
// `this = &object + delta`, so the stored delta must negate the offset of the
// (possibly empty) ZSerializableBase subobject inside the owner class. If MSVC
// shifts the empty base past the vfptr, a hardcoded delta 0 hands the setter a
// `this` 4 bytes past the owner, which reads garbage (null m_baseGeom crash in
// ZBaseGeom::SetMat while loading ROOT's Matrix property).
TEST(RTPDataProperty, EncodedOffsetIsRelativeToSerializableSubobject)
{
    const Glacier::RTP::cNode* pWindNode = nullptr;
    for (const Glacier::RTP::cNode* pNode = Glacier::ZROOM::Info.First; pNode && !pWindNode; pNode = pNode->m_Next)
    {
        if (std::strcmp(pNode->m_Name, "m_vWind") == 0)
            pWindNode = pNode;
    }
    ASSERT_NE(pWindNode, nullptr);

    const auto* pWind = reinterpret_cast<const Glacier::RTP::ZDataProperty<float[3]>*>(pWindNode);
    const auto encodedOffset = reinterpret_cast<uintptr_t>(pWind->m_Offset);
    EXPECT_EQ(encodedOffset, 0x134u);
    EXPECT_EQ(encodedOffset + sizeof(float[3]), sizeof(Glacier::ZROOM) - sizeof(void*));
}

TEST(RTPVirtualProperty, PmfDeltaNegatesSerializableSubobjectOffset)
{
    alignas(Glacier::ZGEOM) unsigned char storage[sizeof(Glacier::ZGEOM)] = {};
    const auto* pOwner = reinterpret_cast<const Glacier::ZGEOM*>(storage);
    const auto subDelta = static_cast<int>(
        reinterpret_cast<const uint8_t*>(static_cast<const Glacier::ZSerializableBase*>(pOwner)) - storage);

    printf("ZGEOM: sizeof=%zu, ZSerializableBase subobject delta=%d, PMF size=%zu\n",
           sizeof(Glacier::ZGEOM), subDelta, sizeof(void (Glacier::ZSerializableBase::*)(const float(&)[9])));

    const Glacier::RTP::cNode* pMatrixNode = nullptr;
    for (const Glacier::RTP::cNode* pNode = Glacier::ZGEOM::Info.First; pNode && !pMatrixNode; pNode = pNode->m_Next)
    {
        if (std::strcmp(pNode->m_Name, "Matrix") == 0)
            pMatrixNode = pNode;
    }
    ASSERT_NE(pMatrixNode, nullptr);

    const auto* pMatrix = reinterpret_cast<const Glacier::RTP::ZVirtualProperty<float[9]>*>(pMatrixNode);
    EXPECT_EQ(pMatrix->m_Get.__delta, -subDelta);
    EXPECT_EQ(pMatrix->m_Set.__delta, -subDelta);
}
