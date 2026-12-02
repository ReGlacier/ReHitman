#include <BloodMoney/Engine/ZHM3CameraBullet.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <cmath>

namespace Hitman
{


    const Glacier::RTP::ZPropertyInfo& ZHM3CameraBullet::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC Info chain root 0x80F418, walk order: 0x80F418 (base ref) -> 0x80F404 ->
        // 0x80F3F0 -> 0x80F3DC -> 0x80F3C8 (end). Node names are null on PC, filter 2.
        // The base-class chain node is expressed through ZPropertyInfo::Super here.
        static Glacier::RTP::ZDataProperty<Glacier::ZSDOwner> ActivateTime{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = reinterpret_cast<Glacier::ZSDOwner*>(CLASS_PROPERTY(ZHM3CameraBullet, m_nActivateTime))};

        static Glacier::RTP::ZDataProperty<float> SavedTimeMultiplier{
            .m_Node = {.m_Next = ActivateTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraBullet, m_fSavedTimeMultiplier)};

        static Glacier::RTP::ZDataProperty<float[3]> LastTargetPos{
            .m_Node = {.m_Next = SavedTimeMultiplier, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraBullet, m_vLastTargetPos))};

        // PC exchange 0x6A13C0 is ISerializerStream::Exchange<char const*> (name-based ref).
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> TargetGeom{
            .m_Node = {.m_Next = LastTargetPos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3CameraBullet, m_rTargetGeom))};
    }

    STATIC_CLASS_VAR_IMPL(
        ZHM3CameraBullet,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x80F418,
        (Glacier::RTP::ZPropertyInfo {
            .First = cProperties::TargetGeom,
            .Super = &ZHM3CameraBase::Info,
            .Name = nullptr
        }));
#   pragma endregion

    ZHM3CameraBullet::ZHM3CameraBullet(ZHM3Camera* pMainCamera)
        : ZHM3CameraBase(pMainCamera)
        , m_nActivateTime(0)
    {
    }

    void ZHM3CameraBullet::Update()
    {
        // PC slot 5 = 0x4715C0 (empty stub).
    }

    void ZHM3CameraBullet::Activate()
    {
        // PC 0x5E4040: capture the followed target's current root point...
        if (Glacier::g_pGameData)
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (pGameData->m_Hitman3)
            {
                Glacier::Matrix3x3 mMat;
                Glacier::Vector3 vPos;
                pGameData->m_Hitman3->GetRootTM(mMat, vPos);
                m_vLastTargetPos = vPos;
            }
        }

        // ...save the current time speed, start the bullet-time ramp (0.005 over 0.1-0.9s)...
        m_fSavedTimeMultiplier = Glacier::g_pSysInterface->GetTimeMultiplier();
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZASSERT(pGameData->m_Hitman3 != nullptr);
        ZASSERT(pGameData->m_Hitman3->m_pTimeMultEffectControl != nullptr);
        pGameData->m_Hitman3->m_pTimeMultEffectControl->Activate(0.005f, 0.1f, 0.8f);

        // ...and stamp the frame time used as the wobble phase origin.
        m_nActivateTime = Glacier::g_pSysInterface->FrameTime.secs;
    }

    void ZHM3CameraBullet::Deactivate()
    {
        // PC 0x5E40C0: restore the speed captured in Activate, clear the ramp flag and
        // let the ramp object restore the speed it saved.
        Glacier::g_pSysInterface->Set_TimeMultiplier(m_fSavedTimeMultiplier);

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZASSERT(pGameData->m_Hitman3 != nullptr);
        ZASSERT(pGameData->m_Hitman3->m_pTimeMultEffectControl != nullptr);
        pGameData->m_Hitman3->m_pTimeMultEffectControl->Stop();
    }

    void ZHM3CameraBullet::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5E40F0.
        Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(m_rTargetGeom.GetRef());
        if (!pTarget)
            return;

        Glacier::Vector3 vTargetPos;
        pTarget->GetRootPoint(vTargetPos);

        const Glacier::Vector3 vDelta = vTargetPos - m_vLastTargetPos;
        m_vLastTargetPos = vTargetPos;

        Glacier::Matrix3x3 mLook;
        Glacier::createmat(mLook, vDelta, nullptr);

        // Wobble: sin(((17100 * deltaTicks) >> 10) / 1024) * 0.5 around the view axis.
        const long long nDeltaTicks =
            static_cast<long long>(Glacier::g_pSysInterface->FrameTime.secs) - m_nActivateTime;
        const float fAngle = static_cast<float>(static_cast<int>((17100LL * nDeltaTicks) >> 10)) * 0.0009765625f;
        const float aEuler[3] = { 0.0f, 0.0f, std::sin(fAngle) * 0.5f };

        // PC mrot (0x4371C0) rotates every stored axis of the matrix by the euler vector.
        Glacier::vrot(mLook.data + 6, aEuler);
        Glacier::vrot(mLook.data + 3, aEuler);
        Glacier::vrot(mLook.data, aEuler);

        vPos = vTargetPos;
        vPos.y += 3.0f;
        mMat = mLook;

        if (Glacier::vzero(vDelta) && m_pMainCamera)
            m_pMainCamera->PopCameraMode(eCameraMode_None);
    }
}
