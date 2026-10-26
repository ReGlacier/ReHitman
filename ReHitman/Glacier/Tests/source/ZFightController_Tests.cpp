#include <BloodMoney/Game/ZClothTracker.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZFightController.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ScriptEngine/ScriptMessages.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using Status = ZFightController::eStatus;

    static_assert(sizeof(ZFightController) == 0x534);
    static_assert(sizeof(ZFightController::sAttacker) == 0x18);
    static_assert(std::is_same_v<decltype(&ZFightController::AttackingTarget),
        void (ZFightController::*)(int, ZREF, ZREF)>);
    static_assert(std::is_same_v<decltype(&ZFightController::AttackingTargetNativeResult),
        eAttackStyle (ZFightController::*)(ZREF, int, ZREF)>);
    static_assert(std::is_same_v<decltype(&ZFightController::SignOffNativeResult),
        int (ZFightController::*)(ZREF)>);
    static_assert(std::is_same_v<decltype(&ZFightController::UpdateTargetInfoNativeResult),
        int (ZFightController::*)(ZREF, ZREF, ZREF)>);

    template <typename T> struct FightSaved
    {
        T& Value;
        T Previous;
        explicit FightSaved(T& value) : Value(value), Previous(value) {}
        ~FightSaved() { Value = Previous; }
    };

    struct FightMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        FightMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(FightMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(FightMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(FightMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(FightMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(FightMaterials, Data);
        }
    };

    // ScriptSendCommand dispatches through the geom's ScriptC event, not its
    // virtual SendCommand. Observe that real helper/event-list path without a DLL.
    class FightScriptProbe final : public ZEventBase
    {
    public:
        const char* EventName() override { return "ScriptC"; }
        int Command(ZMSGID message, ZDATA data) override
        {
            if (message == 0x94E)
            {
                ++StyleCommands;
                EXPECT_NE(data, nullptr);
                if (data) LastStyle = *static_cast<eAttackStyle*>(data);
            }
            else if (message == MSG_FightController_BackupRequested)
            {
                ++BackupCommands;
                EXPECT_EQ(data, nullptr);
            }
            else
                ADD_FAILURE() << "Unexpected script message: " << message;
            return 0;
        }
        int StyleCommands = 0;
        int BackupCommands = 0;
        eAttackStyle LastStyle = eAttackStyle_AGGRESIVE;
    };

    class FightStrengthProbe final : public ZLNKWHANDS
    {
    public:
        using ZLNKWHANDS::ZLNKWHANDS;
        using ZLNKWHANDS::SendCommand;
        float GetCombatStrength() override
        {
            ++StrengthQueries;
            if (Order) Order->push_back(Id);
            return Strength;
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* sender) override
        {
            ++Commands;
            LastMessage = message;
            LastSender = sender;
            if (message == 0x91F && data)
                Perception = *static_cast<Hitman::SClothPerception*>(data);
        }
        float Strength = 0.0f;
        int Id = 0;
        int StrengthQueries = 0;
        int Commands = 0;
        ZMSGID LastMessage = 0;
        ZGEOM* LastSender = nullptr;
        Hitman::SClothPerception Perception{};
        stlp::vector<int>* Order = nullptr;
        FightScriptProbe* Script = nullptr;
    };

    // Test the record's exchange contract, not a particular packed-stream encoding.
    class FightRecordStream final : public ISerializerStream
    {
    public:
        explicit FightRecordStream(bool saving)
            : ISerializerStream(TYPE_Tags, CONTENT_SavedGame), Saving(saving) {}
        ~FightRecordStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        ZToken GetToken(const char* name) override
        {
            static const char* names[]{"rActor", "iChannel", "status", "style", "rTarget", "rTargetDress"};
            EXPECT_LT(Cursor, 6u);
            if (Cursor < 6) EXPECT_STREQ(name, names[Cursor]);
            return ZToken(Cursor);
        }
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            EXPECT_EQ(type, Cursor == 0 || Cursor >= 4 ? PT_UInt32 : PT_Char);
        }
        void ExchangeFooter(EPropertyType) override { ++Cursor; }
        void ExchangeData(uint32_t& value) override
        {
            ASSERT_LT(Cursor, 6u);
            EXPECT_TRUE(Cursor == 0 || Cursor >= 4);
            if (Saving) Values[Cursor] = value;
            else value = Values[Cursor];
        }
        void ExchangeData(int8_t& value) override
        {
            ASSERT_LT(Cursor, 6u);
            EXPECT_TRUE(Cursor >= 1 && Cursor <= 3);
            if (Saving) Values[Cursor] = static_cast<uint8_t>(value);
            else value = static_cast<int8_t>(Values[Cursor]);
        }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        bool Saving;
        uint32_t Cursor = 0;
        uint32_t Values[6]{};
    };

    class ZFightControllerTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            Database.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Database;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x10000, 4096, 0x10000);
            Controller = ZUniMemory::New<ZFightController>();
            // Direct construction bypasses the factory's rout metadata initialization.
            Controller->InitBaseConRout(&ZFightController::ZFightController_Producer.m_Data);
            // PC leaves unused record storage and current style unwritten.
            // Seed every field that a test may read, including preserved bytes.
            for (auto& record : Controller->aAttackers)
                SetRecord(record, 0, 0xA1B2C300u, Status::STANDBY, 0, 0, eAttackStyle_AGGRESIVE);
            Controller->m_eCurrentAttackStyle = eAttackStyle_NORMAL;
            Target = MakeProbe(10.0f, 1);
            Actor = MakeProbe(5.0f, 2);
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Controller);
            // AttachEvent adds references, but these probes were allocated through
            // ZUniMemory, not EventBuffer. Their destructors detach before geom cleanup.
            for (auto* script : Scripts) ZUniMemory::Delete(script);
            for (auto* geom : Geoms)
            {
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }
        static void SetRecord(ZFightController::sAttacker& record, ZREF actor, uint32_t channel,
            Status status, ZREF target, ZREF dress, eAttackStyle style)
        {
            record.rActor = actor;
            record.iChannel = channel;
            record.status = status;
            record.style = style;
            record.rTarget = target;
            record.rTargetDress = dress;
        }
        template <typename T> T* MakeGeom()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("fight-controller-regression", base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            geom->CreateExData();
            Geoms.push_back(geom);
            return geom;
        }
        FightStrengthProbe* MakeProbe(float strength, int id)
        {
            auto* probe = MakeGeom<FightStrengthProbe>();
            probe->Strength = strength;
            probe->Id = id;
            probe->Script = ZUniMemory::New<FightScriptProbe>();
            Scripts.push_back(probe->Script);
            probe->AttachEvent(*probe->Script);
            return probe;
        }
        void Add(FightStrengthProbe* actor, Status status, ZREF target = 0)
        {
            Controller->AddActor(actor->GetRef(), -7, status, target ? target : Target->GetRef());
        }
        eAttackStyle Balance()
        {
            return Controller->BalanceCombatStrength(Actor->GetRef(), -7, Target->GetRef());
        }
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        FightSaved<ZGeomBuffer*> Buffer{ZGeomBuffer::m_Instance};
        FightSaved<ZEventBuffer*> Events{ZEventBuffer::m_Instance};
        FightSaved<ZGeomEventListBuffers*> Lists{ZGeomEventList::m_pGeomEventListBuffers};
        FightSaved<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        FightSaved<const char*> Name{g_pGeomName};
        FightSaved<ZBaseGeom*> Base{g_pBaseGeom};
        FightSaved<BS_Runtime::ZMaterialDescriptionDB*> Materials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        FightSaved<TScenePropertyID> Dust{ZIKLNKOBJ::ContactDepris};
        FightSaved<TAudioPropertyID> Contact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        FightSaved<TAudioPropertyID> SoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        FightSaved<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        FightSaved<bool> StaticAnimations{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        stlp::vector<SavedResolver> Resolvers;
        stlp::vector<ZGEOM*> Geoms;
        stlp::vector<FightScriptProbe*> Scripts;
        FightMaterials MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Database;
        ZFightController* Controller = nullptr;
        FightStrengthProbe* Target = nullptr;
        FightStrengthProbe* Actor = nullptr;
    };
}

