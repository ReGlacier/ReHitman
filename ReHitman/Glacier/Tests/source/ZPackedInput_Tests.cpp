#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZSerializerVisitor.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/ZAction.h>
#include <BloodMoney/Game/CMapText.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

using namespace Glacier;

namespace
{
    struct MemoryPackedInputStream final : public ZInputStreamBase
    {
        std::vector<char> Bytes;
        size_t Offset{ 0 };

        explicit MemoryPackedInputStream(std::vector<char> bytes)
            : Bytes(std::move(bytes))
        {
            m_ChangeEndianness = false;
        }

        uint32_t ReadRaw(char* address, const uint32_t size) override
        {
            const uint32_t remaining = static_cast<uint32_t>(Bytes.size() - Offset);
            const uint32_t readSize = std::min(size, remaining);

            if (readSize != 0)
                std::memcpy(address, Bytes.data() + Offset, readSize);

            Offset += readSize;
            return readSize;
        }

        uint32_t ReadChangeEndianness(char* address, const uint32_t size, const uint32_t mask) override
        {
            uint32_t readSize = 0;
            while (readSize < size && Offset < Bytes.size())
            {
                address[readSize ^ mask] = Bytes[Offset++];
                ++readSize;
            }

            return readSize;
        }
    };

    template <typename T>
    void Append(std::vector<char>& bytes, const T& value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(T));
    }

    void AppendHeader(std::vector<char>& bytes,
                      ISerializerStream::EType type = ISerializerStream::TYPE_Tags,
                      ISerializerStream::EContent content = ISerializerStream::CONTENT_SimpleRepack,
                      bool bigEndian = false,
                      uint32_t objectCount = 0u)
    {
        static constexpr char kSignature[] = "IOPacked v0.1";
        bytes.insert(bytes.end(), std::begin(kSignature), std::end(kSignature));

        Append<uint8_t>(bytes, bigEndian ? 1u : 0u);

        uint32_t rawType = static_cast<uint32_t>(type);
        uint32_t rawContent = static_cast<uint32_t>(content);
        uint32_t rawObjectCount = objectCount;
        if (bigEndian)
        {
            rawType = _byteswap_ulong(rawType);
            rawContent = _byteswap_ulong(rawContent);
            rawObjectCount = _byteswap_ulong(rawObjectCount);
        }

        Append<uint32_t>(bytes, rawType);
        Append<uint32_t>(bytes, rawContent);
        Append<uint32_t>(bytes, rawObjectCount);
    }

    struct RecordingVisitor final : public ISerializerVisitor
    {
        ZToken Token{ ZToken::Void };
        uint32_t ReferenceValue{ 0 };
        int32_t Int32Value{ 0 };
        uint32_t BeginArrayCount{ 0 };
        uint32_t RawSize{ 0 };
        std::string StringValue;
        std::string RawData;
        bool SawInt32{ false };
        bool SawBeginArray{ false };
        bool SawReference{ false };
        bool SawSkip{ false };
        bool SawEndObject{ false };
        bool SawEnd{ false };

        void Data(const ZToken token, const char* data) override
        {
            Token = token;
            StringValue = data;
        }

        void Data(const ZToken token, int32_t* data) override
        {
            Token = token;
            Int32Value = *data;
            SawInt32 = true;
        }

        void Data(const ZToken token, void* data, const uint32_t size) override
        {
            Token = token;
            RawSize = size;
            RawData.assign(static_cast<const char*>(data), static_cast<const char*>(data) + size);
        }

        void BeginArray(const ZToken token, const uint32_t capacity) override
        {
            Token = token;
            BeginArrayCount = capacity;
            SawBeginArray = true;
        }

        void Reference(const ZToken token, uint32_t ref) override
        {
            Token = token;
            ReferenceValue = ref;
            SawReference = true;
        }

        void Skip() override
        {
            SawSkip = true;
        }

        void EndObject() override
        {
            SawEndObject = true;
        }

        void End() override
        {
            SawEnd = true;
        }
    };
}

class ActionPackedInputTest : public Tests::EngineFixture
{
protected:
    void SetUp() override
    {
        PreviousEvents = ZEventBuffer::m_Instance;
        EngineFixture::SetUp();
        Events = ZUniMemory::New<ZEventBuffer>(0x400);
    }
    void TearDown() override
    {
        ZUniMemory::Delete(Events);
        EngineFixture::TearDown();
        ZEventBuffer::m_Instance = PreviousEvents;
    }
private:
    ZEventBuffer* PreviousEvents = nullptr;
    ZEventBuffer* Events = nullptr;
};

