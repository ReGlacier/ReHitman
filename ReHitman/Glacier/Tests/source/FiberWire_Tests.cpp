#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZFiberWire.h>
#include <Glacier/Animation/ZBone.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using Hitman::ZFiberWire;
    using Hitman::ZHM3ItemWeapon;

    static_assert(sizeof(ZFiberWire) == 0x18);
    static_assert(offsetof(ZFiberWire, m_bEnabled) == 0x10);
    static_assert(offsetof(ZFiberWire, m_eType) == 0x14);
    static_assert(std::is_base_of_v<ZSTDOBJ, ZFiberWire>);
    static_assert(std::is_same_v<decltype(&ZFiberWire::ClassCommand),
        int32_t (ZFiberWire::*)(ZMSGID, void*)>);
    static_assert(std::is_same_v<decltype(&ZFiberWire::CorrectOwnerDrawPartMatrix),
        void (ZFiberWire::*)(ZMatrix&, ZBaseGeom*, ZBone*)>);

    constexpr uint32_t RightIndex = 2;
    constexpr uint32_t LeftIndex = 1;
    constexpr uint32_t BoneCount = 3;

    ZMatrix Sentinel()
    {
        ZMatrix result;
        for (int i = 0; i < 9; ++i)
            result.m0.data[i] = 11.0f + static_cast<float>(i);
        result.p0 = ZVector3(-101.0f, 202.0f, -303.0f);
        return result;
    }

    void ExpectVector(const ZVector3& actual, const ZVector3& expected)
    {
        EXPECT_FLOAT_EQ(actual.x, expected.x);
        EXPECT_FLOAT_EQ(actual.y, expected.y);
        EXPECT_FLOAT_EQ(actual.z, expected.z);
    }

    void ExpectMatrix(const ZMatrix& actual, const ZMatrix& expected)
    {
        for (int i = 0; i < 9; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_NEAR(actual.m0.data[i], expected.m0.data[i], 0.00001f);
        }
        ExpectVector(actual.p0, expected.p0);
    }

    void ExpectUnchanged(const ZMatrix& actual, const ZMatrix& expected)
    {
        EXPECT_EQ(std::memcmp(actual.m0.data, expected.m0.data, sizeof(actual.m0.data)), 0);
        EXPECT_EQ(std::memcmp(actual.p0.Get(), expected.p0.Get(), sizeof(ZVector3)), 0);
    }

    ZMat3x3 QuarterTurn()
    {
        // Glacier stores the Z, Y, X basis vectors in that order.
        return ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
    }

    class FiberWireProbe final : public ZFiberWire
    {
    public:
        using ZFiberWire::ZFiberWire;

        void EnableClassCall(uint32_t cases) override
        {
            ++EnableCalls;
            Cases = cases;
            ControlAtEnable = BaseGeom()->m_lControl;
        }
        void CopyExData(const ZGEOM* source) override
        {
            ++CopyCalls;
            EnabledAtBaseCopy = m_bEnabled;
            TypeAtBaseCopy = static_cast<int>(m_eType);
            CopySource = source;
            ZGEOM::CopyExData(source);
        }

        int EnableCalls = 0;
        uint32_t Cases = 0;
        uint32_t ControlAtEnable = 0;
        int CopyCalls = 0;
        bool EnabledAtBaseCopy = false;
        int TypeAtBaseCopy = -1;
        const ZGEOM* CopySource = nullptr;
    };

    class FiberOwnerProbe final : public ZLNKOBJ
    {
    public:
        using ZLNKOBJ::ZLNKOBJ;
        uint32_t GetObjectId() const override
        {
            ++IdQueries;
            return ZLNKOBJ::GetObjectId();
        }
        mutable int IdQueries = 0;
    };

    class InvalidFiberOwnerProbe final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        uint32_t GetObjectId() const override
        {
            ++IdQueries;
            return ZSTDOBJ::GetObjectId();
        }
        mutable int IdQueries = 0;
    };

    class FiberPrimProbe final : public ZPrimControlWintel
    {
    public:
        FiberPrimProbe() : ZPrimControlWintel(false)
        {
            std::memset(Lookup, 0xFF, sizeof(Lookup));
            Lookup[31] = RightIndex;
            Lookup[32] = LeftIndex;
            for (auto& conversion : Conversions)
                conversion.Reset();
        }
        const uint8_t* GetBoneIdToIndexLookup(uint32_t prim) override
        {
            EXPECT_EQ(prim, 1u);
            ++LookupQueries;
            return Lookup;
        }
        const float* GetConvBones(uint32_t prim) override
        {
            EXPECT_EQ(prim, 1u);
            ++ConversionQueries;
            return Conversions[0].Get();
        }

        uint8_t Lookup[256];
        ZMat3x3 Conversions[BoneCount];
        int LookupQueries = 0;
        int ConversionQueries = 0;
    };

    class FiberDrawProbe final : public ZRenderDraw
    {
    public:
        const ZBone* GetBaseGeomBones(const ZBaseGeom* base) override
        {
            EXPECT_EQ(base, Owner);
            ++BoneQueries;
            return Bones;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override
        {
            ADD_FAILURE();
            return nullptr;
        }

        const ZBaseGeom* Owner = nullptr;
        ZBone Bones[BoneCount];
        int BoneQueries = 0;
    };

    class FiberSceneRender final : public ZRender
    {
    public:
        FiberSceneRender() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        FiberDrawProbe* Draw = nullptr;
    };

    class FiberPropertyStream final : public ISerializerStream
    {
    public:
        explicit FiberPropertyStream(bool saving)
            : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame), Saving(saving) {}
        ~FiberPropertyStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            ASSERT_LT(Headers, 2);
            Types[Headers++] = type;
        }
        void ExchangeFooter(EPropertyType type) override
        {
            ASSERT_LT(Footers, 2);
            EXPECT_EQ(type, Types[Footers++]);
        }
        void ExchangeData(bool& value) override
        {
            BoolAddress = &value;
            ++BoolCalls;
            if (Saving) Enabled = value;
            else value = Enabled;
        }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            ASSERT_NE(info, nullptr);
            ASSERT_EQ(info->GetSize(), sizeof(Type));
            EnumAddress = value;
            EnumInfo = info;
            ++EnumCalls;
            if (Saving) std::memcpy(&Type, value, sizeof(Type));
            else std::memcpy(value, &Type, sizeof(Type));
        }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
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
        bool Enabled = false;
        int32_t Type = 0;
        bool* BoolAddress = nullptr;
        void* EnumAddress = nullptr;
        const ZEnumInfo* EnumInfo = nullptr;
        int BoolCalls = 0;
        int EnumCalls = 0;
        int Headers = 0;
        int Footers = 0;
        EPropertyType Types[2]{};
    };

    class FiberWireTest : public Tests::EngineFixture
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
            PreviousRender = g_pRenderDll;
            PreviousActivate = ZHM3ItemWeapon::s_msgActivatePianoWire.m_MessageID;
            PreviousDeactivate = ZHM3ItemWeapon::s_msgDeactivatePianoWire.m_MessageID;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 12, 32768, 4096, 8192);
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prim = ZUniMemory::New<FiberPrimProbe>();
            Render->m_pPrimControl = Prim;
            g_pRenderDll = Render;
            Draw = ZUniMemory::New<FiberDrawProbe>();
            Window = ZUniMemory::New<FiberSceneRender>();
            Window->Draw = Draw;
            Wire = Make<FiberWireProbe>("fiber wire");
            // PC leaves the selector for property loading, so never read it before assigning it.
            Wire->m_eType = ZFiberWire::FW_HANDLE_RIGHT;
            Owner = Make<FiberOwnerProbe>("fiber owner");
            Owner->BaseGeom()->m_lPrim = 1;
            Owner->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(BoneCount);
            Draw->Owner = Owner->BaseGeom();
            for (uint32_t i = 0; i < BoneCount; ++i)
            {
                Draw->Bones[i]._Mat.Reset();
                Draw->Bones[i]._Pos.Reset();
                OverrideBones[i]._Mat.Reset();
                OverrideBones[i]._Pos.Reset();
            }
            Draw->Bones[RightIndex]._Pos = ZVector3(22, 0, 0);
            ZHM3ItemWeapon::s_msgActivatePianoWire.m_MessageID = 0x7101;
            ZHM3ItemWeapon::s_msgDeactivatePianoWire.m_MessageID = 0x7102;
        }

        void TearDown() override
        {
            while (Count)
            {
                auto* geom = Objects[--Count];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            if (Render) Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prim);
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            ZHM3ItemWeapon::s_msgActivatePianoWire.m_MessageID = PreviousActivate;
            ZHM3ItemWeapon::s_msgDeactivatePianoWire.m_MessageID = PreviousDeactivate;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Objects[Count++] = geom;
            return geom;
        }

        void ExpectBothBones(int calls = 1)
        {
            EXPECT_EQ(Owner->IdQueries, calls);
            EXPECT_EQ(Prim->LookupQueries, 2 * calls);
            EXPECT_EQ(Prim->ConversionQueries, 2 * calls);
        }

        FiberWireProbe* Wire = nullptr;
        FiberOwnerProbe* Owner = nullptr;
        FiberPrimProbe* Prim = nullptr;
        FiberDrawProbe* Draw = nullptr;
        FiberSceneRender* Window = nullptr;
        ZRenderBaseDll* Render = nullptr;
        ZBone OverrideBones[BoneCount];
        ZGEOM* Objects[12]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        uint32_t PreviousActivate = 0;
        uint32_t PreviousDeactivate = 0;
    };
}

