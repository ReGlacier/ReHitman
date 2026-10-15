#include <BloodMoney/Game/OnLevel/CBodyContainer.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HitEvent.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver s_ContainerOpen("ContainerOpen");
        Glacier::ZMessageResolver s_ContainerClose("ContainerClose");
        Glacier::ZMessageResolver s_ContainerState("ContainerState");

        struct BodyDamagePayload
        {
            ZHM3HitEvent hit;
            int32_t animControl;
        };
        static_assert(sizeof(BodyDamagePayload) == 0x38);
    }

    namespace BodyContainerProperties
    {
        using namespace Glacier::RTP;
        static Glacier::ZEnumEntry Open{nullptr, STATE_OPEN, "STATE_OPEN"};
        static Glacier::ZEnumEntry Closed{&Open, STATE_CLOSE, "STATE_CLOSE"};
        static Glacier::ZEnumEntry Opening{&Closed, STATE_OPENING, "STATE_OPENING"};
        static Glacier::ZEnumEntry Closing{&Opening, STATE_CLOSING, "STATE_CLOSING"};
        static Glacier::ZEnumInfo StateInfo{&Closing, "eBCState", 4};
        static Glacier::ZEnumEntry Crate{nullptr, BC_CRATE, "BC_CRATE"};
        static Glacier::ZEnumEntry Dumpster{&Crate, BC_DUMPSTER, "BC_DUMPSTER"};
        static Glacier::ZEnumEntry GarbageTruck{&Dumpster, BC_GARBAGETRUCK, "BC_GARBAGETRUCK"};
        static Glacier::ZEnumInfo TypeInfo{&GarbageTruck, "eBCType", 4};

        // PC 0x808A90..0x808BB4: anonymous nodes, original order and stream filters.
#define BODY_PROPERTY(Type, Name, Next, Table, Member, Filter) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = CLASS_PROPERTY(CBodyContainer, Member)}
        BODY_PROPERTY(float, OpenTime, nullptr, Data_float, m_fOpenTime, 2);
        BODY_PROPERTY(bool, RemoveBodies, OpenTime, Data_bool, m_bRemoveBodies, 1);
        static ZEnumProperty InitialState{{RemoveBodies, nullptr, 1}, &VirtualTables::Enum,
            CLASS_PROPERTY(CBodyContainer, m_eInitialState), &StateInfo};
        BODY_PROPERTY(float, AnimTime, InitialState, Data_float, m_fAnimTime, 2);
        static ZDataProperty<Glacier::ZGEOMREF> OperatePointRef{{AnimTime, nullptr, 1}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CBodyContainer, m_rOperatePoint))};
        static ZDataProperty<Glacier::ZGEOMREF> DoorRef{{OperatePointRef, nullptr, 1}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CBodyContainer, m_rDoor))};
        BODY_PROPERTY(Glacier::ZAUDIOREF, ClosedSound, DoorRef, Data_ZAUDIOREF, m_sndClosed, 1);
        BODY_PROPERTY(Glacier::ZAUDIOREF, CloseSound, ClosedSound, Data_ZAUDIOREF, m_sndClose, 1);
        BODY_PROPERTY(Glacier::ZAUDIOREF, OpenedSound, CloseSound, Data_ZAUDIOREF, m_sndOpened, 1);
        BODY_PROPERTY(Glacier::ZAUDIOREF, OpenSound, OpenedSound, Data_ZAUDIOREF, m_sndOpen, 1);
        static ZDataProperty<Glacier::ZGEOMREF> ContainedBody{{OpenSound, nullptr, 2}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CBodyContainer, m_rContainedBody))};
        BODY_PROPERTY(Glacier::ZAction*, Action, ContainedBody, Data_ZAction_ptr, m_pAction, 2);
        static ZEnumProperty Type{{Action, nullptr, 1}, &VirtualTables::Enum,
            CLASS_PROPERTY(CBodyContainer, m_eType), &TypeInfo};
        static ZEnumProperty State{{Type, nullptr, 2}, &VirtualTables::Enum,
            CLASS_PROPERTY(CBodyContainer, m_eState), &StateInfo};