TEST_F(ActionPackedInputTest, LoadsPcLevelActionNameAndVisibilityBeforeEnum)
{
    class ActionLocale final : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char* section, const char* key) override
        {
            EXPECT_STREQ(section, "");
            EXPECT_STREQ(key, "PickupKey");
            ++Lookups;
            return "Pick up ammo";
        }
        int Lookups = 0;
    } locale;
    struct RestoreLocale
    {
        ResourceCollection*& Slot;
        ResourceCollection* Previous;
        ~RestoreLocale() { Slot = Previous; }
    } restoreLocale{EngineData().m_pLocaleResources, EngineData().m_pLocaleResources};
    EngineData().m_pLocaleResources = &locale;

    // Hand-authored PC wire order, independent of ZAction::Info and its writer.
    for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
    {
        for (const bool visible : {false, true})
        {
            for (const uint32_t nameToken : {0u, 1u})
            {
                std::vector<char> bytes;
                static constexpr char signature[] = "IOPacked v0.1";
                bytes.insert(bytes.end(), std::begin(signature), std::end(signature));
                Append<uint8_t>(bytes, 0u);
                Append<uint32_t>(bytes, type);
                Append<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
                static constexpr char words[] = "\0PickupKey\0AT_PICKUP\0ActionMessage";
                Append<uint32_t>(bytes, 3u); // Largest string-table token.
                Append<uint32_t>(bytes, sizeof(words));
                bytes.insert(bytes.end(), std::begin(words), std::end(words));
                Append<uint32_t>(bytes, 0u); // Object count.
                const auto field = [&](ZPackedStream::ETag tag, const auto& value)
                {
                    if (type & ISerializerStream::TYPE_Tags)
                        Append<uint8_t>(bytes, static_cast<uint8_t>(tag));
                    Append(bytes, value);
                };
                field(ZPackedStream::TAG_String, nameToken);
                field(ZPackedStream::TAG_Bool, static_cast<uint8_t>(visible));
                field(ZPackedStream::TAG_Enum, 2u); // AT_PICKUP.
                field(ZPackedStream::TAG_String, 3u); // Message.
                field(ZPackedStream::TAG_String, 0u); // Receiver (empty REF name).
                field(ZPackedStream::TAG_Int32, -7);
                field(ZPackedStream::TAG_Int32, 125);
                field(ZPackedStream::TAG_Bool, uint8_t{0}); // Hitman receiver.
                field(ZPackedStream::TAG_String, 0u); // Hide message.
                field(ZPackedStream::TAG_String, 0u); // Show message.
                field(ZPackedStream::TAG_String, 0u); // Item/template REF name.

                MemoryPackedInputStream stream(std::move(bytes));
                ZPackedInput input(&stream);
                ZAction action;
                action.LoadObject(input);
                EXPECT_STREQ(action.m_szOriginalString.c_str(), nameToken ? "PickupKey" : "");
                EXPECT_STREQ(action.m_szActionName.c_str(), nameToken ? "Pick up ammo" : "");
                EXPECT_EQ(action.m_lActionControl, visible ? 0u : 1u);
                EXPECT_EQ(action.m_eType, AT_PICKUP);
                EXPECT_EQ(action.m_msgMessage, EngineData().RegisterZMsg("ActionMessage", 0, __FILE__, __LINE__));
                EXPECT_EQ(action.m_rReceiver, 0u);
                EXPECT_EQ(action.m_lPriority, -7);
                EXPECT_EQ(action.m_lRange, 125);
                EXPECT_FALSE(action.m_bHitmanReceiver);
                EXPECT_EQ(action.m_msgActionHide, 0u);
                EXPECT_EQ(action.m_msgActionShow, 0u);
                EXPECT_EQ(action.UserData, 0u);
                EXPECT_EQ(stream.Offset, stream.Bytes.size());
                input.End();
            }
        }
    }
    EXPECT_EQ(locale.Lookups, 4);
}