TEST(FiberWireMetadata, PcLayoutEnumAndFactoryRegistration)
{
    // PC 0x746CE0: ZNonResourceClassInfo("ZFiberWire", 24, "ZSTDOBJ", 0x20041D, ...).
    EXPECT_EQ(ZFiberWire::m_TypeId, 0x20041Du);
    EXPECT_STREQ(ZFiberWire::FactoryName, "ZFiberWire");
    EXPECT_EQ(ZFiberWire::FW_HANDLE_RIGHT, 0);
    EXPECT_EQ(ZFiberWire::FW_HANDLE_LEFT, 1);
    EXPECT_EQ(ZFiberWire::FW_WIRE, 2);
    auto* producer = ZGEOM::GetFactory().Find(ZFiberWire::m_TypeId);
    ASSERT_NE(producer, nullptr);
    EXPECT_EQ(producer->Size(), 0x18u);
    EXPECT_STREQ(producer->ParentClass(), "ZSTDOBJ");
}

TEST(FiberWireMetadata, PcPropertyChainAndEnumEntries)
{
    EXPECT_EQ(ZFiberWire::Info.Name, nullptr);
    EXPECT_EQ(ZFiberWire::Info.Super, &ZSTDOBJ::Info);
    auto* node = ZFiberWire::Info.First;
    ASSERT_NE(node, nullptr);
    auto* enabled = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 2u);
    EXPECT_EQ(enabled->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    // PC 0x813A34 uses 0x0C, relative to its serializable subobject at +4.
    EXPECT_EQ(enabled->m_Offset, CLASS_PROPERTY(ZFiberWire, m_bEnabled));
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    auto* type = reinterpret_cast<RTP::ZEnumProperty*>(node);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 3u);
    EXPECT_EQ(type->m_VirtualTable, &RTP::VirtualTables::Enum);
    // PC 0x813A1C uses 0x10 in the same subobject-relative convention.
    EXPECT_EQ(type->m_Offset, CLASS_PROPERTY(ZFiberWire, m_eType));
    ASSERT_NE(type->m_Info, nullptr);
    EXPECT_STREQ(type->m_Info->m_Name, "FIBERWIRETYPE");
    EXPECT_EQ(type->m_Info->GetSize(), 4u);
    auto* entry = type->m_Info->m_Last;
    const char* names[] = {"FW_HANDLE_RIGHT", "FW_HANDLE_LEFT", "FW_WIRE"};
    for (int value = 2; value >= 0; --value)
    {
        ASSERT_NE(entry, nullptr);
        EXPECT_EQ(entry->m_Value, value);
        EXPECT_STREQ(entry->m_Name, names[value]);
        entry = entry->m_Prev;
    }
    EXPECT_EQ(entry, nullptr);
    EXPECT_EQ(node->m_Next, nullptr);
}

