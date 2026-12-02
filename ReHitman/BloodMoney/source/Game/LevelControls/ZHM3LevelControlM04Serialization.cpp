#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/PF4/ZDynamicObstacle.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        void ExchangeFlags(ZHM3LevelControlM04& level, Glacier::ISerializerStream& stream, bool loading)
        {
            // PC 0x6BD400 / 0x6BDA80: bitfields have individual bool tokens.
#define M04_FLAG(Owner, Field) { bool value = loading ? false : level.Owner.Field != 0; \
            stream.Exchange(#Field, value); if (loading) level.Owner.Field = value; }
            M04_FLAG(m_Vars, m_bMainTargetDead)
            M04_FLAG(m_Vars, m_bHMInDropWeightBox)
            M04_FLAG(m_Vars, m_bExitBoxShown)
            M04_FLAG(m_Vars, m_bHMInLocker)
            M04_FLAG(m_Vars, m_bOptTarget1Dead)
            M04_FLAG(m_Vars, m_bOptTarget2Dead)
            M04_FLAG(m_Vars, m_HMTalkedToAgent)
            M04_FLAG(m_Vars, m_bMoveBed)
            M04_FLAG(m_HMas, m_bHMasHitman)
            M04_FLAG(m_HMas, m_bHMasBodyguard)
            M04_FLAG(m_HMas, m_bHMasPatient)
            M04_FLAG(m_HMas, m_bHMasGuard)
            M04_FLAG(m_HMas, m_bHMasWarden)
            M04_FLAG(m_HMas, m_bHMasTherapist)
#undef M04_FLAG
            stream.Exchange("s_Music_M04_PickedGateLock", level.s_Music_M04_PickedGateLock);
            stream.Exchange("s_Music_M04_BrokeInGuardRoom", level.s_Music_M04_BrokeInGuardRoom);
            stream.Exchange("s_Music_M04_DruggedAgent", level.s_Music_M04_DruggedAgent);
            stream.Exchange("s_Music_M04_TargetsKilled", level.s_Music_M04_TargetsKilled);
        }
    }
    void ZHM3LevelControlM04::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        // PC 0x6BAED0 -> SSplineMover helper 0x523140, no filter at this layer.
        ZHM3LevelControl::LoadSave(stream, saving);
        stream.Exchange("t", m_sSplineMover.t);
        stream.Exchange("fDone", m_sSplineMover.fDone);
        stream.Exchange("fLen", m_sSplineMover.fLen);
        stream.Exchange("iCurve", m_sSplineMover.iCurv);
        m_sSplineMover.Curve.LoadSave(stream);
    }
    void ZHM3LevelControlM04::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        // PC 0x6BD400.
        ZHM3LevelControl::LoadObject(stream);
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
        ExchangeFlags(*this, stream, true);
        bool obstacle = false;
        stream.Exchange("DynamicObstacle", obstacle);
        if (!obstacle) return;
        float position[3], direction[3], size[3];
        stream.ExchangeArray("Pos", position, 3);
        stream.ExchangeArray("Dir", direction, 3);
        stream.ExchangeArray("Siz", size, 3);
        m_pObstacle = ZUniMemory::New<Glacier::PF4::ZDynamicObstacle>(size, 1);
        m_pObstacle->m_Dir.x = direction[0];
        m_pObstacle->m_Dir.y = direction[2];
        const Glacier::ZVector3 pos(position[0], position[1], position[2]);
        Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->AddObstacle(m_pObstacle, pos);
    }
    void ZHM3LevelControlM04::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        // PC 0x6BDA80.
        ZHM3LevelControl::SaveObject(stream);
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
        ExchangeFlags(*this, stream, false);
        bool obstacle = m_pObstacle != nullptr;
        stream.Exchange("DynamicObstacle", obstacle);
        if (!obstacle) return;
        auto* bed = Glacier::ZGEOM::RefToPtr(m_rHospitalBed);
        Glacier::ZVector3 position{}, size;
        bed->GetRootPoint(position);
        bed->GetSize(size);
        size.x += 30;
        size.z += 30;
        // Preserve the shipped PC's 12-byte read at +0x5C: the third float is
        // the first four bytes of ZLocation. Load likewise takes Dir[2], not [1].
        float direction[3];
        std::memcpy(direction, &m_pObstacle->m_Dir, sizeof(direction));
        stream.ExchangeArray("Pos", position.Get(), 3);
        stream.ExchangeArray("Dir", direction, 3);
        stream.ExchangeArray("Siz", size.Get(), 3);
    }
}