TEST_F(ActionPackedInputTest, LoadsPcPostFilterBoxFloatArrayBeforeNameAndPriority)
{
    for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
    {
        std::vector<char> bytes;
        static constexpr char signature[] = "IOPacked v0.1";
        bytes.insert(bytes.end(), std::begin(signature), std::end(signature));
        Append<uint8_t>(bytes, 0);
        Append<uint32_t>(bytes, type);
        Append<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
        static constexpr char words[] = "\0BoxPalette\0CAMERAEFFECT";
        Append<uint32_t>(bytes, 2);
        Append<uint32_t>(bytes, sizeof(words));
        bytes.insert(bytes.end(), std::begin(words), std::end(words));
        Append<uint32_t>(bytes, 0); // Object count.
        const auto field = [&](ZPackedStream::ETag tag, const auto& value)
        {
            if (type & ISerializerStream::TYPE_Tags)
                Append<uint8_t>(bytes, static_cast<uint8_t>(tag));
            Append(bytes, value);
        };
        // Independent PC wire order from 0x80D96C, not generated from Info.
        field(ZPackedStream::TAG_String, 0u);
        field(ZPackedStream::TAG_String, 0u);
        if (type & ISerializerStream::TYPE_Tags)
        {
            Append<uint8_t>(bytes, ZPackedStream::TAG_Array);
            Append<uint32_t>(bytes, 3);
        }
        for (float value : {1.25f, 2.5f, 3.75f})
            field(ZPackedStream::TAG_Float32, value);
        if (type & ISerializerStream::TYPE_Tags)
            Append<uint8_t>(bytes, ZPackedStream::TAG_EndArray);
        field(ZPackedStream::TAG_String, 1u);
        field(ZPackedStream::TAG_Enum,
            (type & ISerializerStream::TYPE_StringEnums) ? 2u : 3u);
        for (uint8_t value : {1, 0, 1, 0, 1, 0, 1, 0})
            field(ZPackedStream::TAG_Bool, value);
        field(ZPackedStream::TAG_Int32, -1);
        const auto endOfProperties = bytes.size();
        field(ZPackedStream::TAG_Int32, 0x12345678);

        MemoryPackedInputStream raw(std::move(bytes));
        ZPackedInput input(&raw);
        ZPostFilterBoxEvent event;
        auto info = event.GetProperties();
        info.Super = nullptr; // Only this event's own properties, no PostLoad.
        RTP::LoadSerializable(&event, &info, input);
        EXPECT_EQ(event.m_rPostFilter2, 0u);
        EXPECT_EQ(event.m_rReferenceObject2, 0u);
        EXPECT_FLOAT_EQ(event.m_BoxParameters[0], 1.25f);
        EXPECT_FLOAT_EQ(event.m_BoxParameters[1], 2.5f);
        EXPECT_FLOAT_EQ(event.m_BoxParameters[2], 3.75f);
        EXPECT_STREQ(event.m_rPostfilterName.c_str(), "BoxPalette");
        EXPECT_EQ(event.m_ePriority, CAMERAEFFECT);
        EXPECT_TRUE(event.m_bBuf1Enabled);
        EXPECT_FALSE(event.m_bBuf2Enabled);
        EXPECT_TRUE(event.m_bZEnabled);
        EXPECT_FALSE(event.m_bLastEnabled);
        EXPECT_TRUE(event.m_bFinishEnabled);
        EXPECT_FALSE(event.m_bOffsetEnabled);
        EXPECT_TRUE(event.m_bNoiseEnabled);
        EXPECT_FALSE(event.m_bBloomEnabled);
        EXPECT_EQ(event.m_lDefaultPalette, -1);
        EXPECT_EQ(raw.Offset, endOfProperties);
        int32_t sentinel = 0;
        input.Exchange(ZToken::Void, sentinel);
        EXPECT_EQ(sentinel, 0x12345678);
        EXPECT_EQ(raw.Offset, raw.Bytes.size());
        input.End();
    }
}

TEST_F(ActionPackedInputTest, VisiblePropertyOnlySetsHideBit)
{
    ZAction action;
    action.m_lActionControl = 6u;
    bool visible = false;
    action.GetVisible(visible);
    EXPECT_TRUE(visible);
    action.SetVisible(false);
    EXPECT_EQ(action.m_lActionControl, 7u);
    action.GetVisible(visible);
    EXPECT_FALSE(visible);
    action.SetVisible(true);
    EXPECT_EQ(action.m_lActionControl, 7u);
}