TEST_F(ZFightControllerTest, ConstructorInitializesOnlyTheDefinedControllerState)
{
    EXPECT_EQ(Controller->pRadio, nullptr);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 0);
    EXPECT_FLOAT_EQ(Controller->m_fNextDisguiseTensionUpdateTime, 0.0f);
    EXPECT_FLOAT_EQ(Controller->m_fLastRequestAssistanceTime, 0.0f);
}

TEST_F(ZFightControllerTest, UnusedRecordConstructionPreservesItsStorageAndSliceUsesPcBits)
{
    using Record = ZFightController::sAttacker;
    alignas(Record) uint8_t storage[sizeof(Record)];
    std::memset(storage, 0xA5, sizeof(storage));
    auto* record = znew_placement(reinterpret_cast<Record*>(storage));
    uint8_t bytes[sizeof(Record)];
    std::memcpy(bytes, record, sizeof(bytes));
    for (const auto byte : bytes)
        EXPECT_EQ(byte, 0xA5);
    record->~Record();
    uint32_t sliceBits = 0;
    std::memcpy(&sliceBits, &Controller->m_PosManager.m_fDeltaSlice, sizeof(sliceBits));
    EXPECT_EQ(sliceBits, 0x3F060A92u);
}

TEST_F(ZFightControllerTest, AddActorWritesOnlyTheLowChannelByteAndPreservesDress)
{
    auto& record = Controller->aAttackers[0];
    record.iChannel = 0xA1B2C355u;
    record.rTargetDress = 0x12345678u;
    EXPECT_EQ(Controller->AddActor(Actor->GetRef(), -7, Status::HUNTING, Target->GetRef()), 0);
    EXPECT_EQ(record.rActor, Actor->GetRef());
    EXPECT_EQ(record.iChannel, 0xA1B2C3F9u);
    EXPECT_EQ(record.status, Status::HUNTING);
    EXPECT_EQ(record.style, eAttackStyle_NORMAL);
    EXPECT_EQ(record.rTarget, Target->GetRef());
    EXPECT_EQ(record.rTargetDress, 0x12345678u);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 1);
    EXPECT_NE(Controller->m_lRoutCases & 8u, 0u);
}

