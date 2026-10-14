#include <BloodMoney/Game/ZHM3MovementOnTable.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>

namespace Hitman
{
    namespace OnTableProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> HumanShield{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_bHumanShieldGetup)};
        static ZDataProperty<bool> Visible{
            .m_Node = {.m_Next = HumanShield, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_bMadeVisible)};
        static ZDataProperty<bool> GettingUp{
            .m_Node = {.m_Next = Visible, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_bGettingUp)};
        static ZDataProperty<bool> Done{
            .m_Node = {.m_Next = GettingUp, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_bDone)};
        static ZDataProperty<Glacier::Animation::Header*> Anim{
            .m_Node = {.m_Next = Done, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_Animation_Header_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_pDeadAnim)};
        static ZDataProperty<int32_t> Level{
            .m_Node = {.m_Next = Anim, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_iCurrentLevel)};
        static ZDataProperty<Glacier::ZGEOM*> Bed{
            .m_Node = {.m_Next = Level, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementOnTable, m_pBed)};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementOnTable, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{OnTableProperties::Bed, &ZHM3MovementBaseMove::Info, nullptr}));
    ZHM3MovementOnTable::ZHM3MovementOnTable(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), m_pHitman(hitman), m_pBed(nullptr),
          m_iCurrentLevel(-1), m_bDone(false), m_bGettingUp(false), m_bMadeVisible(false), m_bHumanShieldGetup(false) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementOnTable::GetProperties() const { return Info; }
    bool ZHM3MovementOnTable::WantControl(const float*, const float*, const float*)
    {
        if (m_bDone) return false;
        if (m_iCurrentLevel == -1)
        {
            m_iCurrentLevel = Glacier::cstrcmp(Glacier::g_pSysInterface->m_sDefaultScene.String, "M13") ? 12 : 0;
            if (m_iCurrentLevel != 12) return false;
            m_pHitman->m_Flags.m_bEnableWeaponUse = false;
            int ref = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal("M13Table", &ref);
            m_pBed = Glacier::ZGEOM::RefToPtr(ref);
            Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableActor(m_pHitman);
        }
        return m_iCurrentLevel == 12 && m_pBed;
    }
    void ZHM3MovementOnTable::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        if (m_bGettingUp)
        {
            GetAnimGroundMovementAtPrc(m_pDeadAnim, mat, pos, newMat, newPos, speed, true);
            return;
        }
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pBed->GetRootTM(matrix, position);
        position.y += 100.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float first = matrix.data[i];
            matrix.data[i] = matrix.data[i + 6];
            matrix.data[i + 6] = -first;
        }
        std::memcpy(newMat, matrix.data, sizeof(matrix.data));
        std::memcpy(newPos, position.Get(), sizeof(float) * 3);
    }
    void ZHM3MovementOnTable::GetAnims()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_pDeadAnim = game->m_LevelLinking.GetCurrentLevelNum() == 12
            ? GetAnimHeaderFromVariation(FindAnimHandle("/_Special/Wake_Up")) : nullptr;
    }
    float ZHM3MovementOnTable::GetActiveAnim(Glacier::Animation::Header** header, const float*,
        const float*, const float*, const float*, int&)
    {
        *header = m_pDeadAnim;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if ((m_pHitman->IsDoingLinkActions() || m_pHitman->m_Flags.m_bFireWeapon) && !m_bMadeVisible)
        {
            m_bMadeVisible = true;
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeeableActor(m_pHitman, 8);
            const auto message = Glacier::g_pEngineData->RegisterZMsg("HitmanGetUp", 0, __FILE__, __LINE__);
            game->m_LevelControl->Command(message, 0);
        }
        if (!m_bGettingUp) return 0.0f;
        m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>(m_pDeadAnim->m_Frames - 1);
        if (!m_bHumanShieldGetup && m_fAnimPrc > 0.4f && !m_bMadeVisible)
        {
            m_bMadeVisible = true;
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeeableActor(m_pHitman, 8);
        }
        if (m_fAnimPrc >= 1.0f)
        {
            m_bDone = true;
            game->m_Hitman3->m_bCameraToggleAllowed = true;
            *header = GetAnimHeaderFromVariation(FindAnimHandle("/Movement/Ambient/Do_Nothing"));
            if (m_bHumanShieldGetup)
            {
                m_bMadeVisible = true;
                Glacier::ZCheckVisible::m_pCheckVisible->AddSeeableActor(m_pHitman, 8);
                const auto message = Glacier::g_pEngineData->RegisterZMsg("TriggerHumanShield", 0, __FILE__, __LINE__);
                game->m_LevelControl->Command(message, 0);
            }
        }
        return m_fAnimPrc;
    }
    bool ZHM3MovementOnTable::IsPriestInPositionForHumanShield()
    {
        int ref = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("M13Priest", &ref);
        auto* priest = Glacier::ZGEOM::RefToPtr(ref);
        if (!priest) return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        priest->GetRootTM(matrix, position);
        m_pHitman->GetLocalMatPos(matrix, position);
        return position.z < -60.0f && position.z > -150.0f && position.x > 70.0f
            && position.x < 120.0f && matrix.data[2] > 0.80000001f;
    }
    void ZHM3MovementOnTable::StartGetUp()
    {
        m_bGettingUp = true;
        if (IsPriestInPositionForHumanShield()) m_bHumanShieldGetup = true;
        InitAnimGroundMovement(nullptr, 0.0f);
    }
}