TEST_F(ActionPackedInputTest, LoadsPcMapTextBitfieldAndFollowingProperties)
{
    EXPECT_EQ(Hitman::CMapText::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(Hitman::CMapText::Info.Name, nullptr);
    const auto* node = Hitman::CMapText::Info.First;
    for (int i = 0; i < 7; ++i)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);

    for (const bool bigEndian : {false, true})
    {
        // LocaleId is a const string and therefore requires a PC string table.
        for (const uint32_t type : {9u, 13u, 12u, 8u})
        {
            for (const uint32_t animation : {0u, 33u}) // none, scale | small.
            {
                std::vector<char> bytes;
                static constexpr char signature[] = "IOPacked v0.1";
                bytes.insert(bytes.end(), std::begin(signature), std::end(signature));
                Append<uint8_t>(bytes, bigEndian ? 1u : 0u);
                const auto word = [&](uint32_t value)
                {
                    Append<uint32_t>(bytes, bigEndian ? _byteswap_ulong(value) : value);
                };
                word(type);
                word(ISerializerStream::CONTENT_LevelFile);
                if (type & ISerializerStream::TYPE_StringTable)
                {
                    static constexpr char names[] = "\0scale\0small\0MapCaption\0left_legend";
                    word(4u);
                    word(sizeof(names));
                    bytes.insert(bytes.end(), std::begin(names), std::end(names));
                }
                word(0u); // Object count.
                const auto tag = [&](ZPackedStream::ETag value)
                {
                    if (type & ISerializerStream::TYPE_Tags)
                        Append<uint8_t>(bytes, static_cast<uint8_t>(value));
                };
                const auto text = [&](const char* value, uint32_t token)
                {
                    if (type & ISerializerStream::TYPE_StringTable)
                        word(token);
                    else
                    {
                        const auto length = static_cast<uint32_t>(std::strlen(value));
                        word(length);
                        bytes.insert(bytes.end(), value, value + length);
                    }
                };

                // PC wire order, deliberately independent of the property table/writer.
                tag(ZPackedStream::TAG_Int32);
                word(0xA1B2C3D4u); // Color.
                tag(ZPackedStream::TAG_Bitfield);
                if (type & ISerializerStream::TYPE_StringEnums)
                {
                    word(animation ? 2u : 0u);
                    if (animation)
                    {
                        text("scale", 1u);
                        text("small", 2u);
                    }
                }
                else
                    word(animation);
                tag(ZPackedStream::TAG_String);
                text("MapCaption", 3u);
                tag(ZPackedStream::TAG_Bool);
                Append<uint8_t>(bytes, 1u); // Visible.
                tag(ZPackedStream::TAG_Bool);
                Append<uint8_t>(bytes, 0u); // Rotate.
                tag(ZPackedStream::TAG_Float32);
                word(0x42480000u); // Size: 50.0f percent.
                tag(ZPackedStream::TAG_Enum);
                if (type & ISerializerStream::TYPE_StringEnums)
                    text("left_legend", 4u);
                else
                    word(5u);

                MemoryPackedInputStream stream(std::move(bytes));
                ZPackedInput input(&stream);
                Hitman::CMapText mapText;
                mapText.LoadObject(input);
                EXPECT_EQ(mapText.m_TextInstance.iColor, 0xA1B2C3D4u);
                EXPECT_EQ(static_cast<uint32_t>(mapText.m_TextInstance.eAnimMode), animation);
                EXPECT_STREQ(mapText.m_TextInstance.szText, "MapCaption");
                EXPECT_TRUE(mapText.m_TextInstance.bVisible);
                EXPECT_FALSE(mapText.m_TextInstance.bRotate);
                EXPECT_FLOAT_EQ(mapText.m_TextInstance.fSize, 0.5f);
                EXPECT_EQ(mapText.m_TextInstance.iAlignment, 5);
                EXPECT_EQ(stream.Offset, stream.Bytes.size());
                input.End();
            }
        }
    }
}