TEST_F(ZFightControllerTest, AddingExistingActorUpdatesStatusButNotChannelTargetDressOrStyle)
{
    Add(Actor, Status::ENGAGED);
    auto& record = Controller->aAttackers[0];
    record.style = eAttackStyle_DEFENSIVE;
    record.rTargetDress = 0xABCDEF01u;
    EXPECT_EQ(Controller->AddActor(Actor->GetRef(), 27, Status::STANDBY, 0x123u), 0);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 1);
    EXPECT_EQ(record.iChannel, 0xA1B2C3F9u);
    EXPECT_EQ(record.status, Status::STANDBY);
    EXPECT_EQ(record.style, eAttackStyle_DEFENSIVE);
    EXPECT_EQ(record.rTarget, Target->GetRef());
    EXPECT_EQ(record.rTargetDress, 0xABCDEF01u);
}

TEST_F(ZFightControllerTest, RemoveActorCopiesOnlyActorChannelByteAndStatusFromLastRecord)
{
    Controller->iNrOfEngagedActors = 3;
    SetRecord(Controller->aAttackers[0], 11, 0x11223344u, Status::ENGAGED, 101, 201, eAttackStyle_RETREAT);
    SetRecord(Controller->aAttackers[1], 12, 0x55667788u, Status::HUNTING, 102, 202, eAttackStyle_DEFENSIVE);
    SetRecord(Controller->aAttackers[2], 13, 0x99AABBFEu, Status::STANDBY, 103, 203, eAttackStyle_NORMAL);
    Controller->RemoveActor(12);
    const auto& moved = Controller->aAttackers[1];
    EXPECT_EQ(Controller->iNrOfEngagedActors, 2);
    EXPECT_EQ(moved.rActor, 13u);
    EXPECT_EQ(moved.iChannel, 0x556677FEu);
    EXPECT_EQ(moved.status, Status::STANDBY);
    EXPECT_EQ(moved.style, eAttackStyle_DEFENSIVE);
    EXPECT_EQ(moved.rTarget, 102u);
    EXPECT_EQ(moved.rTargetDress, 202u);
    EXPECT_EQ(Controller->aAttackers[0].rActor, 11u);
    // Native removal does not clear the now-unused last record.
    EXPECT_EQ(Controller->aAttackers[2].rActor, 13u);
    EXPECT_EQ(Controller->aAttackers[2].iChannel, 0x99AABBFEu);
    EXPECT_EQ(Controller->aAttackers[2].rTarget, 103u);
}

TEST_F(ZFightControllerTest, SignOffRetainsNativeEmptyMissingLastAndMovedReturnContracts)
{
    EXPECT_EQ(Controller->SignOffNativeResult(99), 0);
    Controller->iNrOfEngagedActors = 3;
    for (int i = 0; i < 3; ++i) Controller->aAttackers[i].rActor = 11u + i;
    EXPECT_EQ(Controller->SignOffNativeResult(99), 3);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 3);
    const auto expected = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(Controller)) + 24u);
    EXPECT_EQ(Controller->SignOffNativeResult(12), expected);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 2);
    EXPECT_EQ(Controller->SignOffNativeResult(13), 1);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 1);
    Controller->SignOff(11);
    EXPECT_EQ(Controller->iNrOfEngagedActors, 0);
}

TEST_F(ZFightControllerTest, QueryTargetUsesSignedByteChannelAndExactWildcardWithoutStatusFiltering)
{
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -999), 0u);
    Add(Actor, Status::STANDBY);
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -7), Target->GetRef());
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -999), Target->GetRef());
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), 249), 0u);
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -998), 0u);
    EXPECT_EQ(Controller->QueryTarget(Target->GetRef(), -999), 0u);
}