#undef BODY_PROPERTY
    }

    // PC 0x743B70 registration uses ZGEOM_BodyContainer/BodyContainer, size 0xC0, cases 32, priority 0.
    DEFINE_ROUT_CLASS_NAMED(CBodyContainer, ZGEOM, BodyContainer, 32, 0, 0x00808BB4,
        BodyContainerProperties::State, Glacier::ZEventBase, nullptr);

    CBodyContainer::CBodyContainer()
        : m_pAction(nullptr), m_rContainedBody(0), m_fOpenTime(0.0f)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CBodyContainer::GetProperties() const { return Info; }

    // PC 0x5C74A0.
    void CBodyContainer::Init2()
    {
        m_pDoor = Glacier::ZGEOM::RefToPtr(m_rDoor);
        if (!m_pDoor)
        {
            Remove();
            return;
        }
        auto* chunk = m_pDoor->GetChunkData(1262836051);
        ZASSERT(chunk);
        m_Animation.Create(chunk, Glacier::TIMETYPE(0), false, 25.0f);
        m_fAnimTime = 0.0f;
        if (m_rOperatePoint)
        {
            m_pOperatePoint = Glacier::ZGEOM::RefToPtr(m_rOperatePoint);
            if (!m_pOperatePoint)
            {
                Remove();
                return;
            }
        }
        ZASSERT(m_pBaseGeom);
        m_pEndPosGeom = nullptr;
        for (auto* child = static_cast<Glacier::ZGROUP*>(m_pBaseGeom)->FirstChild(); child; child = child->Next())
            if (Glacier::cstrcmp(child->Name(), "Pos_Victim_End"))
            {
                m_pEndPosGeom = child->GetGeom();
                break;
            }
        if (m_pEndPosGeom)
            m_pEndPosGeom->GetRootTM(m_mActorEndMat, m_vActorEndPos);
        else
        {
            m_pBaseGeom->GetRootTM(m_mActorEndMat, m_vActorEndPos);
            Glacier::ZVector3 center, size;
            m_pBaseGeom->GetCen(center);
            m_pBaseGeom->GetSize(size);
            m_pBaseGeom->GetRootPoint(center);
            m_vActorEndPos.x = center.x;
            m_vActorEndPos.z = center.z;
            m_vActorEndPos.y = static_cast<float>((size.y + size.y) * 0.33333334 + m_vActorEndPos.y);
        }
        SetInitialDoorPosition();
    }

    // PC 0x5C71A0; raw instructions prove the eight AddAction arguments.
    void CBodyContainer::PostInit2()
    {
        if (!m_pAction)
            m_pAction = Glacier::ZAction::AddAction(m_pBaseGeom, "", "", Glacier::AT_BODYCONTAINER, 0, 0, 100, 0);
    }

    void CBodyContainer::SetInitialDoorPosition()
    {
        m_eState = m_eInitialState;
        Glacier::TIMETYPE time;
        if (m_eInitialState == STATE_CLOSE)
            time.secs = static_cast<int32_t>(static_cast<int64_t>(m_Animation.m_fFrameEnd * 40.959999));
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_Animation.Run(time, matrix.data, position.Get(), -1.0f);
        m_pDoor->SetMatPos(matrix, position);
    }

    // PC 0x5C7380 uses the attached geometry's local matrix/position, not its center/root transform.
    Glacier::SREF CBodyContainer::PlaySound(Glacier::ZAUDIOREF sound)
    {
        if (!sound)
            return 0;
        ZASSERT(m_pBaseGeom);
        auto* parent = m_pBaseGeom->BaseGeom()->ParentGroup();
        if (!parent)
            return 0;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pBaseGeom->GetMatPos(matrix, position);
        return parent->AddSound3d(matrix.data, position.Get(), sound, 0, 0, 0);
    }

    bool CBodyContainer::Open()
    {
        if (m_eState == STATE_OPEN || m_eState == STATE_OPENING)
            return false;
        m_eState = STATE_OPENING;
        ActivateFrameUpdate(false);
        PlaySound(m_sndOpen);
        m_fAnimTime = static_cast<float>(m_Animation.m_fFrameEnd * 0.039999999);
        return true;
    }

    bool CBodyContainer::Close()
    {
        if (m_eState == STATE_CLOSE || m_eState == STATE_CLOSING || m_eState == STATE_OPENING)
            return false;
        m_eState = STATE_CLOSING;
        m_fAnimTime = 0.0f;
        PlaySound(m_sndClose);
        ActivateFrameUpdate(false);
        return true;
    }

    void CBodyContainer::FrameUpdate()
    {
        if (m_eState == STATE_CLOSING || m_eState == STATE_OPENING)
        {
            const bool closing = m_eState == STATE_CLOSING;
            Glacier::TIMETYPE time;
            time.secs = static_cast<int32_t>(static_cast<int64_t>(m_fAnimTime * 1024.0));
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            const float frame = m_Animation.Run(time, matrix.data, position.Get(), -1.0f);
            m_pDoor->SetMatPos(matrix, position);
            if (closing)
            {
                m_fAnimTime += Glacier::g_pSysInterface->DeltaFrameTime;
                if (frame == -1.0f)
                {
                    m_eState = STATE_CLOSE;
                    PlaySound(m_sndClosed);
                    DeactivateFrameUpdate();
                    if (m_bRemoveBodies && m_rContainedBody)
                    {
                        auto* actor = Glacier::geom_cast<ZHM3Actor>(Glacier::ZGEOM::RefToPtr(m_rContainedBody));
                        actor->Hide(true);
                        if (!actor->IsDead())
                        {
                            actor->m_ExtraFlags.m_bDoNotAddActorToVisionSystem = true;
                            BodyDamagePayload payload{};
                            payload.hit.iDamage = 1000;
                            payload.hit.rOwner = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_rPlayer;
                            payload.hit.szAnimName = "";
                            payload.hit.iDamageType = STRANGLE_IN_ELEVATOR;
                            payload.animControl = 1;
                            actor->SendCommand(2337, &payload, nullptr);
                        }
                        m_rContainedBody = 0;
                    }
                }
            }
            else
            {
                m_fAnimTime -= Glacier::g_pSysInterface->DeltaFrameTime;
                if (frame == 0.0f)
                {
                    m_eState = STATE_OPEN;
                    PlaySound(m_sndOpened);
                    m_fOpenTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625);
                    if (!m_rContainedBody)
                        DeactivateFrameUpdate();
                }
            }
        }
        else if (m_eState == STATE_OPEN)
        {
            const int32_t closeTime = static_cast<int32_t>(static_cast<int64_t>((m_fOpenTime + 5.0) * 1024.0));
            if (Glacier::g_pSysInterface->FrameTime.secs > closeTime)
            {
                m_fOpenTime = 0.0f;
                Close();
            }
        }
    }

    int CBodyContainer::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(static_cast<Glacier::ZMSGID>(s_ContainerOpen));
        if (command == static_cast<Glacier::ZMSGID>(s_ContainerOpen) || command == 0x862)
            Open();
        else
        {
            ZASSERT(static_cast<Glacier::ZMSGID>(s_ContainerClose));
            if (command == static_cast<Glacier::ZMSGID>(s_ContainerClose) || command == 0x863)
                Close();
            else
            {
                ZASSERT(static_cast<Glacier::ZMSGID>(s_ContainerState));
                if (command == static_cast<Glacier::ZMSGID>(s_ContainerState))
                {
                    auto* state = static_cast<sBodyContainerState*>(data);
                    state->m_iNumBodies = m_rContainedBody != 0;
                    state->m_eState = m_eState;
                }
            }
        }
        return 0;
    }

    void CBodyContainer::EditorCommand(Glacier::ZMSGID, Glacier::ZDATA) { ZASSERT(false); }
}