TEST(FiberWireMetadata, PcResolverNames)
{
    // PC static initializers 0x746CA0 and 0x746CC0, respectively.
    EXPECT_STREQ(ZHM3ItemWeapon::s_msgActivatePianoWire.m_MessageName, "MSG_ACTIVATEPIANOWIRE");
    EXPECT_STREQ(ZHM3ItemWeapon::s_msgDeactivatePianoWire.m_MessageName, "MSG_DEACTIVATEPIANOWIRE");
}

TEST_F(FiberWireTest, ConstructorDisablesAndExposesOwnMetadata)
{
    EXPECT_FALSE(Wire->m_bEnabled);
    EXPECT_EQ(&Wire->GetProperties(), &ZFiberWire::Info);
    EXPECT_EQ(Wire->GetObjectId(), ZFiberWire::m_Id);
    EXPECT_TRUE(Wire->IsDerivedFrom<ZFiberWire>());
    EXPECT_TRUE(Wire->IsDerivedFrom<ZSTDOBJ>());
    EXPECT_EQ(Wire->BaseGeom()->GetGeom(), Wire);
}

TEST_F(FiberWireTest, ClassInitEnablesCase32BeforeStdObjInitialization)
{
    Wire->BaseGeom()->m_lControl = ZCHASDYNAMICPARENT;
    Wire->ClassInit();
    EXPECT_EQ(Wire->EnableCalls, 1);
    EXPECT_EQ(Wire->Cases, 32u);
    EXPECT_EQ(Wire->ControlAtEnable, ZCHASDYNAMICPARENT);
    EXPECT_NE(Wire->BaseGeom()->m_lControl & 0x02000000u, 0u);
}