TEST_F(ZFightControllerTest, UpdateTargetInfoChangesOnlyTargetFieldsAndRetainsNativeResult)
{
    EXPECT_EQ(Controller->UpdateTargetInfoNativeResult(99, 1, 2), 0);
    Controller->iNrOfEngagedActors = 3;
    for (int i = 0; i < 3; ++i) Controller->aAttackers[i].rActor = 11u + i;
    EXPECT_EQ(Controller->UpdateTargetInfoNativeResult(99, 1, 2), 3);
    EXPECT_EQ(Controller->UpdateTargetInfoNativeResult(13, 101, 201), 6);
    const auto& record = Controller->aAttackers[2];
    EXPECT_EQ(record.rTarget, 101u);
    EXPECT_EQ(record.rTargetDress, 201u);
    EXPECT_EQ(record.rActor, 13u);
    EXPECT_EQ(record.iChannel, 0xA1B2C300u);
    EXPECT_EQ(record.status, Status::STANDBY);
    EXPECT_EQ(record.style, eAttackStyle_AGGRESIVE);
    Controller->UpdateTargetInfo(12, 102, 202);
    EXPECT_EQ(Controller->aAttackers[1].rTarget, 102u);
    EXPECT_EQ(Controller->aAttackers[1].rTargetDress, 202u);
}

TEST_F(ZFightControllerTest, StrengthSumsFilterTargetAndDistinguishEngagedHuntingAndStandby)
{
    auto* hunting = MakeProbe(7.0f, 3);
    auto* standby = MakeProbe(100.0f, 4);
    auto* unrelated = MakeProbe(200.0f, 5);
    auto* invalidStatus = MakeProbe(400.0f, 6);
    Add(Actor, Status::ENGAGED);
    Add(hunting, Status::HUNTING);
    Add(standby, Status::STANDBY);
    Add(unrelated, Status::ENGAGED, Actor->GetRef());
    Add(invalidStatus, static_cast<Status>(-1));
    EXPECT_FLOAT_EQ(Controller->GetAttackerStrength(Target->GetRef()), 5.0f);
    EXPECT_FLOAT_EQ(Controller->GetTotalStrength(Target->GetRef()), 12.0f);
    EXPECT_EQ(Actor->StrengthQueries, 2);
    EXPECT_EQ(hunting->StrengthQueries, 1);
    EXPECT_EQ(standby->StrengthQueries, 0);
    EXPECT_EQ(unrelated->StrengthQueries, 0);
    EXPECT_EQ(invalidStatus->StrengthQueries, 0);
    EXPECT_EQ(Target->StrengthQueries, 0);
}

TEST_F(ZFightControllerTest, BalanceProbesTargetFirstAndUsesEngagedRatherThanTotalRatioForStyle)
{
    auto* hunting = MakeProbe(100.0f, 3);
    auto* standby = MakeProbe(200.0f, 4);
    auto* unrelated = MakeProbe(300.0f, 5);
    Add(Actor, Status::ENGAGED);
    Add(hunting, Status::HUNTING);
    Add(standby, Status::STANDBY);
    Add(unrelated, Status::ENGAGED, Actor->GetRef());
    stlp::vector<int> order;
    for (auto* probe : {Target, Actor, hunting, standby, unrelated}) probe->Order = &order;
    EXPECT_EQ(Balance(), eAttackStyle_RETREAT); // ENGAGED ratio == 0.5, total ratio == 10.5.
    ASSERT_EQ(order.size(), 4u);
    EXPECT_EQ(order[0], 1);
    EXPECT_EQ(order[1], 2);
    EXPECT_EQ(order[2], 2);
    EXPECT_EQ(order[3], 3);
    EXPECT_EQ(Controller->m_eCurrentAttackStyle, eAttackStyle_RETREAT);
    EXPECT_EQ(Controller->aAttackers[0].style, eAttackStyle_RETREAT);
    EXPECT_EQ(Controller->aAttackers[1].style, eAttackStyle_NORMAL);
    EXPECT_EQ(Controller->aAttackers[2].style, eAttackStyle_NORMAL);
    EXPECT_EQ(Controller->aAttackers[3].style, eAttackStyle_NORMAL);
    EXPECT_EQ(Actor->Script->StyleCommands, 1);
    EXPECT_EQ(Actor->Script->LastStyle, eAttackStyle_RETREAT);
    EXPECT_EQ(hunting->Script->StyleCommands, 0);
    EXPECT_EQ(standby->Script->StyleCommands, 0);
    EXPECT_EQ(unrelated->Script->StyleCommands, 0);
    EXPECT_EQ(Controller->pRadio, nullptr);
}

