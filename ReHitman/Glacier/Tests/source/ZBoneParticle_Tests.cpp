#include <Glacier/Geom/ZBoneParticle.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <type_traits>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZBoneParticle) == 0x20);
    static_assert(sizeof(ZBoneParticle::STrack) == 0x24);
    static_assert(std::is_abstract_v<ZBoneParticle>);
    static_assert(std::is_same_v<decltype(&ZBoneParticle::UpdateParticles),
        void (ZBoneParticle::*)(int32_t, ZBaseGeom*, uint32_t, uint32_t,
            const ZMat3x3&, const ZVector3&)>);

    struct ParticleProbe final : ZBoneParticle
    {
        ParticleProbe(const char* name, ZBaseGeom* base) : ZBoneParticle(name, base)
        {
            InitialRemainder = m_tUpdateRemainder.secs;
            m_lPrim = 73;
            m_lNumTracks = 3;
            m_ppTracks = TrackPointers;
            for (unsigned i = 0; i < 3; ++i)
                TrackPointers[i] = &Tracks[i];
        }

        void UpdateParticles(int32_t track, ZBaseGeom* owner, uint32_t reserved1,
            uint32_t reserved2, const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++Updates;
            LastTrack = track;
            LastOwner = owner;
            Reserved1 = reserved1;
            Reserved2 = reserved2;
            LastMatrix = &matrix;
            LastPosition = &position;
        }

        STrack Tracks[3]{};
        STrack* TrackPointers[3]{};
        int InitialRemainder = -1;
        unsigned Updates = 0;
        int32_t LastTrack = -1;
        ZBaseGeom* LastOwner = nullptr;
        uint32_t Reserved1 = 1, Reserved2 = 1;
        const ZMat3x3* LastMatrix = nullptr;
        const ZVector3* LastPosition = nullptr;
    };

    struct ParticleDraw final : ZDrawBuffer
    {
        int GetSizeX() const override { return 640; }
        int GetSizeY() const override { return 480; }
        float ViewAspectXY() const override { return 4.0f / 3.0f; }
        ZRenderEntry* DrawBonesArray(uint32_t, const SBonesArray*) override
        {
            ADD_FAILURE();
            return nullptr;
        }
        ZRenderEntry* DrawSpriteArray(uint32_t prim, const SSpriteArray* sprites,
            const float* matrix, const float* position, uint8_t priority, bool local, uint32_t drawMask) override
        {
            ++Draws;
            Prim = prim;
            Sprites = sprites;
            Matrix = matrix;
            Position = position;
            Priority = priority;
            Local = local;
            DrawMask = drawMask;
            return nullptr;
        }

        unsigned Draws = 0;
        uint32_t Prim = 0, DrawMask = 1;
        const SSpriteArray* Sprites = nullptr;
        ZMat3x3 Matrix;
        ZVector3 Position;
        uint8_t Priority = 0;
        bool Local = true;
    };

    class ZBoneParticleTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 4, 4096, 512, 4096);
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Particle = ZUniMemory::New<ParticleProbe>("bone-particle-test", Base);
            const ZREF owner = EngineData().m_pGeomBuffer->GeomPtrToRef(Base);
            Particle->Tracks[0].m_rOwner = owner;
            Particle->Tracks[0].m_lBoneId = 5;
            Particle->Tracks[1].m_rOwner = owner;
            Particle->Tracks[1].m_lBoneId = 9;
            Particle->Tracks[2].m_rOwner = 0;
            Particle->Tracks[2].m_lBoneId = 9;
        }

        void TearDown() override
        {
            Base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Particle);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            EngineFixture::TearDown();
        }

        ZBaseGeom* Base = nullptr;
        ParticleProbe* Particle = nullptr;
    };

    TEST_F(ZBoneParticleTest, InheritsStdObjIdentityAndInitializesOnlyRuntimeClock)
    {
        EXPECT_EQ(Particle->InitialRemainder, 0);
        EXPECT_EQ(&Particle->GetProperties(), &ZSTDOBJ::Info);
        EXPECT_EQ(Particle->GetObjectId(), ZSTDOBJ::m_Id);
        uint32_t id = 0xFFFFFFFFu, mask = 0xFFFFFFFFu;
        Particle->GetObjectIdAndMask(id, mask);
        EXPECT_EQ(id, ZSTDOBJ::m_Id);
        EXPECT_EQ(mask, ZSTDOBJ::m_Mask);
        EXPECT_EQ(Particle->GetOldClassInfo(), ZSTDOBJ::m_OldClassInfo);
    }

    TEST_F(ZBoneParticleTest, FindsFirstMatchingOwnerAndBoneInPointerTableOrder)
    {
        EXPECT_EQ(Particle->FindTrack(Base, 5), 0);
        EXPECT_EQ(Particle->FindTrack(Base, 9), 1);
        EXPECT_EQ(Particle->FindTrack(nullptr, 9), 2);
        EXPECT_EQ(Particle->FindTrack(nullptr, 5), -1);
        EXPECT_EQ(Particle->FindTrack(Base, 8), -1);
        Particle->m_ppTracks[0] = &Particle->Tracks[1];
        EXPECT_EQ(Particle->FindTrack(Base, 9), 0);
    }

    TEST_F(ZBoneParticleTest, EmptyTableDoesNotDereferenceTrackStorage)
    {
        Particle->m_lNumTracks = 0;
        Particle->m_ppTracks = nullptr;
        EXPECT_EQ(Particle->FindTrack(Base, 5), -1);
        EXPECT_FALSE(Particle->DrawBufferViewUpdate(nullptr, Base, 5));
    }

    TEST_F(ZBoneParticleTest, MatrixCallbackDispatchesEvenWhenTrackHasNoSprites)
    {
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 position(2.0f, 3.0f, 4.0f);
        ZGEOM* geom = Particle;
        geom->CorrectOwnerDrawMatrix(matrix, position, Base, 9);
        EXPECT_EQ(Particle->Updates, 1u);
        EXPECT_EQ(Particle->LastTrack, 1);
        EXPECT_EQ(Particle->LastOwner, Base);
        EXPECT_EQ(Particle->Reserved1, 0u);
        EXPECT_EQ(Particle->Reserved2, 0u);
        EXPECT_EQ(Particle->LastMatrix, &matrix);
        EXPECT_EQ(Particle->LastPosition, &position);
        EXPECT_EQ(position, ZVector3(2.0f, 3.0f, 4.0f));
        geom->CorrectOwnerDrawMatrix(matrix, position, Base, 8);
        EXPECT_EQ(Particle->Updates, 1u);
    }

    TEST_F(ZBoneParticleTest, MissingOrEmptyTrackDoesNotSubmitSprites)
    {
        EXPECT_FALSE(Particle->DrawBufferViewUpdate(nullptr, Base, 8));
        EXPECT_FALSE(Particle->DrawBufferViewUpdate(nullptr, Base, 9));
        EXPECT_EQ(Particle->Updates, 0u);
    }

    TEST_F(ZBoneParticleTest, DrawSubmitsExistingSpriteArrayWithIdentityWorldTransformAndReturnsFalse)
    {
        ParticleDraw draw;
        Particle->Tracks[1].m_Sprites.lNumSprites = 4;
        Particle->Tracks[1].m_Sprites.lDrawMask = 0x1234;
        ZGEOM* geom = Particle;
        EXPECT_FALSE(geom->DrawBufferViewUpdate(&draw, Base, 9));
        EXPECT_EQ(draw.Draws, 1u);
        EXPECT_EQ(draw.Prim, 73u);
        EXPECT_EQ(draw.Sprites, &Particle->Tracks[1].m_Sprites);
        EXPECT_EQ(draw.Sprites->lDrawMask, 0x1234u);
        ZMat3x3 identity;
        identity.Reset();
        EXPECT_EQ(draw.Matrix, identity);
        EXPECT_EQ(draw.Position, ZVector3(0.0f, 0.0f, 0.0f));
        EXPECT_EQ(draw.Priority, 8u);
        EXPECT_FALSE(draw.Local);
        EXPECT_EQ(draw.DrawMask, 0u);
        EXPECT_EQ(Particle->Updates, 0u);
    }
}