TEST_F(FiberWireTest, ClassInit2SetsInvisibleAndClearsEnabledWithoutChangingSelector)
{
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_WIRE;
    Wire->BaseGeom()->m_lControl = ZCHIDDEN;
    Wire->ClassInit2();
    EXPECT_FALSE(Wire->m_bEnabled);
    EXPECT_EQ(Wire->m_eType, ZFiberWire::FW_WIRE);
    EXPECT_EQ(Wire->BaseGeom()->m_lControl, ZCHIDDEN | ZCINVISIBLE);
    EXPECT_EQ(Wire->EnableCalls, 0);
}

TEST_F(FiberWireTest, CopyDataCopiesBothFieldsBeforeDelegatingToGeom)
{
    auto* source = Make<ZFiberWire>("fiber source");
    source->m_bEnabled = true;
    source->m_eType = ZFiberWire::FW_WIRE;
    auto* base = Wire->BaseGeom();
    Wire->CopyData(source);
    EXPECT_TRUE(Wire->m_bEnabled);
    EXPECT_EQ(Wire->m_eType, ZFiberWire::FW_WIRE);
    EXPECT_EQ(Wire->CopyCalls, 1);
    EXPECT_TRUE(Wire->EnabledAtBaseCopy);
    EXPECT_EQ(Wire->TypeAtBaseCopy, ZFiberWire::FW_WIRE);
    EXPECT_EQ(Wire->CopySource, source);
    EXPECT_EQ(Wire->BaseGeom(), base);
    source->m_bEnabled = false;
    source->m_eType = ZFiberWire::FW_HANDLE_LEFT;
    Wire->CopyData(source);
    EXPECT_FALSE(Wire->m_bEnabled);
    EXPECT_FALSE(Wire->EnabledAtBaseCopy);
    EXPECT_EQ(Wire->m_eType, ZFiberWire::FW_HANDLE_LEFT);
    EXPECT_EQ(Wire->TypeAtBaseCopy, ZFiberWire::FW_HANDLE_LEFT);
    EXPECT_EQ(Wire->CopyCalls, 2);
}