TEST(ZPackedInput, BitfieldLeavesFollowingContainerAlignedInAllPcEncodings)
{
    ZEnumEntry entries[] = {
        {nullptr, 1, "eZone1"},
        {&entries[0], 128, "eZoneMegaForbidden"}};
    ZEnumInfo info{&entries[1], "ESecurityZone", 4};

    for (const bool bigEndian : {false, true})
    {
        // Numeric mask, inline names, and the two PC level string-table variants.
        for (const uint32_t type : {1u, 5u, 13u, 12u})
        {
            for (const bool empty : {false, true})
            {
                std::vector<char> bytes;
                static constexpr char signature[] = "IOPacked v0.1";
                bytes.insert(bytes.end(), std::begin(signature), std::end(signature));
                Append<uint8_t>(bytes, bigEndian ? 1u : 0u);
                const auto word = [&](uint32_t value)
                {
                    Append<uint32_t>(bytes, bigEndian ? _byteswap_ulong(value) : value);
                };
                word(type);
                word(ISerializerStream::CONTENT_LevelFile);
                if (type & ISerializerStream::TYPE_StringTable)
                {
                    static constexpr char names[] = "\0eZone1\0eZoneMegaForbidden";
                    word(2u);
                    word(sizeof(names));
                    bytes.insert(bytes.end(), std::begin(names), std::end(names));
                }
                word(0u); // Object count.
                if (type & ISerializerStream::TYPE_Tags)
                    Append<uint8_t>(bytes, ZPackedStream::TAG_Bitfield);
                if (!(type & ISerializerStream::TYPE_StringEnums))
                {
                    word(empty ? 0u : 0x80000081u);
                }
                else
                {
                    word(empty ? 0u : 2u);
                    if (!empty)
                    {
                        for (uint32_t i = 0; i < 2; ++i)
                        {
                            if (type & ISerializerStream::TYPE_StringTable)
                                word(i + 1);
                            else
                            {
                                const char* name = entries[i].m_Name;
                                const uint32_t length = static_cast<uint32_t>(std::strlen(name));
                                word(length);
                                bytes.insert(bytes.end(), name, name + length);
                            }
                        }
                    }
                }
                if (type & ISerializerStream::TYPE_Tags)
                    Append<uint8_t>(bytes, ZPackedStream::TAG_Container);
                word(0u); // The following allowed-item-container REFTAB.

                MemoryPackedInputStream stream(std::move(bytes));
                ZPackedInput input(&stream);
                ZBitfieldBase flags;
                flags.SetBitfield(0xFFFFFFFFu);
                input.ExchangeBitfield(ZToken::Void, flags, info);
                const uint32_t expected = empty ? 0u
                    : (type & ISerializerStream::TYPE_StringEnums) ? 0x81u : 0x80000081u;
                EXPECT_EQ(flags.GetBitfield(), expected);
                uint32_t count = 99u;
                input.ExchangeContainer(ZToken::Void, &count);
                EXPECT_EQ(count, 0u);
                EXPECT_EQ(stream.Offset, stream.Bytes.size());
                input.End();
            }
        }
    }
}

TEST(ZPackedInput, InitializesFromPackedHeader)
{
    std::vector<char> bytes;
    AppendHeader(bytes, ISerializerStream::TYPE_DataOnly);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    EXPECT_EQ(input.m_Input, &stream);
    EXPECT_EQ(input.m_DataStream, &stream);
    EXPECT_EQ(input.m_Type, ISerializerStream::TYPE_DataOnly);
    EXPECT_EQ(input.m_Content, ISerializerStream::CONTENT_SimpleRepack);
    EXPECT_FALSE(input.m_BigEndian);
    EXPECT_FALSE(stream.m_ChangeEndianness);

    input.End();
}

TEST(ZPackedInput, InitializesFromBigEndianPackedHeader)
{
    std::vector<char> bytes;
    AppendHeader(bytes, ISerializerStream::TYPE_DataOnly, ISerializerStream::CONTENT_SavedGame, true, 3u);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);
    const uint32_t processTableSize = input.m_ProcessTable.GetSize();
    input.End();

    EXPECT_EQ(input.m_Type, ISerializerStream::TYPE_DataOnly);
    EXPECT_EQ(input.m_Content, ISerializerStream::CONTENT_SavedGame);
    EXPECT_TRUE(input.m_BigEndian);
    EXPECT_TRUE(stream.m_ChangeEndianness);
    EXPECT_EQ(processTableSize, 3u);
}

TEST(ZPackedInput, RejectsCorruptPackedHeaderSignature)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    bytes[2] = 'X';

    MemoryPackedInputStream stream(std::move(bytes));

    EXPECT_THROW(ZPackedInput input(&stream), std::runtime_error);
}