TEST_F(ZFightControllerTest, BalanceStyleBoundariesUseStrictHalfAndInclusiveOne)
{
    Target->Strength = 1.0f;
    Add(Actor, Status::ENGAGED);
    struct Case { float Strength; eAttackStyle Style; };
    const Case cases[]{
        {0.0f, eAttackStyle_RETREAT},
        {0.5f, eAttackStyle_RETREAT},
        {std::nextafter(0.5f, 1.0f), eAttackStyle_DEFENSIVE},
        {std::nextafter(1.0f, 0.0f), eAttackStyle_DEFENSIVE},
        {1.0f, eAttackStyle_NORMAL},
        {14.0f, eAttackStyle_NORMAL},
        {std::nextafter(14.0f, 15.0f), eAttackStyle_NORMAL},
        {std::numeric_limits<float>::infinity(), eAttackStyle_NORMAL}
    };
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Strength);
        Actor->Strength = test.Strength;
        const int expectedCommands = Actor->Script->StyleCommands +
            static_cast<int>(Controller->m_eCurrentAttackStyle != test.Style);
        EXPECT_EQ(Balance(), test.Style);
        EXPECT_EQ(Controller->m_eCurrentAttackStyle, test.Style);
        EXPECT_EQ(Actor->Script->StyleCommands, expectedCommands);
        EXPECT_EQ(Actor->Script->LastStyle, test.Style);
    }
}

TEST_F(ZFightControllerTest, EqualStrengthStyleDoesNotRoundTheReciprocalBeforeTheFirstProduct)
{
    Add(Actor, Status::ENGAGED);
    for (const float strength : {41.0f, 47.0f, 55.0f, 61.0f, 82.0f})
    {
        Target->Strength = strength;
        Actor->Strength = strength;
        EXPECT_EQ(Balance(), eAttackStyle_NORMAL);
    }
}

TEST_F(ZFightControllerTest, BalanceReplacesOnlyZeroTargetStrengthWithOne)
{
    Add(Actor, Status::ENGAGED);
    Actor->Strength = 0.75f;
    Target->Strength = 0.0f;
    EXPECT_EQ(Balance(), eAttackStyle_DEFENSIVE);
    Target->Strength = -0.0f;
    EXPECT_EQ(Balance(), eAttackStyle_DEFENSIVE);
    Target->Strength = 0.25f;
    EXPECT_EQ(Balance(), eAttackStyle_NORMAL); // No QueryShouldAttack-style clamp to five.
    Target->Strength = std::numeric_limits<float>::infinity();
    EXPECT_EQ(Balance(), eAttackStyle_RETREAT);
}

TEST_F(ZFightControllerTest, BalanceRejectsNegativeTargetEngagedOrHuntingTotalStrength)
{
    Add(Actor, Status::ENGAGED);
    Target->Strength = -1.0f;
    EXPECT_THROW(Balance(), std::runtime_error);
    Target->Strength = 1.0f;
    Actor->Strength = -1.0f;
    EXPECT_THROW(Balance(), std::runtime_error);
    Actor->Strength = 0.0f;
    auto* hunting = MakeProbe(-1.0f, 3);
    Add(hunting, Status::HUNTING);
    EXPECT_THROW(Balance(), std::runtime_error);
}

TEST_F(ZFightControllerTest, BalanceAllowsNaNTargetBecausePcAssertsAnyNegativeNotAllNonnegative)
{
    Add(Actor, Status::ENGAGED);
    Target->Strength = std::numeric_limits<float>::quiet_NaN();
    eAttackStyle style = eAttackStyle_AGGRESIVE;
    ASSERT_NO_THROW(style = Balance());
    EXPECT_EQ(style, eAttackStyle_RETREAT);
}

TEST_F(ZFightControllerTest, BalanceAllowsNaNEngagedStrengthAndSelectsUnorderedRetreat)
{
    Add(Actor, Status::ENGAGED);
    Actor->Strength = std::numeric_limits<float>::quiet_NaN();
    eAttackStyle style = eAttackStyle_AGGRESIVE;
    ASSERT_NO_THROW(style = Balance());
    EXPECT_EQ(style, eAttackStyle_RETREAT);
}

TEST_F(ZFightControllerTest, BalanceAllowsNaNTotalWhileStyleStillUsesFiniteEngagedStrength)
{
    Add(Actor, Status::ENGAGED);
    Actor->Strength = 7.5f;
    Add(MakeProbe(std::numeric_limits<float>::quiet_NaN(), 3), Status::HUNTING);
    eAttackStyle style = eAttackStyle_AGGRESIVE;
    ASSERT_NO_THROW(style = Balance());
    EXPECT_EQ(style, eAttackStyle_DEFENSIVE);
}