TEST_F(FiberWireTest, ActivateAndDeactivateToggleOnlyEnabledAndInvisible)
{
    Wire->m_eType = ZFiberWire::FW_WIRE;
    Wire->BaseGeom()->m_lControl = ZCHIDDEN | ZCINVISIBLE;
    int payload = 123;
    for (int i = 0; i < 2; ++i)
    {
        EXPECT_EQ(Wire->ClassCommand(static_cast<ZMSGID>(0x7101), &payload), 0);
        EXPECT_TRUE(Wire->m_bEnabled);
        EXPECT_EQ(Wire->BaseGeom()->m_lControl, ZCHIDDEN);
    }
    for (int i = 0; i < 2; ++i)
    {
        EXPECT_EQ(Wire->ClassCommand(static_cast<ZMSGID>(0x7102), &payload), 0);
        EXPECT_FALSE(Wire->m_bEnabled);
        EXPECT_EQ(Wire->BaseGeom()->m_lControl, ZCHIDDEN | ZCINVISIBLE);
    }
    EXPECT_EQ(Wire->m_eType, ZFiberWire::FW_WIRE);
    EXPECT_EQ(payload, 123);
}

TEST_F(FiberWireTest, UnhandledClassCommandRetainsStateAndBaseResult)
{
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_HANDLE_LEFT;
    Wire->BaseGeom()->m_lControl = ZCHIDDEN;
    int payload = 456;
    EXPECT_EQ(Wire->ClassCommand(static_cast<ZMSGID>(0x7103), &payload), 0);
    EXPECT_TRUE(Wire->m_bEnabled);
    EXPECT_EQ(Wire->m_eType, ZFiberWire::FW_HANDLE_LEFT);
    EXPECT_EQ(Wire->BaseGeom()->m_lControl, ZCHIDDEN);
    EXPECT_EQ(payload, 456);
}

