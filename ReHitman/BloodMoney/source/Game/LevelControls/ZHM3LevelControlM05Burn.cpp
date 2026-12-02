#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZCTRLIKLNKOBJ.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        void Emit(Glacier::REFTAB& refs, Glacier::ZGEOM* sender, const char* message)
        {
            Glacier::RefRun run;
            refs.RunInitNxtRef(&run);
            for (auto ref = refs.RunNxtRef(&run); run._RunPtr; ref = refs.RunNxtRef(&run))
                if (ref)
                {
                    ZASSERT(sender);
                    const auto id = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(message, 0, __FILE__, __LINE__);
                    sender->SendCommand(ref, id, nullptr);
                }
        }
    }
    uint32_t ZHM3LevelControlM05::GetWifeBurnBones(uint8_t index)
    {
        // VERIFIED WITH PC AT 0x6BE580
        switch (index)
        {
        case 1: return 19;
        case 2: return 24;
        case 3: return 10;
        case 4: return 9;
        case 5: return 2;
        case 6: return 17;
        case 7: return 22;
        case 8: return 3;
        case 9: return 7;
        default: return 14;
        }
    }
    void ZHM3LevelControlM05::SetEmitterPosDir(Glacier::ZREF actorRef, Glacier::ZREF emitterRef, uint32_t bone)
    {
        // PC 0x6BE450.
        if (!actorRef || !emitterRef) return;
        auto* actor = static_cast<Glacier::ZLNKOBJ*>(Glacier::ZGEOM::RefToPtr(actorRef));
        auto* emitter = Glacier::ZGEOM::RefToPtr(emitterRef);
        if (!actor || !emitter) return;
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::ZVector3 position{};
        actor->GetBoneMatPos(&matrix, &position, bone);
        Glacier::ZVector3 offset = bone == 7 ? Glacier::ZVector3(13, 0, 1) : Glacier::ZVector3{};
        Glacier::vmmul(offset, matrix);
        position += offset;
        actor->GetRootMatPos(matrix, position);
        Glacier::ZMat3x3 rotation;
        Glacier::mrotaxis(rotation, 90, matrix.data[3], matrix.data[4], matrix.data[5]);
        Glacier::mmmul(matrix, rotation);
        // The shipped PC code discards the computed orientation, not the position.
        Glacier::mreset(matrix);
        emitter->SetRootTM(matrix, position);
    }
    void ZHM3LevelControlM05::ResetGasolineAndBurnEmitters()
    {
        // PC 0x6BEB70 deliberately preserves the emission interval and burned flag.
        m_bSwapWifeModel = true;
        m_bBurnWife = false;
        m_fTimeEmitBurnWife = m_fTimeBurnWife = m_fTimeSmokeWife = 0;
        Emit(m_lBurnFireEmitters, m_pBaseGeom, "Deactivate");
        Emit(m_lBurnSmokeEmitters, m_pBaseGeom, "Deactivate");
    }
    void ZHM3LevelControlM05::BurnWife()
    {
        // PC 0x6BEC70.
        if (!m_rWitnessWife) return;
        auto* wife = static_cast<Glacier::ZCTRLIKLNKOBJ*>(Glacier::ZGEOM::RefToPtr(m_rWitnessWife));
        if (!wife) return;
        if (m_bBurnWife)
        {
            uint8_t index = 0;
            Glacier::RefRun run;
            m_lBurn.RunInitNxtRef(&run);
            for (auto ref = m_lBurn.RunNxtRef(&run); run._RunPtr; ref = m_lBurn.RunNxtRef(&run))
                if (ref) SetEmitterPosDir(m_rWitnessWife, ref, GetWifeBurnBones(index++));
        }
        const float time = static_cast<float>(Glacier::g_pSysInterface->FrameTime);
        if (m_bBurnWife && time > m_fTimeEmitBurnWife)
        {
            if (time < m_fTimeBurnWife) Emit(m_lBurnFireEmitters, m_pBaseGeom, "Activate");
            if (time < m_fTimeSmokeWife)
            {
                Emit(m_lBurnSmokeEmitters, m_pBaseGeom, "Activate");
                if (wife->IsDead()) m_fNewEmitTime += 0.050000001f;
            }
            m_fTimeEmitBurnWife = time + m_fNewEmitTime;
        }
    }
}
