#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/PF4/ZDynamicObstacle.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        // PC mrot 0x4371C0 / vrot 0x437080, Euler angles in radians.
        void Rotate(float* matrix, const float* angles)
        {
            for (int row = 6; row >= 0; row -= 3)
            {
                float* v = matrix + row;
                const double sx = std::sin(angles[0]), cx = std::cos(angles[0]);
                const float sy = std::sin(angles[1]), cy = std::cos(angles[1]);
                const double sz = std::sin(angles[2]), cz = std::cos(angles[2]);
                const double x = v[0];
                v[0] = static_cast<float>(cz * x - sz * v[1]);
                const double y = cz * v[1] + x * sz;
                v[1] = static_cast<float>(y * cx - sx * v[2]);
                const double z = cx * v[2] + y * sx;
                v[2] = static_cast<float>(z * cy - sy * v[0]);
                v[0] = static_cast<float>(z * sy + cy * v[0]);
            }
        }
    }
    void ZHM3LevelControlM04::FrameUpdate()
    {
        // PC 0x6BCC00.
        ZHM3LevelControl::FrameUpdate();
        if (m_Vars.m_bMainTargetDead && m_eAgentState == eARevived && !m_Vars.m_bExitBoxShown)
        {
            Glacier::ZGEOM::RefToPtr(m_rActionEscape)->SendCommand(2127, nullptr, nullptr);
            m_Vars.m_bExitBoxShown = true;
        }
        if (!m_iHitmanInMedWing && m_eAgentState == eAFakeDeath)
        {
            auto* warden = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rSpecWarden));
            auto* bed = Glacier::ZGEOM::RefToPtr(m_rHospitalBed);
            auto* cell = Glacier::ZGEOM::RefToPtr(m_rCellDoor);
            auto* elevator = Glacier::ZGEOM::RefToPtr(m_rElevDoor);
            auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position, size;
            bed->GetRootTM(matrix, position);
            bed->GetSize(size);
            size.x += 30;
            size.z += 30;
            m_pObstacle = ZUniMemory::New<Glacier::PF4::ZDynamicObstacle>(*reinterpret_cast<float (*)[3]>(size.Get()), 1);
            m_pObstacle->m_Dir.x = matrix.data[0];
            m_pObstacle->m_Dir.y = matrix.data[2];
            pathfinder->AddObstacle(m_pObstacle, position);
            static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rAgentSmith))->StartRemoveCIAAction(warden,
                reinterpret_cast<int>(bed), reinterpret_cast<int>(cell), reinterpret_cast<int>(elevator),
                reinterpret_cast<int>(m_pEvCamPos1), reinterpret_cast<int>(m_pEvCamPos2), reinterpret_cast<int>(m_pObstacle));
            m_eAgentState = eAInTheMorgue;
        }
        if (m_eGlobeLidState == eClosing || m_eGlobeLidState == eOpening)
        {
            float frame = 0;
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_GetMatPosFrameNr", 0, __FILE__, __LINE__);
            m_pGlobeLid->SendCommand(message, &frame, nullptr);
            if (frame < 0) m_eGlobeLidState = m_eGlobeLidState == eClosing ? eClosed : eOpened;
        }
        if (m_Vars.m_bMoveBed) MoveBed();
    }
    void ZHM3LevelControlM04::UpdateDynObstacle()
    {
        // PC 0x6BAE30: native calls AddObstacle(vector), not MoveObstacle.
        if (!m_pObstacle) return;
        auto* bed = Glacier::ZGEOM::RefToPtr(m_rHospitalBed);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position, size;
        bed->GetRootTM(matrix, position);
        bed->GetSize(size);
        size.x += 30;
        size.z += 30;
        m_pObstacle->m_Dir.x = matrix.data[0];
        m_pObstacle->m_Dir.y = matrix.data[2];
        Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->AddObstacle(m_pObstacle, position);
    }
    void ZHM3LevelControlM04::MoveBed()
    {
        // PC 0x6BBC60. GetPos/GetSpeed mutate the local point/vector before world conversion.
        auto* spline = static_cast<Glacier::ZEditorSpline*>(Glacier::ZGEOM::RefToPtr(m_rPathToMorgueSpline));
        auto* agent = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rAgentSmith));
        auto* warden = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rSpecWarden));
        auto* bed = Glacier::ZGEOM::RefToPtr(m_rHospitalBed);
        ZASSERT(spline && agent && warden && bed);
        spline->MoveForward(&m_sSplineMover, Glacier::g_pSysInterface->DeltaFrameTime * 100);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position, direction;
        if (m_sSplineMover.t == 1.0f && static_cast<uint32_t>(m_sSplineMover.iCurv) >= spline->GetNumPoints() - 1)
        {
            warden->GetRootTM(matrix, position);
            auto teleport = position;
            warden->m_pkBoid->TeleportPosition(teleport);
            Glacier::mreset(matrix.data);
            bed->SetRootTM(matrix, position);
            direction = Glacier::ZVector3(0, -1.5707964f, 0);
            Rotate(matrix.data, direction);
            position.x -= 10;
            position.z += 6;
            agent->SetActorRootTM(matrix.data, position);
            teleport = position;
            agent->m_pkBoid->TeleportPosition(teleport);
            agent->SendCommand(2211, nullptr, nullptr);
            warden->SendCommand(2211, nullptr, nullptr);
            warden->SetActorState(static_cast<Glacier::ZActor::ACTORSTATE>(1));
            warden->SetMovePoolWeigh(1);
            agent->SetMovePoolWeigh(1);
            warden->m_ExtraFlags.m_bUpdateElevatorState = true;
            agent->m_ExtraFlags.m_bUpdateElevatorState = true;
            UpdateDynObstacle();
            m_Vars.m_bMoveBed = false;
            return;
        }
        spline->GetPos(&m_sSplineMover, position);
        spline->GetSpeed(&m_sSplineMover, direction);
        spline->GetRootPoint(position);
        spline->GetRootVect(direction);
        Glacier::vneg(direction);
        Glacier::createmat(matrix.data, direction, nullptr);
        warden->SetActorRootTM(matrix.data, position);
        auto teleport = position;
        warden->m_pkBoid->TeleportPosition(teleport);
        direction.y = 0;
        Glacier::vnorm(direction);
        Glacier::vscalar(direction, -150);
        Glacier::vadd(position, direction);
        agent->SetActorRootTM(matrix.data, position);
        teleport = position;
        agent->m_pkBoid->TeleportPosition(teleport);
        const Glacier::ZVector3 rotation(0, -1.6580628f, 0);
        Rotate(matrix.data, rotation);
        bed->SetRootTM(matrix, position);
        UpdateDynObstacle();
    }
}
