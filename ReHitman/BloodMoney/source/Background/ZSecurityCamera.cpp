#include <BloodMoney/Background/ZSecurityCamera.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>

#include <cstring>

namespace Hitman
{
    namespace SecurityCameraProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;
        static ZEnumEntry States[] = {
            {nullptr, ZSecurityCamera::CS_OFFLINE, "CS_OFFLINE"},
            {&States[0], ZSecurityCamera::CS_TURNING, "CS_TURNING"},
            {&States[1], ZSecurityCamera::CS_WAIT, "CS_WAIT"}};
        static ZEnumInfo StateInfo{&States[2], "eCameraState", 4};

        // PC 0x813C64..0x813E08: names are stripped, offsets are cBase-relative.
#define CAMERA_PROPERTY(Type, Name, Next, Table, Member, Filter) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZSecurityCamera, Member))}
        CAMERA_PROPERTY(float, LastPipTime, nullptr, Data_float, m_ttLastPictureInPictureActivateTime, 2);
        CAMERA_PROPERTY(uint32_t, StoreBody, LastPipTime, Data_uint, m_iStoreBody, 2);
        CAMERA_PROPERTY(uint32_t, MaxBody, StoreBody, Data_uint, m_iMaxBody, 2);
        CAMERA_PROPERTY(float, Direction, MaxBody, Data_float, m_fCamDir, 1);
        CAMERA_PROPERTY(float, WaitStart, Direction, Data_float, m_fWaitStartTime, 2);
        CAMERA_PROPERTY(float, Angle, WaitStart, Data_float, m_fCamAngle, 2);
        static ZEnumProperty State{
            .m_Node = {.m_Next = Angle, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZSecurityCamera, m_eSoundState), .m_Info = &StateInfo};
        CAMERA_PROPERTY(ZGEOMREF, SoundPip, State, Data_ZGEOMREF, m_rSoundPIP, 1);
        CAMERA_PROPERTY(ZGEOMREF, Sound, SoundPip, Data_ZGEOMREF, m_rSound, 1);
        CAMERA_PROPERTY(ZGEOMREF, FuseBox, Sound, Data_ZGEOMREF, m_rFuseBox, 1);
        CAMERA_PROPERTY(ZGEOMREF, LightObject, FuseBox, Data_ZGEOMREF, m_rLightObject, 1);
        CAMERA_PROPERTY(ZGEOMREF, HeadObject, LightObject, Data_ZGEOMREF, m_rHeadObject, 1);
        CAMERA_PROPERTY(int, RadioChannel, HeadObject, Data_int, m_iRadioChannel, 1);
        CAMERA_PROPERTY(float, HeadingAngle, RadioChannel, Data_float, m_fHeadingAngle, 1);
        CAMERA_PROPERTY(float, TiltAngle, HeadingAngle, Data_float, m_fTiltAngle, 1);
        CAMERA_PROPERTY(float, Fov, TiltAngle, Data_float, m_fFOV, 1);
        CAMERA_PROPERTY(float, Range, Fov, Data_float, m_fRange, 1);
        CAMERA_PROPERTY(float, StartDelay, Range, Data_float, m_fStartDelay, 1);
        CAMERA_PROPERTY(float, WaitTime, StartDelay, Data_float, m_fWaitTime, 1);
        CAMERA_PROPERTY(float, TurnTime, WaitTime, Data_float, m_fTurnTime, 1);
        CAMERA_PROPERTY(float, TurnRange, TurnTime, Data_float, m_fTurnRange, 1);
#undef CAMERA_PROPERTY
    }

    namespace
    {
        ZHM3GameData& CameraGame() { return *static_cast<ZHM3GameData*>(Glacier::g_pGameData); }

        void NormalizeCameraMatrix(Glacier::ZMat3x3& matrix)
        {
            Glacier::vnorm(matrix.data + 6);
            Glacier::vnorm(matrix.data + 3);
            Glacier::vnorm(matrix.data);
        }
    }

    // PC 0x5BBCF0 (inlined constructor); unlike PS2, PC has no REFTAB member.
    ZSecurityCamera::ZSecurityCamera()
        : m_rSecurityControl(0), m_iMaxBody(0), m_iStoreBody(0),
          m_ttLastPictureInPictureActivateTime(-120.0f)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZSecurityCamera::GetProperties() const { return Info; }
    Glacier::ZREF ZSecurityCamera::GetFuseBox() { return m_rFuseBox; }
    int ZSecurityCamera::GetRadioChannel() const { return m_iRadioChannel; }
    void ZSecurityCamera::GetFootPoint(Glacier::ZVector3& point) const { point = m_vFootPoint; }

    // PC 0x5BBA80.
    void ZSecurityCamera::Init()
    {
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_msgActivate = engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgDeactivate = engine->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
        m_msgProjectileHit = engine->RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__);
        m_msgObjectVisible = engine->RegisterZMsg("ObjectVisible", 0, __FILE__, __LINE__);
        m_msgObjectNotVisible = engine->RegisterZMsg("ObjectNotVisible", 0, __FILE__, __LINE__);
        m_msgObjectVisibleUpdate = engine->RegisterZMsg("ObjectVisibleUpdate", 0, __FILE__, __LINE__);
    }

    // PC 0x5BC200.
    void ZSecurityCamera::Init2()
    {
        SetFootPoint();
        if (auto* visibility = Glacier::ZCheckVisible::m_pCheckVisible)
        {
            visibility->AddSeer(m_pHeadGeom, 0xFFFF);
            visibility->SetFOV(m_pHeadGeom, m_fFOV);
            visibility->SetVerticalFOV(m_pHeadGeom, m_fFOV);
            visibility->SetVisionRange(m_pHeadGeom, m_fRange * 100.0f);
        }
        m_eLastSoundState = m_eSoundState;
        CheckSoundState();
        m_eSoundState = CS_TURNING;
    }

    // PC 0x5BC290. Saved state must survive this step (PS2 instead forces TURNING).
    bool ZSecurityCamera::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        m_eLastSoundState = m_eSoundState;
        m_pHeadGeom = Glacier::ZGEOM::RefToPtr(m_rHeadObject);
        m_pLightGeom = Glacier::ZGEOM::RefToPtr(m_rLightObject);
        ZASSERT(m_pHeadGeom);
        m_vHeadPosition = {};
        m_pHeadGeom->GetRootPoint(m_vHeadPosition);
        m_pHeadGeom->GetMatrix(m_mHead.data);
        m_fCamDir = m_fCamDir > 0.0f ? 1.0f : -1.0f;
        Glacier::ZMat3x3 tilt;
        Glacier::mrotaxis(tilt.data, m_fTiltAngle, m_mHead.data[6], m_mHead.data[7], m_mHead.data[8]);
        Glacier::mmmul(m_mHead.data, tilt.data);
        NormalizeCameraMatrix(m_mHead);
        m_fCamAngle = 0.0f;
        if (m_eSoundState == CS_OFFLINE && m_pLightGeom)
            m_pLightGeom->MakeInactive();
        return result;
    }

    void ZSecurityCamera::SBodyInfo::LoadSave(Glacier::ISerializerStream& stream)
    {
        stream.Exchange("pBody", pBody);
        stream.ExchangeArray("oldPos", oldPos, 3);
        stream.Exchange("bNude", bNude);
    }

    // PC 0x5BCAA0, with the shared PC 0x63F3B0 body-record serializer.
    void ZSecurityCamera::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        for (uint32_t i = 0; i < m_iMaxBody; ++i)
            m_BodyArray[i].LoadSave(stream);
    }

    void ZSecurityCamera::CopyData(const Glacier::ZEventBase* source)
    {
        // Both PC 0x5C91C0 and PS2 0x4B1958 copy only the primary vptr.
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    // PC 0x5BBE90: failed ground queries leave the previous foot point untouched.
    void ZSecurityCamera::SetFootPoint()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetGeom()->GetRootTM(matrix, position);
        Glacier::COLI collision;
        Glacier::vaddscalar(collision.lp, position, matrix.data, -300.0f);
        collision.ln = {0.0f, -1000.0f, 0.0f};
        if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, Glacier::GT_StdObjs, 51, -1, true, true))
            m_vFootPoint = collision.cp;
    }

    void ZSecurityCamera::CheckSoundState()
    {
        auto* pip = CameraGame().m_pEventCamera;
        if (pip && !pip->IsEventCameraActive())
        {
            auto* sound = Glacier::ZGEOM::RefToPtr(m_rSoundPIP);
            if (sound && sound->Active())
                GetGeom()->SendCommand(m_rSoundPIP, m_msgDeactivate, nullptr);
        }
    }

    void ZSecurityCamera::SendSoundMessage()
    {
        if (m_eLastSoundState != m_eSoundState)
        {
            m_eLastSoundState = m_eSoundState;
            GetGeom()->SendCommand(m_rSound, m_eSoundState == CS_TURNING ? m_msgActivate : m_msgDeactivate, nullptr);
        }
    }

    // PC 0x5BC400.
    void ZSecurityCamera::FrameUpdate()
    {
        auto* gui = CameraGame().m_Gui;
        const float delta = Glacier::g_pSysInterface->DeltaFrameTime;
        if (m_eSoundState == CS_OFFLINE || !gui || (gui->m_MenuOpenFlags & 8) != 0 || delta == 0.0f)
            return;
        if (m_fStartDelay > 0.0f)
        {
            m_fStartDelay -= delta;
            if (m_fStartDelay > 0.0f)
                return;
            m_fStartDelay = 0.0f;
        }
        const float step = m_fTurnRange / m_fTurnTime * delta;
        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) / 1024.0f;
        if (m_eSoundState == CS_TURNING && step != 0.0f)
        {
            m_fCamAngle += step * m_fCamDir;
            if ((m_fCamDir <= 0.0f && m_fCamAngle <= -m_fTurnRange * 0.5f) ||
                (m_fCamDir > 0.0f && m_fCamAngle >= m_fTurnRange * 0.5f))
            {
                m_fCamAngle = m_fTurnRange * (m_fCamDir <= 0.0f ? -0.5f : 0.5f);
                m_eSoundState = CS_WAIT;
                m_fWaitStartTime = now;
                SendSoundMessage();
                m_fCamDir = -m_fCamDir;
            }
        }
        else if (m_eSoundState == CS_WAIT && m_fWaitStartTime + m_fWaitTime <= now)
        {
            m_eSoundState = CS_TURNING;
            SendSoundMessage();
        }
        Glacier::ZMat3x3 rotation, matrix;
        Glacier::mrotaxis(rotation.data, m_fCamAngle + m_fHeadingAngle, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(matrix.data, m_mHead.data, rotation.data);
        NormalizeCameraMatrix(matrix);
        m_pHeadGeom->SetMatSimple(matrix);
        if (m_pLightGeom)
            m_pLightGeom->SetMatSimple(matrix);
        CheckSoundState();
    }

    // PC 0x5BC7E0. Forwarding packets contain the camera ref followed by the three visibility words.
    int ZSecurityCamera::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (!m_rSecurityControl)
            return 0;
        auto* words = static_cast<uint32_t*>(data);
        if (m_eSoundState != CS_OFFLINE &&
            (command == m_msgObjectVisible || command == m_msgObjectNotVisible || command == m_msgObjectVisibleUpdate))
        {
            OnObjectVisible(command, words);
            uint32_t packet[] = {GetGeom()->GetRef(), words[0], words[1], words[2]};
            const Glacier::ZMSGID forwarded = command == m_msgObjectVisible ? 2068 :
                (command == m_msgObjectNotVisible ? 2069 : 2070);
            Glacier::ZGEOM::RefToPtr(m_rSecurityControl)->SendCommand(forwarded, packet, nullptr);
        }
        else if (command == m_msgActivate && m_eSoundState == CS_OFFLINE)
        {
            if (m_pLightGeom)
                m_pLightGeom->MakeActive();
            m_eSoundState = CS_TURNING;
            Glacier::ZREF ref = GetGeom()->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rSecurityControl)->SendCommand(2071, &ref, nullptr);
        }
        else if ((command == m_msgDeactivate || command == m_msgProjectileHit) && m_eSoundState != CS_OFFLINE)
        {
            if (m_pLightGeom)
                m_pLightGeom->MakeInactive();
            m_eSoundState = CS_OFFLINE;
            CameraGame().m_pEventCamera->PopEventById(m_iPictureInPictureId);
            Glacier::ZREF ref = GetGeom()->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rSecurityControl)->SendCommand(2072, &ref, nullptr);
            GetGeom()->SendCommand(m_rSoundPIP, m_msgDeactivate, nullptr);
        }
        return 0;
    }

    // PC 0x5BC630.
    void ZSecurityCamera::OnObjectVisible(Glacier::ZMSGID, uint32_t* data)
    {
        auto* object = Glacier::ZGEOM::RefToPtr(data[0]);
        if (object->IsDerivedFrom<ZHitman3>())
        {
            auto* level = CameraGame().m_LevelControl;
            auto* hitman = static_cast<ZHitman3*>(object);
            if (level)
            {
                // PC FailGhost writes 0x9B3C04: m_stats + 0xCC (the current header names it StatisticCC).
                ZHM3LevelControl::m_stats.m_lStatisticCC = 1;
            }
            data[1] = hitman->m_iObjectVisibleFlags[0];
            data[2] = hitman->m_iObjectVisibleFlags[1];
            if (data[1] & 0x2000000)
                data[1] |= 0x800;
            if (data[1] & 0x100000)
                data[1] |= 1;
            if (level && !level->m_bTapeStolen)
            {
                auto& caught = ZHM3LevelControl::m_stats.m_lCaughtOnTape;
                if (CameraGame().m_Hitman3->m_pHMAsHM == CameraGame().m_Hitman3->m_pCurrentSuit)
                    caught = 2;
                else
                    caught = (caught == 2) + 1;
            }
            if (!level->m_bTapeStolen)
                SetupPictureInPicture();
        }
        else if (object->IsDerivedFrom<Glacier::ZLNKOBJ>())
        {
            auto* actor = static_cast<ZHM3Actor*>(object);
            if (actor->IsDead() || actor->IsUnconscious())
            {
                const uint32_t flags = GetDeadBodyFlags(actor);
                RegisterDeadBody(actor->GetRef());
                data[1] = flags | 0x20000000;
            }
        }
        else if (object->IsDerivedFrom<Glacier::ZItemWeapon>())
            data[1] = 0x40000000;
        else if (object->IsDerivedFrom<Glacier::ZItem>())
            data[1] = 0x80000000;
    }

    // PC 0x5BBF70: the ring limit is ten.
    void ZSecurityCamera::RegisterDeadBody(Glacier::ZREF bodyRef)
    {
        auto* body = Glacier::ZGEOM::RefToPtr(bodyRef);
        if (!body || !body->IsDerivedFrom<Glacier::ZLNKOBJ>())
            return;
        Glacier::ZVector3 position;
        body->GetRootPoint(position);
        const bool nude = !static_cast<ZHM3Actor*>(body)->IsWearingClothes();
        SBodyInfo* record = nullptr;
        for (uint32_t i = 0; i < m_iMaxBody; ++i)
        {
            if (m_BodyArray[i].pBody == body)
            {
                record = &m_BodyArray[i];
                record->bNude = record->bNude || nude;
                break;
            }
        }
        if (!record)
        {
            record = &m_BodyArray[m_iStoreBody];
            record->pBody = body;
            record->bNude = nude;
            if (++m_iStoreBody >= 10)
                m_iStoreBody = 0;
            if (m_iMaxBody < 10)
                ++m_iMaxBody;
        }
        record->oldPos[0] = static_cast<int16_t>(position.x);
        record->oldPos[1] = static_cast<int16_t>(position.y);
        record->oldPos[2] = static_cast<int16_t>(position.z);
    }

    // PC 0x5BBB90.
    uint32_t ZSecurityCamera::GetDeadBodyFlags(ZHM3Actor* body)
    {
        uint32_t flags = 0;
        bool found = false;
        Glacier::ZVector3 position;
        body->GetRootPoint(position);
        const bool nude = !body->IsWearingClothes();
        for (uint32_t i = 0; i < m_iMaxBody; ++i)
        {
            const SBodyInfo& record = m_BodyArray[i];
            if (record.pBody != body)
                continue;
            found = true;
            if (!record.bNude && nude)
                flags = 0x20;
            const Glacier::ZVector3 oldPosition{
                static_cast<float>(record.oldPos[0]), static_cast<float>(record.oldPos[1]), static_cast<float>(record.oldPos[2])};
            if (Glacier::vdist(oldPosition, position) > 200.0f)
                flags |= 0x80;
            break;
        }
        if (!found)
            flags |= 0x40;
        if (body->GetActorState() == Glacier::ZActor::ACTORSTATE_UNCONSCIOUS)
            flags |= 0x4000;
        if (nude)
            flags |= 0x8000;
        Glacier::ZVector3 playerPosition;
        CameraGame().m_Hitman3->GetWorldPosition(playerPosition);
        if (Glacier::vdist(position, playerPosition) < 500.0f)
            flags |= 0x100;
        return flags;
    }

    // PC 0x5BC0E0.
    void ZSecurityCamera::SetupPictureInPicture()
    {
        auto* system = Glacier::g_pSysInterface;
        if (system->FrameTime.secs < static_cast<int32_t>((m_ttLastPictureInPictureActivateTime + 120.0f) * 1024.0f))
            return;
        auto* pip = CameraGame().m_pEventCamera;
        if (pip->IsEventCameraActive())
            return;
        m_ttLastPictureInPictureActivateTime = static_cast<float>(system->FrameTime.secs) / 1024.0f;
        m_iPictureInPictureId = pip->PushEvent(m_pHeadGeom, eEventCamera_Forward, nullptr, nullptr, nullptr, eViewPosition_Default);
        CameraGame().m_OSD->AddInfo("AllLevels/Info/CaughtOnSuveillanceTape", true);
        GetGeom()->SendCommand(m_rSoundPIP, m_msgActivate, nullptr);
    }

    // PC 0x742EA0: size 0x248, cases 0x30, priority 0.
    DEFINE_ROUT_CLASS_NAMED(ZSecurityCamera, ZGEOM, SecurityCamera, 0x30, 0,
        0x813E0C, SecurityCameraProperties::TurnRange, Glacier::ZEventBase, nullptr);
}