TEST_F(ZFightControllerTest, BalanceStillRejectsNegativeStrengthWhenAnotherOperandIsNaN)
{
    Add(Actor, Status::ENGAGED);
    Target->Strength = std::numeric_limits<float>::quiet_NaN();
    Actor->Strength = -1.0f;
    EXPECT_THROW(Balance(), std::runtime_error);
}

TEST_F(ZFightControllerTest, AssistanceGateBlocksAtZeroElapsedAndAtExactlyFiveSeconds)
{
    Add(Actor, Status::ENGAGED);
    auto* standby = MakeProbe(100.0f, 3);
    Add(standby, Status::STANDBY);
    for (const int ticks : {0, 5120})
    {
        SysInterface().FrameTime.secs = ticks;
        ASSERT_NO_THROW(Balance());
        EXPECT_FLOAT_EQ(Controller->m_fLastRequestAssistanceTime, 0.0f);
        EXPECT_EQ(Controller->aAttackers[1].status, Status::STANDBY);
        EXPECT_EQ(standby->StrengthQueries, 0);
        EXPECT_EQ(standby->Commands, 0);
    }
    // Frame time is measured against the stored request time, not process uptime.
    SysInterface().FrameTime.secs = 123 * 1024;
    Controller->m_fLastRequestAssistanceTime = 123.0f;
    ASSERT_NO_THROW(Balance());
    EXPECT_EQ(standby->Commands, 0);
    EXPECT_EQ(Controller->pRadio, nullptr);
}

TEST_F(ZFightControllerTest, AssistanceGateRequestsAfterFiveSecondsAndRecordsFrameTime)
{
    Add(Actor, Status::ENGAGED);
    auto* standby = MakeProbe(46.0f, 3); // Required force is 10 * 5 - 5 == 45.
    Add(standby, Status::STANDBY);
    SysInterface().FrameTime.secs = 5121;
    EXPECT_EQ(Balance(), eAttackStyle_RETREAT);
    EXPECT_FLOAT_EQ(Controller->m_fLastRequestAssistanceTime, 5121.0f / 1024.0f);
    EXPECT_EQ(Controller->aAttackers[1].status, Status::HUNTING);
    EXPECT_EQ(standby->StrengthQueries, 1);
    EXPECT_EQ(standby->Commands, 1);
    EXPECT_EQ(standby->LastMessage, 0x91Fu);
    EXPECT_EQ(Actor->Script->BackupCommands, 1);
    EXPECT_EQ(Actor->Script->StyleCommands, 1);
    EXPECT_EQ(Actor->Script->LastStyle, eAttackStyle_RETREAT);
    EXPECT_EQ(standby->Script->BackupCommands, 0);
    EXPECT_EQ(Controller->pRadio, nullptr);
}

TEST_F(ZFightControllerTest, AssistanceGateUsesTotalRatioAndDoesNotRequestAtExactlyFive)
{
    Add(Actor, Status::ENGAGED);
    Add(MakeProbe(45.0f, 3), Status::HUNTING);
    SysInterface().FrameTime.secs = 5121;
    EXPECT_EQ(Balance(), eAttackStyle_RETREAT);
    EXPECT_FLOAT_EQ(Controller->m_fLastRequestAssistanceTime, 0.0f);
    EXPECT_EQ(Controller->pRadio, nullptr);
}

TEST_F(ZFightControllerTest, InvalidTargetReturnsNormalWithoutReadingStrengthOrChangingState)
{
    auto* wrongType = MakeGeom<ZSTDOBJ>();
    Controller->m_eCurrentAttackStyle = eAttackStyle_DEFENSIVE;
    for (const ZREF target : {ZREF{0}, wrongType->GetRef()})
    {
        EXPECT_EQ(Controller->BalanceCombatStrength(Actor->GetRef(), -7, target), eAttackStyle_NORMAL);
        EXPECT_EQ(Controller->AttackingTargetNativeResult(Actor->GetRef(), -7, target), eAttackStyle_NORMAL);
        Controller->AttackingTarget(-7, Actor->GetRef(), target);
        Controller->HuntingTarget(Actor->GetRef(), -7, target);
        Controller->Standby(Actor->GetRef(), -7, target);
    }
    EXPECT_EQ(Controller->iNrOfEngagedActors, 0);
    EXPECT_EQ(Controller->m_eCurrentAttackStyle, eAttackStyle_DEFENSIVE);
    EXPECT_EQ(Actor->StrengthQueries, 0);
}

TEST_F(ZFightControllerTest, FullListReturnsAggressiveBeforeResolvingInvalidTarget)
{
    Controller->iNrOfEngagedActors = ZFightController::MAX_MEMBERS_NR;
    EXPECT_EQ(Controller->AttackingTargetNativeResult(Actor->GetRef(), -7, 0), eAttackStyle_AGGRESIVE);
    Controller->HuntingTarget(Actor->GetRef(), -7, Target->GetRef());
    Controller->Standby(Actor->GetRef(), -7, Target->GetRef());
    EXPECT_EQ(Controller->iNrOfEngagedActors, ZFightController::MAX_MEMBERS_NR);
    EXPECT_EQ(Target->StrengthQueries, 0);
}