TEST(ZPackedInput, HeaderAcceptsEverySerializerTypeFlagCombination)
{
    constexpr uint32_t kKnownTypeBits = ISerializerStream::TYPE_Tags |
                                        ISerializerStream::TYPE_Dictionary |
                                        ISerializerStream::TYPE_StringEnums |
                                        ISerializerStream::TYPE_StringTable;

    for (uint32_t type = 0; type <= kKnownTypeBits; ++type)
    {
        if ((type & (ISerializerStream::TYPE_Dictionary | ISerializerStream::TYPE_StringTable)) != 0)
            continue;

        std::vector<char> bytes;
        AppendHeader(bytes, static_cast<ISerializerStream::EType>(type));

        MemoryPackedInputStream stream(std::move(bytes));
        ZPackedInput input(&stream);

        EXPECT_EQ(static_cast<uint32_t>(input.m_Type), type);
        EXPECT_EQ(input.CheckType(ISerializerStream::TYPE_Tags), (type & ISerializerStream::TYPE_Tags) != 0);
        EXPECT_EQ(input.CheckType(ISerializerStream::TYPE_StringEnums), (type & ISerializerStream::TYPE_StringEnums) != 0);

        input.End();
    }
}

TEST(ZPackedInput, ReadsPayloadFromSeparateDataStreamWhenProvided)
{
    std::vector<char> headerBytes;
    AppendHeader(headerBytes);

    std::vector<char> dataBytes;
    Append<uint8_t>(dataBytes, static_cast<uint8_t>(ZPackedStream::TAG_Int32));
    Append<int32_t>(dataBytes, 314159);

    MemoryPackedInputStream headerStream(std::move(headerBytes));
    MemoryPackedInputStream dataStream(std::move(dataBytes));
    ZPackedInput input(&headerStream, &dataStream);

    int32_t value = 0;
    input.Exchange(ZToken::Void, value);

    EXPECT_EQ(input.m_Input, &headerStream);
    EXPECT_EQ(input.m_DataStream, &dataStream);
    EXPECT_EQ(value, 314159);
    EXPECT_EQ(headerStream.Offset, headerStream.Bytes.size());
    EXPECT_EQ(dataStream.Offset, dataStream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, ExchangeContainerReadsStoredCount)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Container));
    Append<uint32_t>(bytes, 12u);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    uint32_t count = 0;
    input.ExchangeContainer(ZToken::Void, &count);

    EXPECT_EQ(count, 12u);

    input.End();
}

TEST(ZPackedInput, ExchangeReadsPrimitiveBehindTag)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Int32));
    Append<int32_t>(bytes, -123456);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    int32_t value = 0;
    input.Exchange(ZToken::Void, value);

    EXPECT_EQ(value, -123456);

    input.End();
}

TEST(ZPackedInput, ReadsNumericEnumAsStoredInt32)
{
    std::vector<char> bytes;
    AppendHeader(bytes, ISerializerStream::TYPE_Tags);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Enum));
    Append<uint32_t>(bytes, 5u);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    ZEnumEntry bed{ nullptr, 5, "BED" };
    ZEnumInfo info{ &bed, "EFurnitureType", sizeof(uint8_t) };
    uint8_t value = 0;
    input.ExchangeEnum(ZToken::Void, &value, 1, info);

    EXPECT_EQ(value, 5u);
    EXPECT_EQ(stream.Offset, stream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, ResolvesStringTableEnumToken)
{
    std::vector<char> bytes;
    static constexpr char signature[] = "IOPacked v0.1";
    bytes.insert(bytes.end(), std::begin(signature), std::end(signature));
    Append<uint8_t>(bytes, 0u);
    Append<uint32_t>(bytes, ISerializerStream::TYPE_LevelFileRelease);
    Append<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
    Append<uint32_t>(bytes, 0u); // Largest string-table token.
    Append<uint32_t>(bytes, 4u);
    bytes.insert(bytes.end(), { 'B', 'E', 'D', '\0' });
    Append<uint32_t>(bytes, 0u); // Object count.
    Append<uint32_t>(bytes, 0u); // "BED" string-table token.

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    ZEnumEntry chair{ nullptr, 0, "CHAIR" };
    ZEnumEntry bed{ &chair, 5, "BED" };
    ZEnumInfo info{ &bed, "EFurnitureType", sizeof(uint32_t) };
    uint32_t value = 0;
    input.ExchangeEnum(ZToken::Void, &value, 1, info);

    EXPECT_EQ(value, 5u);
    EXPECT_EQ(stream.Offset, stream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, NamedTokenReadsUnnamedPrimitiveWithoutDictionary)
{
    std::vector<char> bytes;
    AppendHeader(bytes, ISerializerStream::TYPE_Tags);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Int32));
    Append<int32_t>(bytes, 2468);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    int32_t value = 0;
    input.Exchange(ZToken::Joker, value);

    EXPECT_EQ(value, 2468);
    EXPECT_EQ(stream.Offset, stream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, NamedTokenReadsUnnamedArrayWithoutDictionary)
{
    std::vector<char> bytes;
    AppendHeader(bytes, ISerializerStream::TYPE_Tags);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Array));
    Append<uint32_t>(bytes, 3u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_EndArray));

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    input.BeginArray(ZToken::Joker, 3u);
    input.EndArray();

    EXPECT_EQ(stream.Offset, stream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, VisitReadsReferenceAndControlEvents)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_NamedReference));
    Append<uint32_t>(bytes, 88u);
    Append<uint32_t>(bytes, 1234u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_SkipMark));
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_EndObject));

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);
    RecordingVisitor visitor;

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawReference);
    EXPECT_EQ(visitor.Token, ZToken(88));
    EXPECT_EQ(visitor.ReferenceValue, 1234u);

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawSkip);

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawEndObject);

    input.End();
}

