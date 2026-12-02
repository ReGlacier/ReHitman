#include <BloodMoney/Game/Doors/ZOpeningBase.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    namespace
    {
        float s_ReferenceNormals[3][3] = {
            {1.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f}};
    }

    ZOpeningBase::ZOpeningBase()
        : m_ExitIndex(IllegalExitIndex)
        , m_bNotifyGate(false)
        , m_nReferenceAxis(0xFF)
        , m_vRootNormal{}
    {
    }

    void ZOpeningBase::Init()
    {
        FindReferenceNormal();
    }

    void ZOpeningBase::Init2()
    {
        FindGates();
    }

    void ZOpeningBase::FindReferenceNormal()
    {
        if (m_nReferenceAxis == 0xFF)
        {
            Glacier::ZVector3 size;
            GetBaseGeom().GetSize(size);
            m_nReferenceAxis = 0;
            if (size.y < size.x)
                m_nReferenceAxis = 1;
            if (size.z < size.Get()[m_nReferenceAxis])
                m_nReferenceAxis = 2;
        }
        FindRootNormal();
    }

    void ZOpeningBase::FindRootNormal()
    {
        m_vRootNormal = Glacier::ZVector3 {};
        m_vRootNormal.Get()[m_nReferenceAxis] = 1.0f;
        GetBaseGeom().GetRootVect(m_vRootNormal);
        Glacier::vnorm(m_vRootNormal);
    }

    void ZOpeningBase::FindGates()
    {
        m_ExitIndex = IllegalExitIndex;
        Glacier::g_pSysInterface->m_pEngineData->UnlockMinMax();
        (void)GetBaseGeom();
        Glacier::g_pSysInterface->m_pEngineData->LockMinMax();
        Glacier::ZMat3x3 mat;
        Glacier::mreset(mat);
        Glacier::ZVector3 size;
        Glacier::ZVector3 center;
        GetBaseGeom().GetSize(size);
        GetBaseGeom().GetCen(center);
        size.Get()[m_nReferenceAxis] += 10.0f;
        GetBaseGeom().GetRootMatPos(mat, center);
        auto* room = GetBaseGeom().BaseGeom()->GetOwnerRoom();
        ZASSERT(room);
        uint16_t indices[16];
        const auto count = room->GetExitsIndicesInsideBox(indices, 16, mat, center, size);
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto& exit = room->m_pExits[indices[i]];
            if ((exit.m_lControl & 2u) && !exit.m_lType && m_ExitIndex == IllegalExitIndex)
                m_ExitIndex = indices[i];
        }
    }

    float* ZOpeningBase::GetRefNormal()
    {
        return s_ReferenceNormals[m_nReferenceAxis];
    }

    void ZOpeningBase::AdjustOpenness(float openness, float attenuation)
    {
        if (openness < 0.0f)
            openness = -openness;
        auto* sound = static_cast<Glacier::ZSoundDllBase*>(Glacier::g_pSysInterface->m_pSoundDll);
        if (sound)
        {
            auto* room = GetBaseGeom().BaseGeom()->GetOwnerRoom();
            if (attenuation < 1.0f)
                openness = openness * attenuation + 1.0f - attenuation;
            if (m_ExitIndex != IllegalExitIndex)
                sound->AdjustExit(room, m_ExitIndex, openness);
        }
    }
}