TEST_F(FiberWireTest, PropertyCallbacksLoadAndSaveActualFieldsInPcOrder)
{
    auto* node = ZFiberWire::Info.First;
    ASSERT_NE(node, nullptr);
    auto* enabled = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
    ASSERT_EQ(enabled->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    ASSERT_NE(node->m_Next, nullptr);
    auto* type = reinterpret_cast<RTP::ZEnumProperty*>(node->m_Next);
    ASSERT_EQ(type->m_VirtualTable, &RTP::VirtualTables::Enum);
    const auto control = Wire->BaseGeom()->m_lControl;
    for (int selector = 0; selector < 3; ++selector)
    {
        FiberPropertyStream input(false);
        input.Enabled = selector != 1;
        input.Type = selector;
        enabled->m_VirtualTable->Load(enabled, input, *Wire);
        type->m_VirtualTable->Load(type, input, *Wire);
        EXPECT_EQ(Wire->m_bEnabled, input.Enabled);
        EXPECT_EQ(static_cast<int>(Wire->m_eType), selector);
        EXPECT_EQ(input.BoolAddress, &Wire->m_bEnabled);
        EXPECT_EQ(input.EnumAddress, &Wire->m_eType);
        EXPECT_EQ(input.BoolCalls, 1);
        EXPECT_EQ(input.EnumCalls, 1);
        EXPECT_EQ(input.Headers, 2);
        EXPECT_EQ(input.Footers, 2);
        EXPECT_EQ(input.Types[0], ISerializerStream::PT_Bool);
        EXPECT_EQ(input.Types[1], ISerializerStream::PT_Enum);

        FiberPropertyStream output(true);
        enabled->m_VirtualTable->Save(enabled, output, *Wire);
        type->m_VirtualTable->Save(type, output, *Wire);
        EXPECT_EQ(output.Enabled, input.Enabled);
        EXPECT_EQ(output.Type, selector);
        EXPECT_EQ(output.BoolAddress, &Wire->m_bEnabled);
        EXPECT_EQ(output.EnumAddress, &Wire->m_eType);
        EXPECT_EQ(output.EnumInfo, type->m_Info);
        EXPECT_EQ(output.BoolCalls, 1);
        EXPECT_EQ(output.EnumCalls, 1);
        EXPECT_EQ(output.Headers, 2);
        EXPECT_EQ(output.Footers, 2);
        EXPECT_EQ(output.Types[0], ISerializerStream::PT_Bool);
        EXPECT_EQ(output.Types[1], ISerializerStream::PT_Enum);
    }
    EXPECT_EQ(Wire->BaseGeom()->m_lControl, control);
}

TEST_F(FiberWireTest, DisabledAcceptsNullOwnerAndLeavesAllOutputBytesUntouched)
{
    const auto sentinel = Sentinel();
    auto output = sentinel;
    ZGEOM* dispatch = Wire;
    dispatch->CorrectOwnerDrawPartMatrix(output, nullptr, nullptr);
    ExpectUnchanged(output, sentinel);
    EXPECT_EQ(Prim->LookupQueries, 0);
    EXPECT_EQ(Draw->BoneQueries, 0);
}

TEST_F(FiberWireTest, DisabledDoesNotQueryAnInvalidOwnerEvenWithOverrideBones)
{
    auto* invalid = Make<InvalidFiberOwnerProbe>("not a link object");
    const auto sentinel = Sentinel();
    auto output = sentinel;
    Wire->CorrectOwnerDrawPartMatrix(output, invalid->BaseGeom(), OverrideBones);
    ExpectUnchanged(output, sentinel);
    EXPECT_EQ(invalid->IdQueries, 0);
    EXPECT_EQ(Prim->LookupQueries, 0);
    EXPECT_EQ(Prim->ConversionQueries, 0);
    EXPECT_EQ(Draw->BoneQueries, 0);
}

TEST_F(FiberWireTest, RightHandleUsesBoneId31AndLocalZyxOffset)
{
    Wire->m_bEnabled = true;
    auto output = Sentinel();
    ZGEOM* dispatch = Wire;
    dispatch->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    ZMatrix expected;
    expected.Reset();
    expected.p0 = ZVector3(30, 7, -1);
    ExpectMatrix(output, expected);
    ExpectBothBones();
    EXPECT_EQ(Draw->BoneQueries, 2);
}

TEST_F(FiberWireTest, LeftHandleUsesBoneId32AndCopiesItsOrientation)
{
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_HANDLE_LEFT;
    Draw->Bones[LeftIndex]._Mat = QuarterTurn();
    Draw->Bones[LeftIndex]._Pos = ZVector3(10, 20, 30);
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    ZMatrix expected;
    expected.m0 = QuarterTurn();
    expected.p0 = ZVector3(3, 28, 29);
    ExpectMatrix(output, expected);
    ExpectBothBones();
    EXPECT_EQ(Draw->BoneQueries, 2);
}

TEST_F(FiberWireTest, BothHandlesApplyLocalOffsetBeforeOwnerAndRootTransforms)
{
    auto* root = Make<ZGROUP>("fiber root");
    root->m_pGroupFirst = root->m_pGroupLast = nullptr;
    root->m_NrAttachGeom = 0;
    root->BaseGeom()->m_mMat = QuarterTurn();
    root->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
    Owner->BaseGeom()->m_pParent = root->BaseGeom();
    Owner->BaseGeom()->m_vPos = ZVector3(3, 4, 5);
    Draw->Bones[LeftIndex]._Mat = QuarterTurn();
    Draw->Bones[LeftIndex]._Pos = ZVector3(0, 10, 0);
    Wire->m_bEnabled = true;
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    ZMatrix expected;
    expected.m0 = QuarterTurn();
    expected.p0 = ZVector3(89, 233, 304);
    ExpectMatrix(output, expected);
    Wire->m_eType = ZFiberWire::FW_HANDLE_LEFT;
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    expected.m0 = ZMat3x3(0, 0, 1, 0, -1, 0, -1, 0, 0);
    expected.p0 = ZVector3(78, 196, 304);
    ExpectMatrix(output, expected);
    ExpectBothBones(2);
}

TEST_F(FiberWireTest, OverrideBonesReplaceBothHandlesWithoutReadingDrawPose)
{
    OverrideBones[RightIndex]._Mat = QuarterTurn();
    OverrideBones[RightIndex]._Pos = ZVector3(50, 60, 70);
    OverrideBones[LeftIndex]._Pos = ZVector3(-20, -30, -40);
    Wire->m_bEnabled = true;
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), OverrideBones);
    ZMatrix expected;
    expected.m0 = QuarterTurn();
    expected.p0 = ZVector3(43, 68, 69);
    ExpectMatrix(output, expected);
    Wire->m_eType = ZFiberWire::FW_HANDLE_LEFT;
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), OverrideBones);
    expected.m0.Reset();
    expected.p0 = ZVector3(-12, -23, -41);
    ExpectMatrix(output, expected);
    ExpectBothBones(2);
    EXPECT_EQ(Draw->BoneQueries, 0);
}

