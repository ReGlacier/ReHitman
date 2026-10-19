#include <BloodMoney/Game/ZHM3DialogControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(std::is_base_of_v<ZBaseConRout, ZHM3DialogControl>);
    static_assert(sizeof(ZHM3DialogControl) == 0x6B4);
    static_assert(sizeof(ZHM3DialogControl::SpeechHistoryEntry) == 8);
    static_assert(sizeof(decltype(ZHM3DialogControl::m_SpeechHistory)) == 0x644);

    class DialogRecordingOutput final : public IOutputSerializerStream
    {
    public:
        explicit DialogRecordingOutput(EContent content)
            : IOutputSerializerStream(TYPE_TagsAndDictionary, content) {}
        ~DialogRecordingOutput() override { End(); }

        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void* data, unsigned int size) override
        {
            RawAddresses.push_back(data);
            const auto* bytes = static_cast<const char*>(data);
            Raw.emplace_back(bytes, bytes + size);
        }
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "");
            return ZToken(static_cast<int32_t>(Names.size() - 1));
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType type) override { FooterTypes.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t& value) override
        {
            UShortAddresses.push_back(&value);
            UShortValues.push_back(value);
        }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { UIntValues.push_back(value); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }

        std::vector<std::string> Names;
        std::vector<EPropertyType> Types;
        std::vector<EPropertyType> FooterTypes;
        std::vector<uint16_t> UShortValues;
                std::vector<uint32_t> UIntValues;
        std::vector<uint16_t*> UShortAddresses;
        std::vector<void*> RawAddresses;
        std::vector<std::vector<char>> Raw;
    };

    struct DialogMemoryOutput final : IOutputStream
    {
        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
        std::vector<char> Bytes;
    };

    struct DialogMemoryInput final : ZInputStreamBase
    {
        explicit DialogMemoryInput(const std::vector<char>& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = std::min(size, static_cast<uint32_t>(Bytes.size() - Offset));
            if (count)
                std::memcpy(address, Bytes.data() + Offset, count);
            Offset += count;
            return count;
        }
        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            uint32_t count = 0;
            while (count < size && Offset < Bytes.size())
            {
                address[count ^ mask] = Bytes[Offset++];
                ++count;
            }
            return count;
        }
        const std::vector<char>& Bytes;
        size_t Offset = 0;
    };

    struct DialogEndInput
    {
        ZPackedInput& Input;
        ~DialogEndInput()
        {
            if (!Input.m_Finished)
                Input.End();
        }
    };

    uint32_t ReadWord(const ZHM3DialogControl& dialog, size_t offset)
    {
        uint32_t value;
        std::memcpy(&value, reinterpret_cast<const char*>(&dialog) + offset, sizeof(value));
        return value;
    }

    void WriteWord(ZHM3DialogControl& dialog, size_t offset, uint32_t value)
    {
        std::memcpy(reinterpret_cast<char*>(&dialog) + offset, &value, sizeof(value));
    }

    class ZHM3DialogControlTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeoms = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            EngineFixture::SetUp();
            PreviousConfiguration = SysInterface().m_pConfiguration;
            // The geom buffer owns the event arena and resolves the null actor REFs on load.
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 8192, 1024, 32768);
        }
        void TearDown() override
        {
            while (EventCount)
                Events[--EventCount]->Delete();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousGeoms;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }
        ZHM3DialogControl* MakeDialog(const char* alias = "DialogControl")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event)
                return nullptr;
            Events[EventCount++] = event;
            return dynamic_cast<ZHM3DialogControl*>(event);
        }
        void InstallGame()
        {
            const bool previousInitConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = previousInitConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
        }

        ZHM3GameData* Game = nullptr;

    private:
        ZBaseConRout* Events[8]{};
        unsigned EventCount = 0;
        ZGeomBuffer* PreviousGeoms = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
    };

    TEST_F(ZHM3DialogControlTest, BothFactoryAliasesCreateRegisteredDialogEvents)
    {
        auto& factory = ZBaseConRout::GetFactory();
        for (const char* alias : {"DialogControl", "ZGEOM_DialogControl"})
        {
            SCOPED_TRACE(alias);
            auto* producer = factory.Find(alias);
            ASSERT_NE(producer, nullptr);
            EXPECT_EQ(producer->Size(), 0x6B4u);
            EXPECT_EQ(producer->RoutCases(), 48u);
            EXPECT_EQ(producer->m_lPrio, 0);
            auto* dialog = MakeDialog(alias);
            ASSERT_NE(dialog, nullptr);
            EXPECT_EQ(dialog->GetRoutClassInfo(), producer);
            EXPECT_EQ(dialog->m_lRoutCases, 48u);
            EXPECT_EQ(&dialog->GetProperties(), &ZHM3DialogControl::Info);
            EXPECT_NE(dialog->GetRef(), 0u);
            EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(dialog->GetRef()), dialog);
        }
    }

    TEST_F(ZHM3DialogControlTest, LayoutAndAnonymousSavedGamePropertyChainMatchPc)
    {
        const size_t offsets[] = {
            offsetof(ZHM3DialogControl, m_pFirstActor), offsetof(ZHM3DialogControl, m_pSecondActor),
            offsetof(ZHM3DialogControl, m_pCurrentSpeaker), offsetof(ZHM3DialogControl, m_FirstRoleSuffix),
            offsetof(ZHM3DialogControl, m_SecondRoleSuffix), offsetof(ZHM3DialogControl, m_DialogBaseName),
            offsetof(ZHM3DialogControl, m_iNextLine), offsetof(ZHM3DialogControl, m_fAdvanceDelay),
            offsetof(ZHM3DialogControl, m_rDialogSound), offsetof(ZHM3DialogControl, m_lDialogFlags),
            offsetof(ZHM3DialogControl, m_vHMPositionBeforeDialog), offsetof(ZHM3DialogControl, m_msgDialogPlaying),
            offsetof(ZHM3DialogControl, m_rEndNotifyTarget), offsetof(ZHM3DialogControl, m_msgEndNotify),
            offsetof(ZHM3DialogControl, m_SpeechHistory)};
        const size_t expected[] = {0x30, 0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C,
            0x50, 0x54, 0x58, 0x64, 0x68, 0x6C, 0x70};
        for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
            EXPECT_EQ(offsets[i], expected[i]) << i;

        const auto& info = ZHM3DialogControl::Info;
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        const uintptr_t propertyOffsets[] = {
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_pFirstActor)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_pSecondActor)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_pCurrentSpeaker)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_FirstRoleSuffix)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_SecondRoleSuffix)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_DialogBaseName)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_iNextLine)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_fAdvanceDelay)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_rDialogSound)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZHM3DialogControl, m_vHMPositionBeforeDialog))};
        ASSERT_NE(info.First, nullptr);
        auto* actorTable = reinterpret_cast<const RTP::ZDataProperty<ZGEOM*>*>(info.First)->m_VirtualTable;
        ASSERT_NE(actorTable, nullptr);
        EXPECT_NE(actorTable->Load, nullptr);
        EXPECT_NE(actorTable->Save, nullptr);
        const void* tables[] = {actorTable, actorTable, actorTable, &RTP::VirtualTables::Data_ZRTString,
            &RTP::VirtualTables::Data_ZRTString, &RTP::VirtualTables::Data_ZRTString,
            &RTP::VirtualTables::Data_int, &RTP::VirtualTables::Data_float,
            &RTP::VirtualTables::Data_uint, &RTP::VirtualTables::Data_float_3};
        size_t count = 0;
        for (auto* node = info.First; node; node = node->m_Next, ++count)
        {
            ASSERT_LT(count, 10u);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 2u);
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<int>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), propertyOffsets[count]);
            EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[count]);
        }
        EXPECT_EQ(count, 10u);
    }

    TEST_F(ZHM3DialogControlTest, ActorPropertyCallbacksLoadNamesForLevelAndSimpleRepack)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        dialog->m_iNextLine = 73;
        for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SimpleRepack})
        {
            SCOPED_TRACE(static_cast<int>(content));
            DialogMemoryOutput memory;
            {
                const auto type = static_cast<ISerializerStream::EType>(
                    ISerializerStream::TYPE_TagsAndDictionary | ISerializerStream::TYPE_StringTable);
                ZPackedOutput output(memory, nullptr, type, content, false);
                for (int i = 0; i < 3; ++i)
                {
                    const char* name = i == 0 ? nullptr : "";
                    output.Exchange(static_cast<const char*>(nullptr), name);
                }
                output.End();
            }
            DialogMemoryInput bytes(memory.Bytes);
            ZPackedInput input(&bytes);
            DialogEndInput end{input};
            EXPECT_EQ(input.m_Content, content);
            auto* node = dialog->GetProperties().First;
            // Direct callbacks deliberately bypass filter 2, which excludes level/repack traversal.
            for (int i = 0; i < 3; ++i)
            {
                ASSERT_NE(node, nullptr);
                auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*>*>(node);
                ASSERT_NE(property->m_VirtualTable, nullptr);
                ASSERT_NE(property->m_VirtualTable->Load, nullptr);
                property->m_VirtualTable->Load(property, input, *dialog);
                node = node->m_Next;
            }
            EXPECT_EQ(dialog->m_pFirstActor, nullptr);
            EXPECT_EQ(dialog->m_pSecondActor, nullptr);
            EXPECT_EQ(dialog->m_pCurrentSpeaker, nullptr);
            EXPECT_EQ(dialog->m_iNextLine, 73);
        }
    }

    TEST_F(ZHM3DialogControlTest, SavedGameActorPropertyCallbacksLoadAndSaveNativeUIntRefs)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        DialogMemoryOutput memory;
        {
            ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_TagsAndDictionary,
                ISerializerStream::CONTENT_SavedGame, false);
            for (int i = 0; i < 3; ++i)
            {
                uint32_t ref = 0;
                output.Exchange(static_cast<const char*>(nullptr), ref);
            }
            output.End();
        }
        DialogMemoryInput bytes(memory.Bytes);
        ZPackedInput input(&bytes);
        DialogEndInput end{input};
        DialogRecordingOutput recording(ISerializerStream::CONTENT_SavedGame);
        auto* node = dialog->GetProperties().First;
        for (int i = 0; i < 3; ++i)
        {
            ASSERT_NE(node, nullptr);
            auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*>*>(node);
            ASSERT_NE(property->m_VirtualTable, nullptr);
            ASSERT_NE(property->m_VirtualTable->Load, nullptr);
            ASSERT_NE(property->m_VirtualTable->Save, nullptr);
            property->m_VirtualTable->Load(property, input, *dialog);
            property->m_VirtualTable->Save(property, recording, *dialog);
            node = node->m_Next;
        }
        EXPECT_EQ(dialog->m_pFirstActor, nullptr);
        EXPECT_EQ(dialog->m_pSecondActor, nullptr);
        EXPECT_EQ(dialog->m_pCurrentSpeaker, nullptr);
        EXPECT_EQ(recording.Names, (std::vector<std::string>{"", "", ""}));
        EXPECT_EQ(recording.Types, (std::vector<ISerializerStream::EPropertyType>(3, ISerializerStream::PT_UInt32)));
        EXPECT_EQ(recording.FooterTypes, recording.Types);
        EXPECT_EQ(recording.UIntValues, (std::vector<uint32_t>{0, 0, 0}));
        EXPECT_TRUE(recording.UShortValues.empty());
        EXPECT_TRUE(recording.Raw.empty());
    }

    TEST_F(ZHM3DialogControlTest, ActorPropertyCallbacksAssertOnSaveOutsideSavedGame)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SimpleRepack})
        {
            SCOPED_TRACE(static_cast<int>(content));
            DialogRecordingOutput output(content);
            auto* node = dialog->GetProperties().First;
            for (int i = 0; i < 3; ++i)
            {
                ASSERT_NE(node, nullptr);
                auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*>*>(node);
                ASSERT_NE(property->m_VirtualTable, nullptr);
                ASSERT_NE(property->m_VirtualTable->Save, nullptr);
                EXPECT_THROW(property->m_VirtualTable->Save(property, output, *dialog), std::runtime_error);
                node = node->m_Next;
            }
            EXPECT_TRUE(output.Names.empty());
            EXPECT_TRUE(output.Types.empty());
            EXPECT_TRUE(output.FooterTypes.empty());
            EXPECT_TRUE(output.UIntValues.empty());
            EXPECT_TRUE(output.Raw.empty());
        }
    }

    TEST_F(ZHM3DialogControlTest, ConstructorInitializesFlagsActorsStringsAndAllHistorySlots)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->m_pFirstActor, nullptr);
        EXPECT_EQ(dialog->m_pSecondActor, nullptr);
        EXPECT_EQ(dialog->m_pCurrentSpeaker, nullptr);
        EXPECT_EQ(static_cast<const char*>(dialog->m_FirstRoleSuffix), nullptr);
        EXPECT_EQ(static_cast<const char*>(dialog->m_SecondRoleSuffix), nullptr);
        EXPECT_EQ(static_cast<const char*>(dialog->m_DialogBaseName), nullptr);
        EXPECT_EQ(dialog->m_iNextLine, 0);
        EXPECT_FLOAT_EQ(dialog->m_fAdvanceDelay, 0.0f);
        EXPECT_EQ(dialog->m_rDialogSound, 0u);
        EXPECT_EQ(dialog->GetDialogFlags(), 0x22Cu);
        EXPECT_FALSE(dialog->IsPlaying());
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.x, 0.0f);
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.y, 0.0f);
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.z, 0.0f);
        EXPECT_EQ(dialog->m_rEndNotifyTarget, 0u);
        EXPECT_EQ(dialog->m_msgDialogPlaying,
            EngineData().RegisterZMsg("MSG_DIALOGPLAYING", 0, __FILE__, __LINE__));
        EXPECT_EQ(dialog->m_SpeechHistory.Count(), 0u);
        EXPECT_EQ(dialog->m_SpeechHistory.TotalNrEntries(), 200u);
        for (const auto& entry : dialog->m_SpeechHistory.m_Array)
        {
            EXPECT_EQ(entry.m_lOriginalSound, 0u);
            EXPECT_EQ(entry.m_lLastPlayedTicks, 0);
        }
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0), 0);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0xFFFFFFFFu), 0);
    }

    TEST_F(ZHM3DialogControlTest, HistoryUsesFullSoundIdsAndUpdatesWithoutAddingDuplicates)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        dialog->SetLastTimeOfSpeech(0, -17);
        dialog->SetLastTimeOfSpeech(0xABCD0001u, 125);
        dialog->SetLastTimeOfSpeech(1, -2048);
        EXPECT_EQ(dialog->m_SpeechHistory.Count(), 3u);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0), -17);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0xABCD0001u), 125);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(1), -2048);
        dialog->SetLastTimeOfSpeech(0xABCD0001u, -4096);
        EXPECT_EQ(dialog->m_SpeechHistory.Count(), 3u);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0xABCD0001u), -4096);
        EXPECT_EQ(dialog->m_SpeechHistory.m_Array[1].m_lLastPlayedTicks, -4096);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0xFFFF0001u), 0);
    }

    TEST_F(ZHM3DialogControlTest, FullHistoryRejectsNewIdsButStillUpdatesFirstMiddleAndLast)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        for (uint32_t i = 0; i < 200; ++i)
            dialog->SetLastTimeOfSpeech(0x80000000u + i, -static_cast<int32_t>(i + 1));
        ASSERT_EQ(dialog->m_SpeechHistory.Count(), 200u);
        dialog->SetLastTimeOfSpeech(0xFFFFFFFFu, 999);
        EXPECT_EQ(dialog->m_SpeechHistory.Count(), 200u);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(0xFFFFFFFFu), 0);
        for (uint32_t i = 0; i < 200; ++i)
        {
            EXPECT_EQ(dialog->m_SpeechHistory.m_Array[i].m_lOriginalSound, 0x80000000u + i);
            EXPECT_EQ(dialog->GetLastTimeOfSpeech(0x80000000u + i), -static_cast<int32_t>(i + 1));
        }
        for (uint32_t i : {0u, 100u, 199u})
        {
            dialog->SetLastTimeOfSpeech(0x80000000u + i, static_cast<int32_t>(1000 + i));
            EXPECT_EQ(dialog->GetLastTimeOfSpeech(0x80000000u + i), static_cast<int32_t>(1000 + i));
        }
        EXPECT_EQ(dialog->m_SpeechHistory.Count(), 200u);
    }

    TEST_F(ZHM3DialogControlTest, SettersPreserveUnrelatedFlagsAndMessageWordHighHalf)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        WriteWord(*dialog, 0x54, 0xA55AFBDFu);
        dialog->SetDialogSkipable(true);
        EXPECT_EQ(ReadWord(*dialog, 0x54), 0xA55AFBFFu);
        EXPECT_EQ(dialog->GetDialogFlags(), 0xFBFFu);
        EXPECT_TRUE(dialog->IsPlaying());
        dialog->SetDialogSkipable(false);
        dialog->SetDialogSkipable(false);
        EXPECT_EQ(ReadWord(*dialog, 0x54), 0xA55AFBDFu);
        dialog->m_lDialogFlags &= ~(ZHM3DialogControl::Playing | ZHM3DialogControl::HMPositionSpecified);
        EXPECT_FALSE(dialog->IsPlaying());
        const auto flags = dialog->GetDialogFlags();
        const auto playingMessage = dialog->m_msgDialogPlaying;
        WriteWord(*dialog, 0x6C, 0xC0DEFFFFu);
        dialog->NotifyOnEnd(0x12345678u, static_cast<ZMSGID>(0xBEEF));
        EXPECT_EQ(dialog->m_rEndNotifyTarget, 0x12345678u);
        EXPECT_EQ(ReadWord(*dialog, 0x6C), 0xC0DEBEEFu);
        EXPECT_EQ(dialog->GetDialogFlags(), flags);
        EXPECT_EQ(dialog->m_msgDialogPlaying, playingMessage);
        dialog->SetHMPositionBeforeDialog(ZVector3(1.5f, -2.0f, 37.25f));
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.x, 1.5f);
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.y, -2.0f);
        EXPECT_FLOAT_EQ(dialog->m_vHMPositionBeforeDialog.z, 37.25f);
        EXPECT_EQ(dialog->GetDialogFlags(), flags | ZHM3DialogControl::HMPositionSpecified);
        EXPECT_EQ(ReadWord(*dialog, 0x54) >> 16, 0xA55Au);
        dialog->NotifyOnEnd(0, 0);
        EXPECT_EQ(dialog->m_rEndNotifyTarget, 0u);
        EXPECT_EQ(ReadWord(*dialog, 0x6C), 0xC0DE0000u);
    }

    TEST_F(ZHM3DialogControlTest, InitPublishesControllerAndClearsOnlyActiveHistoryCount)
    {
        InstallGame();
        auto* first = MakeDialog();
        auto* second = MakeDialog();
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        first->SetLastTimeOfSpeech(17, -100);
        first->m_SpeechHistory.m_Array[199] = {0xDEADBEEFu, -9876};
        first->m_iNextLine = 9;
        const auto flags = first->GetDialogFlags();
        first->Init();
        EXPECT_EQ(Game->m_DialogControl, first);
        EXPECT_EQ(first->m_SpeechHistory.Count(), 0u);
        EXPECT_EQ(first->GetLastTimeOfSpeech(17), 0);
        EXPECT_EQ(first->GetLastTimeOfSpeech(0xDEADBEEFu), 0);
        EXPECT_EQ(first->m_SpeechHistory.m_Array[0].m_lLastPlayedTicks, -100);
        EXPECT_EQ(first->m_SpeechHistory.m_Array[199].m_lLastPlayedTicks, -9876);
        EXPECT_EQ(first->m_iNextLine, 9);
        EXPECT_EQ(first->GetDialogFlags(), flags);
        second->Init();
        EXPECT_EQ(Game->m_DialogControl, second);
        first->SetLastTimeOfSpeech(23, 42);
        EXPECT_EQ(first->m_SpeechHistory.Count(), 1u);
        EXPECT_EQ(first->m_SpeechHistory.m_Array[0].m_lOriginalSound, 23u);
        first->Init();
        EXPECT_EQ(Game->m_DialogControl, first);
        EXPECT_EQ(first->m_SpeechHistory.Count(), 0u);
    }

    TEST_F(ZHM3DialogControlTest, InactiveAndWaitingFramesDoNotAccessGameGuiActorsOrAdvanceTime)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        g_pGameData = nullptr;
        dialog->m_fAdvanceDelay = -3.0f;
        dialog->m_iNextLine = 27;
        const uint16_t work = ZHM3DialogControl::AdvancePending | ZHM3DialogControl::TrackFirstLookAt
            | ZHM3DialogControl::TrackSecondLookAt;
        for (uint16_t flags : {work, static_cast<uint16_t>(work | ZHM3DialogControl::Playing
            | ZHM3DialogControl::WaitingForReady)})
        {
            dialog->m_lDialogFlags = flags;
            dialog->FrameUpdate();
            EXPECT_EQ(dialog->GetDialogFlags(), flags);
            EXPECT_FLOAT_EQ(dialog->m_fAdvanceDelay, -3.0f);
            EXPECT_EQ(dialog->m_iNextLine, 27);
            EXPECT_EQ(dialog->m_pCurrentSpeaker, nullptr);
        }
    }

    TEST_F(ZHM3DialogControlTest, VarsIsExactlyOneSavedGameUShortAndAbsentFromOtherContent)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        dialog->m_lDialogFlags = 0xA5D3;
        for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SavedGame,
            ISerializerStream::CONTENT_SimpleRepack})
        {
            SCOPED_TRACE(static_cast<int>(content));
            DialogRecordingOutput output(content);
            dialog->PostSave(output);
            if (content == ISerializerStream::CONTENT_SavedGame)
            {
                EXPECT_EQ(output.Names, (std::vector<std::string>{"Vars"}));
                EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_UInt16}));
                EXPECT_EQ(output.FooterTypes, output.Types);
                EXPECT_EQ(output.UShortValues, (std::vector<uint16_t>{0xA5D3}));
                ASSERT_EQ(output.UShortAddresses.size(), 1u);
                EXPECT_EQ(output.UShortAddresses[0], &dialog->m_lDialogFlags);
            }
            else
            {
                EXPECT_TRUE(output.Names.empty());
                EXPECT_TRUE(output.Types.empty());
                EXPECT_TRUE(output.UShortValues.empty());
            }
            EXPECT_TRUE(output.Raw.empty());
        }
    }

    TEST_F(ZHM3DialogControlTest, LoadSaveWritesCountAndEntireHistoryAsOneRawBlock)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        dialog->SetLastTimeOfSpeech(0x12345678u, -77);
        dialog->m_SpeechHistory.m_Array[199] = {0xCAFEBABEu, -999};
        DialogRecordingOutput output(ISerializerStream::CONTENT_SavedGame);
        dialog->LoadSave(output, true);
        EXPECT_EQ(output.Names, (std::vector<std::string>{"LastTimeOfSpeech"}));
        EXPECT_TRUE(output.Types.empty());
        EXPECT_TRUE(output.UShortValues.empty());
        ASSERT_EQ(output.Raw.size(), 1u);
        ASSERT_EQ(output.Raw[0].size(), 0x644u);
        EXPECT_EQ(output.RawAddresses[0], &dialog->m_SpeechHistory);
        EXPECT_EQ(std::memcmp(output.Raw[0].data(), &dialog->m_SpeechHistory, 0x644), 0);
    }

    TEST_F(ZHM3DialogControlTest, LevelLoadAndSimpleRepackExchangeNoOwnPropertiesOrVars)
    {
        auto* dialog = MakeDialog();
        ASSERT_NE(dialog, nullptr);
        auto ownInfo = dialog->GetProperties();
        ownInfo.Super = nullptr;
        dialog->m_iNextLine = 41;
        dialog->m_fAdvanceDelay = 2.5f;
        dialog->m_lDialogFlags = 0xBEEF;
        for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SimpleRepack})
        {
            DialogRecordingOutput recording(content);
            RTP::SaveSerializable(dialog, &ownInfo, recording);
            dialog->PostSave(recording);
            EXPECT_TRUE(recording.Names.empty());
            EXPECT_TRUE(recording.Types.empty());
            DialogMemoryOutput memory;
            {
                ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_TagsAndDictionary, content, false);
                output.End();
            }
            DialogMemoryInput bytes(memory.Bytes);
            ZPackedInput input(&bytes);
            DialogEndInput end{input};
            RTP::LoadSerializable(dialog, &ownInfo, input);
            EXPECT_TRUE(dialog->PostLoad(input));
            EXPECT_EQ(dialog->m_iNextLine, 41);
            EXPECT_FLOAT_EQ(dialog->m_fAdvanceDelay, 2.5f);
            EXPECT_EQ(dialog->GetDialogFlags(), 0xBEEFu);
        }
    }

    TEST_F(ZHM3DialogControlTest, PackedSavedGameRoundTripsOwnPropertiesVarsAndInactiveHistoryTail)
    {
        auto* source = MakeDialog();
        auto* target = MakeDialog();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_FirstRoleSuffix = "_guard";
        source->m_SecondRoleSuffix = "_visitor";
        source->m_DialogBaseName = "test_dialog";
        source->m_iNextLine = -7;
        source->m_fAdvanceDelay = 1.25f;
        source->m_rDialogSound = 0x87654321u;
        source->m_lDialogFlags = 0xA5D3;
        source->m_vHMPositionBeforeDialog = ZVector3(1.0f, -3.5f, 7.25f);
        source->SetLastTimeOfSpeech(0xDEADBEEFu, -1024);
        source->SetLastTimeOfSpeech(0, 2048);
        source->m_SpeechHistory.m_Array[199] = {0xCAFEBABEu, -32768};
        target->m_lDialogFlags = 0;
        target->m_iNextLine = 123;
        target->m_FirstRoleSuffix = "stale";
        target->m_rEndNotifyTarget = 0x1234;
        WriteWord(*target, 0x54, 0xFACE0000u);
        WriteWord(*target, 0x6C, 0xC0DE4321u);
        const auto targetMessage = target->m_msgDialogPlaying;
        auto ownInfo = source->GetProperties();
        ownInfo.Super = nullptr;
        DialogMemoryOutput memory;
        {
            const auto type = static_cast<ISerializerStream::EType>(
                ISerializerStream::TYPE_TagsAndDictionary | ISerializerStream::TYPE_StringTable);
            ZPackedOutput output(memory, nullptr, type, ISerializerStream::CONTENT_SavedGame, false);
            RTP::SaveSerializable(source, &ownInfo, output);
            source->PostSave(output);
            source->LoadSave(output, true);
            output.End();
        }
        DialogMemoryInput bytes(memory.Bytes);
        ZPackedInput input(&bytes);
        DialogEndInput end{input};
        ASSERT_EQ(input.m_Content, ISerializerStream::CONTENT_SavedGame);
        RTP::LoadSerializable(target, &ownInfo, input);
        EXPECT_TRUE(target->PostLoad(input));
        target->LoadSave(input, false);
        EXPECT_EQ(target->m_pFirstActor, nullptr);
        EXPECT_EQ(target->m_pSecondActor, nullptr);
        EXPECT_EQ(target->m_pCurrentSpeaker, nullptr);
        EXPECT_STREQ(static_cast<const char*>(target->m_FirstRoleSuffix), "_guard");
        EXPECT_STREQ(static_cast<const char*>(target->m_SecondRoleSuffix), "_visitor");
        EXPECT_STREQ(static_cast<const char*>(target->m_DialogBaseName), "test_dialog");
        EXPECT_EQ(target->m_iNextLine, -7);
        EXPECT_FLOAT_EQ(target->m_fAdvanceDelay, 1.25f);
        EXPECT_EQ(target->m_rDialogSound, 0x87654321u);
        EXPECT_EQ(ReadWord(*target, 0x54), 0xFACEA5D3u);
        EXPECT_FLOAT_EQ(target->m_vHMPositionBeforeDialog.x, 1.0f);
        EXPECT_FLOAT_EQ(target->m_vHMPositionBeforeDialog.y, -3.5f);
        EXPECT_FLOAT_EQ(target->m_vHMPositionBeforeDialog.z, 7.25f);
        EXPECT_EQ(target->m_SpeechHistory.Count(), 2u);
        EXPECT_EQ(std::memcmp(&target->m_SpeechHistory, &source->m_SpeechHistory, 0x644), 0);
        EXPECT_EQ(target->GetLastTimeOfSpeech(0xDEADBEEFu), -1024);
        EXPECT_EQ(target->GetLastTimeOfSpeech(0), 2048);
        EXPECT_EQ(target->GetLastTimeOfSpeech(0xCAFEBABEu), 0);
        EXPECT_EQ(target->m_rEndNotifyTarget, 0x1234u);
        EXPECT_EQ(ReadWord(*target, 0x6C), 0xC0DE4321u);
        EXPECT_EQ(target->m_msgDialogPlaying, targetMessage);
    }
}