TEST_F(ZFightControllerTest, HuntingAndStandbyValidateTargetThenReuseStatusOnlyAdd)
{
    Controller->HuntingTarget(Actor->GetRef(), 249, Target->GetRef());
    ASSERT_EQ(Controller->iNrOfEngagedActors, 1);
    EXPECT_EQ(Controller->aAttackers[0].status, Status::HUNTING);
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -7), Target->GetRef());
    Controller->Standby(Actor->GetRef(), 33, Actor->GetRef());
    EXPECT_EQ(Controller->iNrOfEngagedActors, 1);
    EXPECT_EQ(Controller->aAttackers[0].status, Status::STANDBY);
    EXPECT_EQ(Controller->QueryTarget(Actor->GetRef(), -7), Target->GetRef());
}

TEST_F(ZFightControllerTest, UpdateAttackStyleOnlyChangesEngagedRecordsForTheRequestedTarget)
{
    Add(Actor, Status::ENGAGED);
    auto* hunting = MakeProbe(1.0f, 3);
    auto* standby = MakeProbe(1.0f, 4);
    auto* unrelated = MakeProbe(1.0f, 5);
    Add(hunting, Status::HUNTING);
    Add(standby, Status::STANDBY);
    Add(unrelated, Status::ENGAGED, Actor->GetRef());
    Controller->UpdateAttackStyle(eAttackStyle_DEFENSIVE, Target->GetRef());
    EXPECT_EQ(Controller->aAttackers[0].style, eAttackStyle_DEFENSIVE);
    for (int i = 1; i < 4; ++i) EXPECT_EQ(Controller->aAttackers[i].style, eAttackStyle_NORMAL);
    EXPECT_EQ(Actor->Script->StyleCommands, 1);
    EXPECT_EQ(Actor->Script->LastStyle, eAttackStyle_DEFENSIVE);
    EXPECT_EQ(hunting->Script->StyleCommands, 0);
    EXPECT_EQ(standby->Script->StyleCommands, 0);
    EXPECT_EQ(unrelated->Script->StyleCommands, 0);
    Controller->UpdateAttackStyle(eAttackStyle_DEFENSIVE, Target->GetRef());
    EXPECT_EQ(Actor->Script->StyleCommands, 1); // An unchanged record must not be notified twice.
    EXPECT_EQ(Controller->m_eCurrentAttackStyle, eAttackStyle_NORMAL);
}

TEST_F(ZFightControllerTest, UnchangedGlobalStyleDoesNotRefreshIndividualAttackerStyles)
{
    Target->Strength = 1.0f;
    Add(Actor, Status::ENGAGED);
    Controller->aAttackers[0].style = eAttackStyle_RETREAT;
    EXPECT_EQ(Balance(), eAttackStyle_NORMAL);
    EXPECT_EQ(Controller->aAttackers[0].style, eAttackStyle_RETREAT);
    EXPECT_EQ(Actor->Script->StyleCommands, 0);
}

TEST_F(ZFightControllerTest, QueryShouldAttackClampsBelowFiveAndUsesStrictTotalRatioThreshold)
{
    Add(Actor, Status::ENGAGED);
    auto* hunting = MakeProbe(10.0f, 3);
    Add(hunting, Status::HUNTING);
    Actor->Strength = 15.0f;
    for (const float strength : {-1.0f, 0.0f, 4.0f, 5.0f})
    {
        Target->Strength = strength;
        EXPECT_FALSE(Controller->QueryShouldAttack(0, Target->GetRef()));
    }
    hunting->Strength = 9.0f;
    EXPECT_TRUE(Controller->QueryShouldAttack(0, Target->GetRef()));
    hunting->Strength = 10.0f;
    Target->Strength = 10.0f;
    EXPECT_TRUE(Controller->QueryShouldAttack(0, Target->GetRef()));
    Target->Strength = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(Controller->QueryShouldAttack(0, Target->GetRef()));
}

TEST_F(ZFightControllerTest, CountOfAttackersMatchesDressAndTargetRegardlessOfStatus)
{
    Add(Actor, Status::ENGAGED);
    Add(MakeProbe(1.0f, 3), Status::HUNTING);
    Add(MakeProbe(1.0f, 4), Status::STANDBY);
    Add(MakeProbe(1.0f, 5), Status::ENGAGED, Actor->GetRef());
    for (int i = 0; i < 4; ++i) Controller->aAttackers[i].rTargetDress = 123;
    Controller->aAttackers[1].rTargetDress = 124;
    EXPECT_EQ(Controller->GetCountOfAttackers(Target->GetRef(), 123), 2);
    EXPECT_EQ(Controller->GetCountOfAttackers(Target->GetRef(), 124), 1);
    EXPECT_EQ(Controller->GetCountOfAttackers(Target->GetRef(), 125), 0);
}