TEST_F(FiberWireTest, WireUsesRightMinusLeftMidpointAndScalesOnlyFirstAxis)
{
    Draw->Bones[RightIndex]._Pos = ZVector3(44, 0, 0);
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_WIRE;
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    ZMatrix expected;
    const ZVector3 direction(44, 0, 0);
    createmat(expected.m0, direction, nullptr);
    const float scale = 44.0f * 0.045454547f;
    for (int i = 0; i < 3; ++i)
        expected.m0.data[i] *= scale;
    expected.p0 = ZVector3(30, 7, -1);
    ExpectMatrix(output, expected);
    EXPECT_NEAR(output.m0.data[0], scale, 0.000001f);
    EXPECT_FLOAT_EQ(output.m0.data[1], 0.0f);
    EXPECT_FLOAT_EQ(output.m0.data[2], 0.0f);
    EXPECT_NEAR(vlen(&output.m0.data[3]), 1.0f, 0.000001f);
    EXPECT_NEAR(vlen(&output.m0.data[6]), 1.0f, 0.000001f);
    ExpectBothBones();
}

TEST_F(FiberWireTest, WireUsesBothOverrideEndpointsAndRoundedReciprocal)
{
    OverrideBones[RightIndex]._Pos = ZVector3(6, 8, 0);
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_WIRE;
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), OverrideBones);
    ExpectVector(output.p0, ZVector3(11, 11, -1));
    EXPECT_NEAR(output.m0.data[0], 6.0f * 0.045454547f, 0.000001f);
    EXPECT_NEAR(output.m0.data[1], 8.0f * 0.045454547f, 0.000001f);
    EXPECT_FLOAT_EQ(output.m0.data[2], 0.0f);
    EXPECT_NEAR(vlen(&output.m0.data[3]), 1.0f, 0.000001f);
    EXPECT_NEAR(vlen(&output.m0.data[6]), 1.0f, 0.000001f);
    ExpectBothBones();
    EXPECT_EQ(Draw->BoneQueries, 0);
}

TEST_F(FiberWireTest, CoincidentHandlesStillWriteFallbackOrientationAndZeroForwardAxis)
{
    Draw->Bones[RightIndex]._Pos.Reset();
    Wire->m_bEnabled = true;
    Wire->m_eType = ZFiberWire::FW_WIRE;
    auto output = Sentinel();
    Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
    ZMatrix expected;
    const ZVector3 zero(0, 0, 0);
    createmat(expected.m0, zero, nullptr);
    for (int i = 0; i < 3; ++i)
        expected.m0.data[i] = 0.0f;
    expected.p0 = ZVector3(8, 7, -1);
    ExpectMatrix(output, expected);
    EXPECT_NEAR(vlen(&output.m0.data[3]), 1.0f, 0.000001f);
    EXPECT_NEAR(vlen(&output.m0.data[6]), 1.0f, 0.000001f);
    ExpectBothBones();
}

TEST_F(FiberWireTest, InvalidSelectorsLeaveOutputUntouchedAfterBothBoneLookups)
{
    Wire->m_bEnabled = true;
    const int selectors[] = {-1, 3, 99};
    const auto sentinel = Sentinel();
    for (int selector : selectors)
    {
        SCOPED_TRACE(selector);
        Wire->m_eType = static_cast<ZFiberWire::FIBERWIRETYPE>(selector);
        auto output = sentinel;
        Wire->CorrectOwnerDrawPartMatrix(output, Owner->BaseGeom(), nullptr);
        ExpectUnchanged(output, sentinel);
    }
    ExpectBothBones(3);
    EXPECT_EQ(Draw->BoneQueries, 6);
}
