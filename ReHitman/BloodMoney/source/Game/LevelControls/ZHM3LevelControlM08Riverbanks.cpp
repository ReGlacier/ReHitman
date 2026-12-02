#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM08.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        float RightCrankDegrees; // PC 0x9B470C, static zero-initialization.
        float LeftCrankDegrees = 143.0f; // PC 0x819190.
        int SteamActivationPhase; // PC 0x9B4708.
    }

    void ZHM3LevelControlM08::MoveRiverbanks()
    {
        // PC 0x6C1CC0. These phases are shared and are not reset by construction/Init.
        for (int i = 0; i < m_pRiverBanksList->m_pZList->Count(); ++i)
        {
            Glacier::ZVector3 position{};
            if (auto* geom = Glacier::ZGEOM::RefToPtr(m_pRiverBanksList->m_pZList->GetRefNr(i)))
            {
                geom->GetRootPoint(position);
                const double z = position.z - Glacier::g_pSysInterface->DeltaFrameTime * 350.0;
                position.z = static_cast<float>(z);
                if (z <= -180000.0) position.z = 180000.0f;
                geom->SetWorldPosition(position);
            }
        }
        const double rightDegrees = Glacier::g_pSysInterface->DeltaFrameTime * 70.0 + RightCrankDegrees;
        RightCrankDegrees = static_cast<float>(rightDegrees);
        const double rightRadians = rightDegrees * 0.017453292f;
        const float rightCosine = static_cast<float>(std::cos(rightRadians) * 240.0);
        const float rightSine = static_cast<float>(std::sin(rightRadians) * 240.0);
        const double rightSquare = static_cast<double>(rightCosine) * rightCosine;
        const float rightLongRod = static_cast<float>(std::sqrt(1876900.0 - rightSquare));
        const double rightShortRod = std::sqrt(57600.0 - rightSquare);
        const float rightPiston = static_cast<float>(rightSine <= 0.0f
            ? rightLongRod - rightShortRod : rightShortRod + rightLongRod);

        Glacier::RefRun run;
        m_pRightSidePropellarObject.RunInitNxtRef(&run);
        for (auto reference = m_pRightSidePropellarObject.RunNxtRef(&run); run;
             reference = m_pRightSidePropellarObject.RunNxtRef(&run))
        {
            if (auto* geom = Glacier::ZGEOM::RefToPtr(reference))
            {
                Glacier::ZMat3x3 matrix, rotation;
                Glacier::ZVector3 position;
                geom->GetRootTM(matrix, position);
                Glacier::mreset(matrix.data);
                Glacier::mrotaxis(rotation.data, RightCrankDegrees, -1.0f, 0.0f, 0.0f);
                Glacier::mmmul(matrix.data, rotation.data);
                geom->SetRootTM(matrix, position);
            }
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rRightSidePlejelstang))
        {
            Glacier::ZMat3x3 matrix, rotation;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.x = 500.0f;
            position.y = rightCosine - 715.75f;
            position.z = rightSine - 3550.0f;
            Glacier::mreset(matrix.data);
            const float angle = static_cast<float>(-std::atan2(rightCosine, rightLongRod) * 57.295776f);
            Glacier::mrotaxis(rotation.data, angle, 1.0f, 0.0f, 0.0f);
            Glacier::mmmul(matrix.data, rotation.data);
            geom->SetRootTM(matrix, position);
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rRightSidePiston))
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.z = rightPiston - 3570.0f;
            position.x = 500.0f;
            position.y = -700.0f;
            geom->SetRootTM(matrix, position);
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rRightSideValveStick))
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.x = 646.0f;
            position.y = -670.0f;
            double opening = std::sin((RightCrankDegrees + 90.0) * 0.017453292f) - 0.8f;
            if (opening < 0.0) opening = 0.0;
            position.z = static_cast<float>(opening * 150.0 - 2340.0);
            geom->SetRootTM(matrix, position);
        }

        double leftDegrees = Glacier::g_pSysInterface->DeltaFrameTime * static_cast<double>(71.199997f) + LeftCrankDegrees;
        LeftCrankDegrees = static_cast<float>(leftDegrees);
        const float leftCosine = static_cast<float>(std::cos(0.017453292f * leftDegrees) * 240.0);
        const float leftSine = static_cast<float>(std::sin(0.017453292f * leftDegrees) * 240.0);
        const double leftSquare = static_cast<double>(leftCosine) * leftCosine;
        const float leftLongRod = static_cast<float>(std::sqrt(1876900.0 - leftSquare));
        const double leftShortRod = std::sqrt(57600.0 - leftSquare);
        const float leftPiston = static_cast<float>(leftSine <= 0.0f
            ? leftLongRod - leftShortRod : leftShortRod + leftLongRod);
        if (leftDegrees > 360.0)
        {
            leftDegrees -= 360.0;
            SteamActivationPhase = 0;
            LeftCrankDegrees = static_cast<float>(leftDegrees);
        }
        if (SteamActivationPhase != 0)
        {
            if (SteamActivationPhase == 1 && leftDegrees > 220.0)
            {
                ZASSERT(m_pBaseGeom);
                const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                    "Activate", 0, __FILE__, __LINE__);
                m_pBaseGeom->SendCommand(m_rLeftPartitlesystem1, message, nullptr);
                ++SteamActivationPhase;
            }
        }
        else if (leftDegrees > 100.0)
        {
            ZASSERT(m_pBaseGeom);
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "Activate", 0, __FILE__, __LINE__);
            m_pBaseGeom->SendCommandRecursive(m_rLeftPartitlesystem1, message, nullptr);
            ++SteamActivationPhase;
        }
        m_pLeftSidePropellarObjects.RunInitNxtRef(&run);
        for (auto reference = m_pLeftSidePropellarObjects.RunNxtRef(&run); run;
             reference = m_pLeftSidePropellarObjects.RunNxtRef(&run))
        {
            if (auto* geom = Glacier::ZGEOM::RefToPtr(reference))
            {
                Glacier::ZMat3x3 matrix, rotation;
                Glacier::ZVector3 position;
                geom->GetRootTM(matrix, position);
                Glacier::mreset(matrix.data);
                Glacier::mrotaxis(rotation.data, LeftCrankDegrees, -1.0f, 0.0f, 0.0f);
                Glacier::mmmul(matrix.data, rotation.data);
                geom->SetRootTM(matrix, position);
            }
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rLeftSidePlejelstang))
        {
            Glacier::ZMat3x3 matrix, rotation;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.x = -500.0f;
            position.z = leftSine - 3550.0f;
            position.y = leftCosine - 715.75f;
            Glacier::mreset(matrix.data);
            const float angle = static_cast<float>(-std::atan2(leftCosine, leftLongRod) * 57.295776f);
            Glacier::mrotaxis(rotation.data, angle, 1.0f, 0.0f, 0.0f);
            Glacier::mmmul(matrix.data, rotation.data);
            geom->SetRootTM(matrix, position);
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rLeftSidePiston))
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.z = leftPiston - 3570.0f;
            position.x = -500.0f;
            position.y = -700.0f;
            geom->SetRootTM(matrix, position);
        }
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rLeftSideValveStick))
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            geom->GetRootTM(matrix, position);
            position.x = -646.0f;
            position.y = -670.0f;
            double opening = std::sin((LeftCrankDegrees + 90.0) * 0.017453292f) - 0.8f;
            if (opening < 0.0) opening = 0.0;
            position.z = static_cast<float>(opening * 150.0 - 2340.0);
            geom->SetRootTM(matrix, position);
        }
    }
}