TEST_F(ZFightControllerTest, RequestAssistanceConsumesStandbyAcrossTargetsAndContinuesAtExactZero)
{
    Add(Actor, Status::ENGAGED);
    auto* first = MakeProbe(5.0f, 3);
    auto* second = MakeProbe(2.0f, 4);
    auto* unused = MakeProbe(20.0f, 5);
    Add(first, Status::STANDBY, Actor->GetRef());
    Add(second, Status::STANDBY);
    Add(unused, Status::STANDBY);
    SysInterface().FrameTime.secs = 3072;
    Controller->RequestAssistance(Actor->GetRef(), Target->GetRef(), -7, 5.0f);
    EXPECT_EQ(Controller->aAttackers[0].status, Status::ENGAGED);
    EXPECT_EQ(Controller->aAttackers[1].status, Status::HUNTING);
    EXPECT_EQ(Controller->aAttackers[2].status, Status::HUNTING);
    EXPECT_EQ(Controller->aAttackers[3].status, Status::STANDBY);
    EXPECT_EQ(Controller->aAttackers[1].rTarget, Actor->GetRef());
    EXPECT_EQ(first->Commands, 1);
    EXPECT_EQ(second->Commands, 1);
    EXPECT_EQ(unused->Commands, 0);
    EXPECT_EQ(unused->StrengthQueries, 0);
    EXPECT_EQ(first->LastMessage, 0x91Fu);
    EXPECT_EQ(first->LastSender, nullptr);
    EXPECT_EQ(first->Perception.iEvent, 17);
    EXPECT_FLOAT_EQ(first->Perception.fDistance, 0.0f);
    EXPECT_FLOAT_EQ(first->Perception.vPosition.x, 0.0f);
    EXPECT_FLOAT_EQ(first->Perception.vPosition.y, 0.0f);
    EXPECT_FLOAT_EQ(first->Perception.vPosition.z, 0.0f);
    EXPECT_EQ(first->Perception.rPlayer, Target->GetRef());
    EXPECT_EQ(first->Perception.iState, 4);
    EXPECT_EQ(first->Perception.rSuit, 0u);
    EXPECT_FLOAT_EQ(first->Perception.fTime, 3.0f);
    EXPECT_EQ(first->Perception.iExtra, 0);
    EXPECT_EQ(Actor->Script->BackupCommands, 1);
    EXPECT_EQ(first->Script->BackupCommands, 0);
    EXPECT_EQ(second->Script->BackupCommands, 0);
    EXPECT_EQ(unused->Script->BackupCommands, 0);
    EXPECT_EQ(Controller->pRadio, nullptr); // Standby strength satisfies the request without a radio.
}

TEST_F(ZFightControllerTest, RecordLoadExchangesChannelLowByteAndSignExtendsStatusAndStyle)
{
    ZFightController::sAttacker record;
    SetRecord(record, 11, 0xA1B2C355u, Status::ENGAGED, 12, 13, eAttackStyle_NORMAL);
    FightRecordStream stream(false);
    const uint32_t values[]{101, 0xFE, 0x80, 0xFF, 102, 103};
    for (int i = 0; i < 6; ++i) stream.Values[i] = values[i];
    record.LoadSave(stream);
    EXPECT_EQ(stream.Cursor, 6u);
    EXPECT_EQ(record.rActor, 101u);
    EXPECT_EQ(record.iChannel, 0xA1B2C3FEu);
    EXPECT_EQ(static_cast<int>(record.status), -128);
    EXPECT_EQ(static_cast<int>(record.style), -1);
    EXPECT_EQ(record.rTarget, 102u);
    EXPECT_EQ(record.rTargetDress, 103u);
}

TEST_F(ZFightControllerTest, RecordSaveEmitsOnlyLowChannelByteInNativeFieldOrder)
{
    ZFightController::sAttacker record;
    SetRecord(record, 101, 0xA1B2C3FEu, Status::HUNTING, 102, 103, eAttackStyle_DEFENSIVE);
    FightRecordStream stream(true);
    record.LoadSave(stream);
    const uint32_t expected[]{101, 0xFE, 1, 1, 102, 103};
    ASSERT_EQ(stream.Cursor, 6u);
    for (int i = 0; i < 6; ++i) EXPECT_EQ(stream.Values[i], expected[i]);
    EXPECT_EQ(record.iChannel, 0xA1B2C3FEu);
}