TEST(ZPackedInput, VisitReadsInlineStringWithoutOverwritingStack)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_NamedString));
    Append<uint32_t>(bytes, 44u);
    Append<uint32_t>(bytes, 5u);
    bytes.insert(bytes.end(), { 'h', 'e', 'l', 'l', 'o' });

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);
    RecordingVisitor visitor;

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_EQ(visitor.Token, ZToken(44));
    EXPECT_EQ(visitor.StringValue, "hello");
    EXPECT_EQ(stream.Offset, stream.Bytes.size());

    input.End();
}

TEST(ZPackedInput, ExchangeRawReadsStoredSizeAndPayload)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_RawData));
    Append<uint32_t>(bytes, 4u);
    bytes.insert(bytes.end(), { 'd', 'a', 't', 'a' });

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    char output[4]{};
    input.ExchangeRaw(ZToken::Void, output, sizeof(output));

    EXPECT_EQ(std::memcmp(output, "data", sizeof(output)), 0);

    input.End();
}

TEST(ZPackedInput, ExchangeArrayReadsArrayTagsAndValues)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Array));
    Append<uint32_t>(bytes, 2u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Int32));
    Append<uint32_t>(bytes, 10u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Int32));
    Append<uint32_t>(bytes, 20u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_EndArray));

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);

    uint32_t values[2]{};
    input.ExchangeArray(ZToken::Void, values, 2);

    EXPECT_EQ(values[0], 10u);
    EXPECT_EQ(values[1], 20u);

    input.End();
}

TEST(ZPackedInput, VisitReadsNamedPrimitiveEvent)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_NamedInt32));
    Append<uint32_t>(bytes, 77u);
    Append<int32_t>(bytes, 9001);

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);
    RecordingVisitor visitor;

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawInt32);
    EXPECT_EQ(visitor.Token, ZToken(77));
    EXPECT_EQ(visitor.Int32Value, 9001);

    input.End();
}

TEST(ZPackedInput, VisitReadsArrayRawDataAndEndEvents)
{
    std::vector<char> bytes;
    AppendHeader(bytes);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_Array));
    Append<uint32_t>(bytes, 3u);
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_RawData));
    Append<uint32_t>(bytes, 3u);
    bytes.insert(bytes.end(), { 'r', 'a', 'w' });
    Append<uint8_t>(bytes, static_cast<uint8_t>(ZPackedStream::TAG_EndOfStream));

    MemoryPackedInputStream stream(std::move(bytes));
    ZPackedInput input(&stream);
    RecordingVisitor visitor;

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawBeginArray);
    EXPECT_EQ(visitor.BeginArrayCount, 3u);

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_EQ(visitor.RawSize, 3u);
    EXPECT_EQ(visitor.RawData, "raw");

    EXPECT_TRUE(input.Visit(&visitor));
    EXPECT_TRUE(visitor.SawEnd);

    input.End();
}
