#include <BloodMoney/Game/ZTie.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/ZQElemsBuffer.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using Hitman::ZTie;

    static_assert(sizeof(ZTie) == 0xB4);

    static_assert(std::is_base_of_v<ZCloth, ZTie>);
    static_assert(std::is_same_v<decltype(&ZTie::ClassInit), void (ZCloth::*)()>);
    static_assert(std::is_same_v<decltype(&ZTie::Initialize), void (ZCloth::*)(bool)>);
    static_assert(std::is_same_v<decltype(&ZTie::CopyData), void (ZGEOM::*)(const ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZTie::WantViewPrimHide),
        bool (ZTie::*)(uint8_t, bool) const>);
    static_assert(std::is_same_v<decltype(&ZTie::WantViewPrimHideMirrors),
        bool (ZTie::*)(uint8_t) const>);

    class TieInitProbe final : public ZTie
    {
    public:
        using ZTie::ZTie;
        void Initialize(bool initializeProperties) override
        {
            ++Calls;
            Properties = initializeProperties;
        }
        int Calls = 0;
        bool Properties = false;
    };

    class TiePropertyStream final : public ISerializerStream
    {
    public:
        explicit TiePropertyStream(bool saving)
            : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame), Saving(saving) {}
        ~TiePropertyStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            EXPECT_EQ(name, nullptr);
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            EXPECT_EQ(type, PT_Bool);
            ++Headers;
        }
        void ExchangeFooter(EPropertyType type) override
        {
            EXPECT_EQ(type, PT_Bool);
            ++Footers;
        }
        void ExchangeData(bool& value) override
        {
            ASSERT_LT(Calls, 2);
            Addresses[Calls] = &value;
            if (Saving) Values[Calls] = value;
            else value = Values[Calls];
            ++Calls;
        }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }

        bool Saving;
        bool Values[2]{};
        bool* Addresses[2]{};
        int Calls = 0;
        int Headers = 0;
        int Footers = 0;
    };

    class TieTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 4, 32768, 4096, 8192);
            Tie = Make<ZTie>();
        }

        void TearDown() override
        {
            while (Count)
            {
                auto* tie = Objects[--Count];
                const bool pooled = Pooled[Count];
                auto* base = tie->BaseGeom();
                // Native Initialize supplies this buffer; these isolated tests do not run the cloth runtime.
                tie->m_pCollisionPlanes2 = nullptr;
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                if (pooled)
                {
                    tie->~ZTie();
                    ZGeomBuffer::Instance().m_pExtraGeomElems->Remove(tie, sizeof(ZTie));
                }
                else
                    ZUniMemory::Delete(tie);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* tie = ZUniMemory::New<T>("tie test", base);
            // This fixture does not run the native initializer that supplies the workspace.
            tie->m_pCollisionPlanes2 = nullptr;
            Objects[Count++] = tie;
            return tie;
        }

        ZTie* Tie = nullptr;
        ZTie* Objects[4]{};
        bool Pooled[4]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST(TieMetadata, PcFactoryAndPropertyChain)
{
    EXPECT_EQ(offsetof(ZTie, m_bHidden), 0xB0u);
    EXPECT_EQ(offsetof(ZTie, m_bHiddenInMirror), 0xB1u);
    EXPECT_EQ(ZTie::m_TypeId, 0x20011Cu);
    EXPECT_STREQ(ZTie::FactoryName, "ZTie");
    auto* producer = ZGEOM::GetFactory().Find(ZTie::m_TypeId);
    ASSERT_NE(producer, nullptr);
    EXPECT_EQ(producer->Size(), 0xB4u);
    EXPECT_STREQ(producer->ParentClass(), "ZCloth");
    EXPECT_EQ(ZTie::m_OldClassInfo, static_cast<ZGEOMCLASSINFO*>(producer));
    EXPECT_EQ(ZTie::Info.Name, nullptr);
    EXPECT_EQ(ZTie::Info.Super, &ZCloth::Info);

    auto* hidden = reinterpret_cast<const RTP::ZDataProperty<bool>*>(ZTie::Info.First);
    ASSERT_NE(hidden, nullptr);
    EXPECT_EQ(hidden->m_Node.m_Name, nullptr);
    EXPECT_EQ(hidden->m_Node.m_Filter, 2u);
    EXPECT_EQ(hidden->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(hidden->m_Offset, CLASS_PROPERTY(ZTie, m_bHidden));
    auto* mirror = reinterpret_cast<const RTP::ZDataProperty<bool>*>(hidden->m_Node.m_Next);
    ASSERT_NE(mirror, nullptr);
    EXPECT_EQ(mirror->m_Node.m_Name, nullptr);
    EXPECT_EQ(mirror->m_Node.m_Filter, 2u);
    EXPECT_EQ(mirror->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(mirror->m_Offset, CLASS_PROPERTY(ZTie, m_bHiddenInMirror));
    EXPECT_EQ(mirror->m_Node.m_Next, nullptr);
}

TEST_F(TieTest, ConstructorClearsBothHideFlagsAndRetainsBaseBinding)
{
    EXPECT_FALSE(Tie->m_bHidden);
    EXPECT_FALSE(Tie->m_bHiddenInMirror);
    EXPECT_EQ(Tie->BaseGeom()->GetGeom(), Tie);
    EXPECT_EQ(Tie->m_pBoxes, nullptr);
    EXPECT_EQ(Tie->m_pCollisionPlanes, nullptr);
    const ZGEOM* dispatch = Tie;
    EXPECT_EQ(&dispatch->GetProperties(), &ZTie::Info);
    EXPECT_EQ(dispatch->GetOldClassInfo(), ZTie::m_OldClassInfo);
}

TEST_F(TieTest, IdentityReadsOwnRegisteredWordsThroughBaseDispatch)
{
    const auto previousId = ZTie::m_Id;
    const auto previousMask = ZTie::m_Mask;
    ZTie::m_Id = 0x12345678u;
    ZTie::m_Mask = 0xABCDEF01u;
    const ZGEOM* dispatch = Tie;
    uint32_t id = 0;
    uint32_t mask = 0;
    EXPECT_EQ(dispatch->GetObjectId(), 0x12345678u);
    dispatch->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, 0x12345678u);
    EXPECT_EQ(mask, 0xABCDEF01u);
    ZTie::m_Id = previousId;
    ZTie::m_Mask = previousMask;
}

TEST_F(TieTest, HideSettersOnlyChangeTheirOwnFlag)
{
    const auto control = Tie->BaseGeom()->m_lControl;
    for (bool mirror : {false, true})
    {
        Tie->HideTieInMirror(mirror);
        for (bool hidden : {true, true, false, false})
        {
            Tie->HideTie(hidden);
            EXPECT_EQ(Tie->m_bHidden, hidden);
            EXPECT_EQ(Tie->m_bHiddenInMirror, mirror);
            EXPECT_EQ(Tie->BaseGeom()->m_lControl, control);
        }
    }
    for (bool hidden : {false, true})
    {
        Tie->HideTie(hidden);
        for (bool mirror : {true, true, false, false})
        {
            Tie->HideTieInMirror(mirror);
            EXPECT_EQ(Tie->m_bHidden, hidden);
            EXPECT_EQ(Tie->m_bHiddenInMirror, mirror);
            EXPECT_EQ(Tie->BaseGeom()->m_lControl, control);
        }
    }
}

TEST_F(TieTest, VisibilityDispatchIgnoresLodAndCameraAndKeepsMirrorIndependent)
{
    const ZGEOM* dispatch = Tie;
    for (bool hidden : {false, true})
    {
        for (bool mirror : {false, true})
        {
            Tie->HideTie(hidden);
            Tie->HideTieInMirror(mirror);
            for (unsigned lod = 0; lod < 256; ++lod)
            {
                SCOPED_TRACE(lod);
                EXPECT_EQ(dispatch->WantViewPrimHide(static_cast<uint8_t>(lod), false), hidden);
                EXPECT_EQ(dispatch->WantViewPrimHide(static_cast<uint8_t>(lod), true), hidden);
                EXPECT_EQ(dispatch->WantViewPrimHideMirrors(static_cast<uint8_t>(lod)), mirror);
            }
            EXPECT_TRUE(dispatch->WantDrawBufferControl());
            EXPECT_TRUE(dispatch->WantViewPrimHideUnhideRequest());
        }
    }
}

TEST_F(TieTest, ClassInitUsesInheritedClothInitializeSlot)
{
    auto* probe = Make<TieInitProbe>();
    probe->HideTie(true);
    probe->HideTieInMirror(true);
    ZGEOM* dispatch = probe;
    dispatch->ClassInit();
    EXPECT_EQ(probe->Calls, 1);
    EXPECT_TRUE(probe->Properties);
    EXPECT_TRUE(probe->m_bHidden);
    EXPECT_TRUE(probe->m_bHiddenInMirror);
}

TEST_F(TieTest, FactoryCreatesConcreteTieWithNativeDefaults)
{
    g_pGeomName = "factory tie";
    g_pBaseGeom = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
    auto* geom = ZGEOM::GetFactory().Create(ZTie::m_TypeId);
    ASSERT_NE(geom, nullptr);
    auto* tie = static_cast<ZTie*>(geom);
    // Supply only fixture-owned workspace state; do not change native constructor defaults.
    tie->m_pCollisionPlanes2 = nullptr;
    Pooled[Count] = true;
    Objects[Count++] = tie;
    EXPECT_EQ(tie->BaseGeom(), g_pBaseGeom);
    EXPECT_EQ(&geom->GetProperties(), &ZTie::Info);
    EXPECT_EQ(geom->GetOldClassInfo(), ZTie::m_OldClassInfo);
    EXPECT_FALSE(tie->m_bHidden);
    EXPECT_FALSE(tie->m_bHiddenInMirror);
}

TEST_F(TieTest, SavedGameBoolPropertiesLoadAndSaveAllFlagCombinations)
{
    auto* hidden = reinterpret_cast<RTP::ZDataProperty<bool>*>(ZTie::Info.First);
    ASSERT_NE(hidden, nullptr);
    auto* mirror = reinterpret_cast<RTP::ZDataProperty<bool>*>(hidden->m_Node.m_Next);
    ASSERT_NE(mirror, nullptr);
    const auto control = Tie->BaseGeom()->m_lControl;
    for (bool hide : {false, true})
    {
        for (bool hideMirror : {false, true})
        {
            TiePropertyStream input(false);
            input.Values[0] = hide;
            input.Values[1] = hideMirror;
            hidden->m_VirtualTable->Load(hidden, input, *Tie);
            mirror->m_VirtualTable->Load(mirror, input, *Tie);
            EXPECT_EQ(input.Calls, 2);
            EXPECT_EQ(input.Headers, 2);
            EXPECT_EQ(input.Footers, 2);
            EXPECT_EQ(input.Addresses[0], &Tie->m_bHidden);
            EXPECT_EQ(input.Addresses[1], &Tie->m_bHiddenInMirror);
            EXPECT_EQ(Tie->WantViewPrimHide(0, false), hide);
            EXPECT_EQ(Tie->WantViewPrimHideMirrors(0), hideMirror);

            TiePropertyStream output(true);
            hidden->m_VirtualTable->Save(hidden, output, *Tie);
            mirror->m_VirtualTable->Save(mirror, output, *Tie);
            EXPECT_EQ(output.Calls, 2);
            EXPECT_EQ(output.Headers, 2);
            EXPECT_EQ(output.Footers, 2);
            EXPECT_EQ(output.Values[0], hide);
            EXPECT_EQ(output.Values[1], hideMirror);
            EXPECT_EQ(output.Addresses[0], &Tie->m_bHidden);
            EXPECT_EQ(output.Addresses[1], &Tie->m_bHiddenInMirror);
            EXPECT_EQ(Tie->BaseGeom()->m_lControl, control);
        }
    }
}
