#include <BloodMoney/Background/ZModifiableCloth.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZModifiableCloth;

    struct PackedBytes final : ZInputStreamBase
    {
        const std::vector<char>& Bytes;
        size_t Offset = 0;

        explicit PackedBytes(const std::vector<char>& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = std::min(size, static_cast<uint32_t>(Bytes.size() - Offset));
            if (count) std::memcpy(address, Bytes.data() + Offset, count);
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
    };

    struct PackedSink final : IOutputStream
    {
        std::vector<char> Bytes;

        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    template <typename T>
    void Append(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(T));
    }

    std::vector<char> Header(ISerializerStream::EType type, ISerializerStream::EContent content)
    {
        static constexpr char signature[] = "IOPacked v0.1";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        Append<uint8_t>(bytes, 0); // Little endian.
        Append<uint32_t>(bytes, type);
        Append<uint32_t>(bytes, content);
        return bytes;
    }

    // Independent PC own-body oracle: six String properties, including the
    // ZGEOM* at +0x20, followed by the Bool at +0x28. No production writer.
    std::vector<char> LevelWire(uint32_t accessoriesToken, bool frisked)
    {
        static constexpr char strings[] =
            "\0cloth target\0cloth required item\0cloth headwear\0cloth attached item"
            "\0cloth accessories\0cloth forbidden item\0cloth missing";
        auto bytes = Header(ISerializerStream::TYPE_LevelFile, ISerializerStream::CONTENT_LevelFile);
        Append<uint32_t>(bytes, 7); // Largest token; token 0 is empty.
        Append<uint32_t>(bytes, sizeof(strings));
        bytes.insert(bytes.end(), strings, strings + sizeof(strings));
        Append<uint32_t>(bytes, 0); // No object wrappers; read only the RTP body.
        for (uint32_t token : {1u, 2u, 3u, 4u, accessoriesToken, 6u})
        {
            Append<uint8_t>(bytes, ZPackedStream::TAG_String);
            Append<uint32_t>(bytes, token);
        }
        Append<uint8_t>(bytes, ZPackedStream::TAG_Bool);
        Append<uint8_t>(bytes, frisked ? 1 : 0);
        return bytes;
    }

    std::vector<char> SavedPointerWire(uint32_t ref)
    {
        auto bytes = Header(ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SavedGame);
        Append<uint32_t>(bytes, 0); // Object count.
        Append<uint8_t>(bytes, ZPackedStream::TAG_Int32); // Packed UInt32 tag.
        Append<uint32_t>(bytes, ref);
        Append<uint8_t>(bytes, ZPackedStream::TAG_EndOfStream);
        return bytes;
    }

    class ModifiableClothTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            Root = Make<ZROOM>("ROOT");
            ASSERT_NE(Root, nullptr);
            Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
            Root->m_NrAttachGeom = 0;
            EngineData().m_pRoot = Root;
            Cloth = Make<ZModifiableCloth>("cloth subject");
            ASSERT_NE(Cloth, nullptr);
            Accessories = Make<ZLIST>("cloth accessories");
            ASSERT_NE(Accessories, nullptr);
            const char* names[] = {"cloth target", "cloth required item", "cloth headwear",
                "cloth attached item", "cloth forbidden item"};
            for (size_t i = 0; i < 5; ++i)
            {
                References[i] = Make<ZSTDOBJ>(names[i]);
                ASSERT_NE(References[i], nullptr);
                ASSERT_NE(References[i]->GetRef(), 0u);
                ASSERT_EQ(EngineData().GetREFByName(names[i]), References[i]->GetRef());
            }
            ASSERT_NE(Accessories->GetRef(), 0u);
            ASSERT_EQ(EngineData().GetREFByName("cloth accessories"), Accessories->GetRef());
            ASSERT_EQ(ZGEOM::RefToPtr(Accessories->GetRef()), Accessories);
            Cloth->m_rCloth = Cloth->m_rRequiredItem = Cloth->m_rRequiredHeadwear = 0;
            Cloth->m_rRequiredAttachedItem = Cloth->m_rForbiddenItem = 0;
            Cloth->m_pRequiredAccessories = nullptr;
            Cloth->m_bClothGetFrisked = false;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            if (Root)
            {
                Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
                Root->m_NrAttachGeom = 0;
            }
            for (auto* geom : Children)
            {
                geom->BaseGeom()->SetParent(nullptr);
                geom->BaseGeom()->SetPrev(nullptr);
                geom->BaseGeom()->SetNext(nullptr);
            }
            for (auto* geom : Children) geom->Delete();
            if (Root) Root->Delete();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<T*>(base->GetGeom());
            if (!geom) return nullptr;
            if (Root)
            {
                base->SetParent(Root->BaseGeom());
                base->SetPrev(Root->m_pGroupLast);
                base->SetNext(nullptr);
                if (Root->m_pGroupLast) Root->m_pGroupLast->SetNext(base);
                else Root->m_pGroupFirst = base;
                Root->m_pGroupLast = base;
                ++Root->m_NrAttachGeom;
                Children.push_back(geom);
            }
            return geom;
        }

        void LoadOwnLevel(uint32_t accessoriesToken, bool frisked)
        {
            const auto wire = LevelWire(accessoriesToken, frisked);
            PackedBytes bytes(wire);
            ZPackedInput input(&bytes);
            // The base schema has its own wire. Do not mutate the real Super link.
            RTP::ZPropertyInfo own{ZModifiableCloth::Info.First, nullptr, nullptr};
            RTP::LoadSerializable(Cloth, &own, input);
            EXPECT_EQ(bytes.Offset, wire.size());
            input.End();
        }

        void ExpectReferences(bool frisked)
        {
            EXPECT_EQ(Cloth->m_rCloth, References[0]->GetRef());
            EXPECT_EQ(Cloth->m_rRequiredItem, References[1]->GetRef());
            EXPECT_EQ(Cloth->m_rRequiredHeadwear, References[2]->GetRef());
            EXPECT_EQ(Cloth->m_rRequiredAttachedItem, References[3]->GetRef());
            EXPECT_EQ(Cloth->m_rForbiddenItem, References[4]->GetRef());
            EXPECT_EQ(Cloth->m_bClothGetFrisked, frisked);
        }

        ZROOM* Root = nullptr;
        ZModifiableCloth* Cloth = nullptr;
        ZLIST* Accessories = nullptr;
        ZSTDOBJ* References[5]{};
        std::vector<ZGEOM*> Children;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    TEST_F(ModifiableClothTest, PcOwnSchemaKeepsSevenAnonymousFilterOneDataNodesAndSuper)
    {
        // PC Info 0x80A004, First 0x809FF0, Super ZSTDOBJ::Info 0x806A48.
        const auto& info = Cloth->GetProperties();
        EXPECT_EQ(&info, &ZModifiableCloth::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZSTDOBJ::Info);
        const void* tables[] = {&RTP::VirtualTables::Data_ZGEOMREF, &RTP::VirtualTables::Data_ZGEOMREF,
            &RTP::VirtualTables::Data_ZGEOMREF, &RTP::VirtualTables::Data_ZGEOMREF,
            &RTP::VirtualTables::Data_ZGEOM_ptr, &RTP::VirtualTables::Data_ZGEOMREF,
            &RTP::VirtualTables::Data_bool};
        auto* node = info.First;
        auto* owner = reinterpret_cast<uint8_t*>(Cloth);
        auto* serializable = reinterpret_cast<uint8_t*>(static_cast<ZSerializableBase*>(Cloth));
        for (size_t i = 0; i < 7; ++i)
        {
            SCOPED_TRACE(i);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
            auto* property = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[i]);
            EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(property->m_Offset), owner + 0x10 + 4 * i);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ModifiableClothTest, RealTaggedLevelOwnBodyResolvesAllNamesIncludingActualListPointer)
    {
        LoadOwnLevel(5, true);
        ExpectReferences(true);
        EXPECT_EQ(Cloth->m_pRequiredAccessories, Accessories);
        EXPECT_EQ(static_cast<ZGEOM*>(Cloth->m_pRequiredAccessories), ZGEOM::RefToPtr(Accessories->GetRef()));
    }

    TEST_F(ModifiableClothTest, EmptyAndMissingLevelNamesClearPreviousListAndKeepFollowingFieldsAligned)
    {
        ASSERT_EQ(EngineData().GetREFByName(""), 0u);
        ASSERT_EQ(EngineData().GetREFByName("cloth missing"), 0u);
        for (uint32_t token : {0u, 7u})
        {
            SCOPED_TRACE(token);
            Cloth->m_pRequiredAccessories = Accessories;
            Cloth->m_rForbiddenItem = 0;
            Cloth->m_bClothGetFrisked = true;
            LoadOwnLevel(token, false);
            EXPECT_EQ(Cloth->m_pRequiredAccessories, nullptr);
            ExpectReferences(false);
        }
    }

    TEST_F(ModifiableClothTest, SavedGamePointerCallbacksUseUnsignedRefAndRoundTripListAndNull)
    {
        auto* node = ZModifiableCloth::Info.First;
        for (size_t i = 0; i < 4; ++i)
        {
            ASSERT_NE(node, nullptr);
            node = node->m_Next;
        }
        ASSERT_NE(node, nullptr);
        auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*>*>(node);
        ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOM_ptr);
        // Own filter 1 excludes saved games; exercise this shared callback directly.
        for (ZLIST* source : {Accessories, static_cast<ZLIST*>(nullptr)})
        {
            const uint32_t ref = source ? source->GetRef() : 0;
            SCOPED_TRACE(ref);
            Cloth->m_rRequiredAttachedItem = 0xFEDCBA98u;
            Cloth->m_rForbiddenItem = 0x89ABCDEFu;
            Cloth->m_bClothGetFrisked = true;
            Cloth->m_pRequiredAccessories = source;
            const auto expected = SavedPointerWire(ref);
            PackedSink sink;
            {
                ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags,
                    ISerializerStream::CONTENT_SavedGame, false);
                property->m_VirtualTable->Save(property, output, *Cloth);
                output.End();
            }
            EXPECT_EQ(sink.Bytes, expected);
            EXPECT_EQ(Cloth->m_pRequiredAccessories, source);
            Cloth->m_pRequiredAccessories = source ? nullptr : Accessories;
            PackedBytes bytes(expected); // Independent UInt32 oracle, not the writer's result.
            ZPackedInput input(&bytes);
            property->m_VirtualTable->Load(property, input, *Cloth);
            EXPECT_EQ(Cloth->m_pRequiredAccessories, source);
            EXPECT_EQ(bytes.Offset, expected.size() - 1); // End-of-stream sentinel is untouched.
            EXPECT_EQ(Cloth->m_rRequiredAttachedItem, 0xFEDCBA98u);
            EXPECT_EQ(Cloth->m_rForbiddenItem, 0x89ABCDEFu);
            EXPECT_TRUE(Cloth->m_bClothGetFrisked);
            input.End();
        }
    }
}
