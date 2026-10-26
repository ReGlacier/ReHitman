#include <Glacier/RTP/Base.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstring>
#include <vector>

using namespace Glacier;

namespace
{
    struct MemoryOutput final : IOutputStream
    {
        std::vector<char> Bytes;

        uint32_t Write(const void* data, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(data);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    struct MemoryInput final : ZInputStreamBase
    {
        const std::vector<char>& Bytes;
        size_t Offset = 0;

        explicit MemoryInput(const std::vector<char>& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }

        uint32_t ReadRaw(char* data, uint32_t size) override
        {
            if (size > Bytes.size() - Offset)
            {
                ADD_FAILURE() << "Packed REFTAB input overrun";
                return 0;
            }
            if (size)
                std::memcpy(data, Bytes.data() + Offset, size);
            Offset += size;
            return size;
        }

        uint32_t ReadChangeEndianness(char* data, uint32_t size, uint32_t mask) override
        {
            if (size > Bytes.size() - Offset)
            {
                ADD_FAILURE() << "Packed REFTAB input overrun";
                return 0;
            }
            for (uint32_t i = 0; i < size; ++i)
                data[i ^ mask] = Bytes[Offset++];
            return size;
        }
    };

    struct EndInput
    {
        ZPackedInput& Input;
        ~EndInput() { Input.End(); }
    };

    struct TableOwner : ZSerializableBase
    {
        explicit TableOwner(uint32_t words) : Table(2, words - 1) {}
        REFTAB Table;

        RTP::ZDataProperty<REFTAB> Property()
        {
            RTP::ZDataProperty<REFTAB> property{};
            property.m_VirtualTable = &RTP::VirtualTables::Data_REFTAB;
            property.m_Offset = reinterpret_cast<REFTAB*>(
                reinterpret_cast<char*>(&Table) - reinterpret_cast<char*>(static_cast<ZSerializableBase*>(this)));
            return property;
        }
    };

    template <typename T>
    void Append(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    }

    std::vector<char> Header(ISerializerStream::EType type, ISerializerStream::EContent content)
    {
        const char signature[] = "IOPacked v0.1";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        Append<uint8_t>(bytes, 0);
        Append<uint32_t>(bytes, type);
        Append<uint32_t>(bytes, content);
        if (type & ISerializerStream::TYPE_StringTable)
        {
            // Saved tables need no strings; the level case uses one empty REF name.
            Append<int32_t>(bytes, content == ISerializerStream::CONTENT_SavedGame ? -1 : 0);
            Append<uint32_t>(bytes, content == ISerializerStream::CONTENT_SavedGame ? 0 : 1);
            if (content != ISerializerStream::CONTENT_SavedGame)
                Append<char>(bytes, '\0');
        }
        Append<uint32_t>(bytes, 0); // No serialized objects.
        return bytes;
    }

    void Tag(std::vector<char>& bytes, ISerializerStream::EType type, ZPackedStream::ETag tag)
    {
        if (type & ISerializerStream::TYPE_Tags)
            Append<uint8_t>(bytes, static_cast<uint8_t>(tag));
    }

    constexpr uint32_t Entries[][3] = {
        {0xF1234567u, 0x89ABCDEFu, 0xFFFFFFFFu},
        {0u, 0x80000000u, 0x10203040u},
        {0x87654321u, 0x76543210u, 0xFEDCBA98u}
    };
    constexpr uint32_t Sentinel = 0xDEADBEEFu;

    void AppendTail(std::vector<char>& bytes, ISerializerStream::EType type)
    {
        Tag(bytes, type, ZPackedStream::TAG_Int32);
        Append<uint32_t>(bytes, Sentinel);
        Tag(bytes, type, ZPackedStream::TAG_EndOfStream);
    }
}

TEST(REFTABRtp, SavedValueWritesAndLoadsIndependentRawWireWithoutEngineFixture)
{
    const auto savedWithTags = static_cast<ISerializerStream::EType>(
        ISerializerStream::TYPE_SavedGame | ISerializerStream::TYPE_Tags);
    for (const auto type : {ISerializerStream::TYPE_Tags, ISerializerStream::TYPE_SavedGame, savedWithTags})
    for (uint32_t words : {1u, 3u})
    for (uint32_t count : {0u, 3u})
    {
        SCOPED_TRACE(testing::Message() << "type=" << type << " words=" << words << " count=" << count);
        // Independent PC value-table wire: count, then one raw block per entry.
        // No PoolSize/ItemSize fields and no UInt32 tags around individual words.
        auto expected = Header(type, ISerializerStream::CONTENT_SavedGame);
        Tag(expected, type, ZPackedStream::TAG_Container);
        Append<uint32_t>(expected, count);
        for (uint32_t i = 0; i < count; ++i)
        {
            Tag(expected, type, ZPackedStream::TAG_RawData);
            if (type & ISerializerStream::TYPE_Tags)
                Append<uint32_t>(expected, words * sizeof(uint32_t));
            for (uint32_t j = 0; j < words; ++j)
                Append<uint32_t>(expected, Entries[i][j]);
        }
        AppendTail(expected, type);

        TableOwner source(words);
        for (uint32_t i = 0; i < count; ++i)
            std::memcpy(source.Table.Add(Entries[i][0]) - 1, Entries[i], words * sizeof(uint32_t));
        auto sourceProperty = source.Property();
        MemoryOutput memory;
        {
            ZPackedOutput output(memory, nullptr, type, ISerializerStream::CONTENT_SavedGame, false);
            sourceProperty.m_VirtualTable->Save(&sourceProperty, output, source);
            uint32_t sentinel = Sentinel;
            output.Exchange(ZToken::Void, sentinel);
            output.End();
        }
        EXPECT_EQ(memory.Bytes, expected);
        EXPECT_EQ(source.Table.Count(), count);

        // Load authored bytes, not the writer's output, into a populated table.
        TableOwner target(words);
        target.Table.Add(0x11111111u);
        const auto poolSize = target.Table.PoolSize();
        auto targetProperty = target.Property();
        MemoryInput inputBytes(expected);
        ZPackedInput input(&inputBytes);
        EndInput end{input};
        targetProperty.m_VirtualTable->Load(&targetProperty, input, target);
        EXPECT_EQ(target.Table.Count(), count);
        EXPECT_EQ(target.Table.PoolSize(), poolSize);
        EXPECT_EQ(target.Table.Size(), words);
        RefRun run;
        target.Table.RunInitNxtRef(&run);
        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t* entry = target.Table.RunNxtRefPtr(&run);
            ASSERT_NE(entry, nullptr);
            for (uint32_t j = 0; j < words; ++j)
                EXPECT_EQ(entry[j], Entries[i][j]);
        }
        EXPECT_EQ(target.Table.RunNxtRefPtr(&run), nullptr);
        uint32_t sentinel = 0;
        input.Exchange(ZToken::Void, sentinel);
        EXPECT_EQ(sentinel, Sentinel);
        EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
        EXPECT_EQ(inputBytes.Offset, expected.size());
    }
}

using REFTABRtpLevel = Tests::EngineFixture;

TEST_F(REFTABRtpLevel, LevelValueStillLoadsStringNamesRatherThanRawEntries)
{
    for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
    {
        SCOPED_TRACE(type);
        auto bytes = Header(type, ISerializerStream::CONTENT_LevelFile);
        Tag(bytes, type, ZPackedStream::TAG_Container);
        Append<uint32_t>(bytes, 2);
        for (uint32_t i = 0; i < 2; ++i)
        {
            Tag(bytes, type, ZPackedStream::TAG_String);
            Append<uint32_t>(bytes, 0); // Empty name resolves to a null REF.
        }
        AppendTail(bytes, type);

        TableOwner target(1);
        target.Table.Add(0xF1234567u);
        auto property = target.Property();
        MemoryInput inputBytes(bytes);
        ZPackedInput input(&inputBytes);
        EndInput end{input};
        property.m_VirtualTable->Load(&property, input, target);
        ASSERT_EQ(target.Table.Count(), 2);
        RefRun run;
        target.Table.RunInitNxtRef(&run);
        for (uint32_t i = 0; i < 2; ++i)
        {
            const uint32_t* entry = target.Table.RunNxtRefPtr(&run);
            ASSERT_NE(entry, nullptr);
            EXPECT_EQ(*entry, 0u);
        }
        uint32_t sentinel = 0;
        input.Exchange(ZToken::Void, sentinel);
        EXPECT_EQ(sentinel, Sentinel);
        EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
        EXPECT_EQ(inputBytes.Offset, bytes.size());
    }
}
