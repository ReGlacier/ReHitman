#include <Glacier/RTP/Base.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Elevator/CElevatorPanel.h>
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

TEST(RTPDataProperty, HmAsLadderPermissionUsesPcBoolExchanger)
{
    const auto* node = Hitman::ZHM3HmAs::Info.First;
    // PC 0x807464 -> ... -> 0x8073D4, the eighth own property.
    for (int i = 0; i < 7; ++i)
    {
        ASSERT_NE(node, nullptr);
        node = node->m_Next;
    }
    ASSERT_NE(node, nullptr);
    const auto* property = reinterpret_cast<const Glacier::RTP::ZDataProperty<bool>*>(node);
    EXPECT_EQ(property->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_bool);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(Hitman::ZHM3HmAs, m_bMayUseLadders));
    EXPECT_EQ(node->m_Filter, 1u);
    ASSERT_NE(node->m_Next, nullptr);
    EXPECT_EQ(node->m_Next->m_Next, nullptr);
}

TEST(RTPVirtualProperty, Hm3CameraMatchesPcPropertyChain)
{
    using Camera = Hitman::ZHM3Camera;
    using Property = Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF>;

    EXPECT_EQ(Camera::Info.Super, &Glacier::ZEventBase::Info);
    EXPECT_EQ(Camera::Info.Name, nullptr);

    const auto* node = Camera::Info.First;
    for (int i = 0; i < 7; ++i)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 2u);
        node = node->m_Next;
    }

    // PC 0x80FCC4 must continue to 0x815F80 -> 0x816E88, not terminate.
    const Property::GetPMF expectedGet = &Camera::RejectCameraReferenceRead;
    const Property::SetPMF expectedSetters[] = {
        &Camera::SetOverlayCameraProperty,
        &Camera::SetScopeCameraClassGeomProperty,
    };
    for (const auto& expectedSet : expectedSetters)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        const auto* property = reinterpret_cast<const Property*>(node);
        EXPECT_EQ(property->m_VirtualTable, &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF);
        EXPECT_EQ(property->m_Get.__pfn, expectedGet.__pfn);
        EXPECT_EQ(property->m_Get.__delta, expectedGet.__delta);
        EXPECT_EQ(property->m_Set.__pfn, expectedSet.__pfn);
        EXPECT_EQ(property->m_Set.__delta, expectedSet.__delta);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST(RTPVirtualProperty, ElevatorPanelMatchesPcPropertyChain)
{
    using Panel = Hitman::CElevatorPanel;
    using ReferenceProperty = Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF>;

    EXPECT_EQ(Panel::Info.Super, &Glacier::ZEventBase::Info);
    EXPECT_EQ(Panel::Info.Name, nullptr);

    const auto* node = Panel::Info.First;
    ASSERT_NE(node, nullptr);
    const auto* sound = reinterpret_cast<const Glacier::RTP::ZDataProperty<uint32_t>*>(node);
    EXPECT_EQ(sound->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_uint);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(sound->m_Offset), 0x2Cu);

    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* targets = reinterpret_cast<const ReferenceProperty*>(node);
    EXPECT_EQ(targets->m_VirtualTable, &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF);
    const ReferenceProperty::GetPMF expectedGet = &Panel::GetTargets;
    const ReferenceProperty::SetPMF expectedSet = &Panel::SetTargets;
    EXPECT_EQ(targets->m_Get.__pfn, expectedGet.__pfn);
    EXPECT_EQ(targets->m_Get.__delta, expectedGet.__delta);
    EXPECT_EQ(targets->m_Set.__pfn, expectedSet.__pfn);
    EXPECT_EQ(targets->m_Set.__delta, expectedSet.__delta);

    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* house = reinterpret_cast<const Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF>*>(node);
    EXPECT_EQ(house->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(house->m_Offset), 0x60u);

    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* call = reinterpret_cast<const Glacier::RTP::ZDataProperty<Glacier::ZMsg>*>(node);
    EXPECT_EQ(call->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_ZMsg);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(call->m_Offset), 0x64u);
    EXPECT_EQ(node->m_Next, nullptr);

    for (node = Panel::Info.First; node; node = node->m_Next)
    {
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
    }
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
