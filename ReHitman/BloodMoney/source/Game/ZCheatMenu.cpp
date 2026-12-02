#include <BloodMoney/Game/ZCheatMenu.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/CCheat.h>
#include <BloodMoney/Game/UI/EHM3Menu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    int32_t g_iPlayerGodMode = 0;
}

namespace Hitman
{
    using namespace Glacier;

    int32_t g_lShowOsd = 1;
    int32_t g_lShowEnemyVision = 0;

    namespace
    {
        // REFTAB iteration includes the reference word; Add returns only the payload.
        struct CheatRecord
        {
            uint32_t Reference;
            ZCheatMenu::SCheat Cheat;
        };
        RE_VERIFY_SIZE(CheatRecord, 0x10);

        ZCheatMenu::SCheat* FindCheat(REFTAB& commands, int index)
        {
            RefRun run;
            commands.RunInitNxtRef(&run);
            for (auto* record = commands.RunNxtRefPtr(&run); record;
                record = commands.RunNxtRefPtr(&run))
            {
                if (index-- == 0)
                    return &reinterpret_cast<CheatRecord*>(record)->Cheat;
            }
            return nullptr;
        }
    }

    ZCheatMenu::ZCheatMenu() : m_rtCommands(8, 3)
    {
        Initialize();
    }

    ZCheatMenu::~ZCheatMenu() = default;

    const RTP::ZPropertyInfo& ZCheatMenu::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZCheatMenu::GetEventPriority()
    {
        return PRIORITY_AboveNormal;
    }

    void ZCheatMenu::Initialize()
    {
        SCheat cheats[] = {
            {ct_oneshot, "GiveAll", {.pFn = CCheat::GiveAll}},
            {ct_oneshot, "Give some", {.pFn = CCheat::GiveSome}},
            {ct_btoggle, "InfAmmo", {.pBool = &g_pSysInterface->m_pEngineData->m_bInfAmmo}},
            {ct_uvartoggle, "InfClip", {.pInt = &g_bIsInfClip.m_iValue}},
            {ct_oneshot, "Complete level", {.pFn = CCheat::CompleteLevel}},
            {ct_uvartoggle, "God mode", {.pInt = &g_iPlayerGodMode}},
            {ct_uvartoggle, "Invisible mode", {.pInt = &g_lInvisible.m_iValue}},
            {ct_uvartoggle, "Show enemy vision", {.pInt = &g_lShowEnemyVision}},
            {ct_uvartoggle, "Show OSD", {.pInt = &g_lShowOsd}},
            {ct_timemult, "Timemultiplier", {.pFloat = &g_pSysInterface->m_fTimeMultiplier_override}},
            {ct_oneshot, "Teleport", {.pFn = CCheat::Teleport}},
            {ct_oneshot, "Beam here", {.pFn = CCheat::BeamHere}},
            {ct_oneshot, "Test Cloth", {.pFn = CCheat::TestCloth}},
        };
        m_rtCommands.Clear();
        for (const auto& cheat : cheats)
            *reinterpret_cast<SCheat*>(m_rtCommands.Add(0)) = cheat;
    }

    void ZCheatMenu::LoadInit()
    {
        m_pText = nullptr;
        m_pFrame1 = nullptr;
        m_pFrame2 = nullptr;
        m_iSelected = 0;
        m_iExitCountdown = 0;
        m_msgOpen = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_SHOWCHEATMENU", 0, __FILE__, __LINE__);
        auto* owner = GetGeom();
        for (auto* base = owner->BaseGeom(); base; owner->RecurGetNext(&base))
        {
            if (auto* text = geom_cast<ZCHAROBJ>(base->GetGeom()))
                m_pText = text;
        }
    }

    void ZCheatMenu::Init()
    {
        LoadInit();
        CMenuWindow::Init();
        ZASSERT(geom_cast<ZWINGROUP>(GetGeom()));
        ZASSERT(m_pText);
        m_pText->SetLineSpacing(-10);
        m_pText->SetTabSize(82);
        GetGeom()->Hide(true);
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("rCheatMenu", GetGeom()->GetRef(), CCOM_TYPE_GEOMREF);
    }

    void ZCheatMenu::Draw(ZDrawBuffer* buffer, ZCameraSpace* camera,
        const ZMat3x3& matrix, const ZVector3& position)
    {
        m_pText->Draw(buffer, camera, matrix, position);
    }

    void ZCheatMenu::FrameUpdate()
    {
        if (m_iExitCountdown < 0)
            ++m_iExitCountdown;
        if (m_iExitCountdown > 0 && --m_iExitCountdown == 0)
        {
            GetSystem()->PopWindow();
            return;
        }
        if (m_fVisibility != 1.0f || m_fOtherVis != 1.0f)
        {
            CMenuWindow::FrameUpdate();
            ActivateFrameUpdate(true);
        }

        char buffer[1024]{};
        char* output = buffer;
        RefRun run;
        m_rtCommands.RunInitNxtRef(&run);
        int index = -1;
        for (auto* record = m_rtCommands.RunNxtRefPtr(&run); record;
            record = m_rtCommands.RunNxtRefPtr(&run))
        {
            ++index;
            const auto& cheat = reinterpret_cast<const CheatRecord*>(record)->Cheat;
            switch (cheat.eCheatType)
            {
            case ct_btoggle:
                if (!cheat.pBool)
                    continue;
                output += g_pSysInterface->BeforeFormat()->SPrintF(output, "%d", *cheat.pBool);
                break;
            case ct_ftoggle:
            case ct_fvalue:
            case ct_fivalue:
                if (!cheat.pFloat)
                    continue;
                output += g_pSysInterface->BeforeFormat()->SPrintF(output, "%.2f", *cheat.pFloat);
                break;
            case ct_ivalue:
            case ct_uvartoggle:
                if (!cheat.pInt)
                    continue;
                output += g_pSysInterface->BeforeFormat()->SPrintF(output, "%d", *cheat.pInt);
                break;
            case ct_timemult:
                output += g_pSysInterface->BeforeFormat()->SPrintF(
                    output, "%.2f", g_pSysInterface->GetTimeMultiplier());
                break;
            case ct_oneshot:
            case ct_console:
                break;
            default:
                continue;
            }
            if (m_iSelected == index)
                output += g_pSysInterface->BeforeFormat()->SPrintF(output, " -->");
            *output++ = '\t';
            output += g_pSysInterface->BeforeFormat()->SPrintF(output, "%s", cheat.szDisplayName);
            *output++ = '\n';
            *output = '\0';
            ZASSERT(output < buffer + sizeof(buffer));
        }
        m_pText->SetText(buffer);
        ZVector3 size;
        m_pText->GetSize(size);
    }

    void ZCheatMenu::Execute(int index, int direction)
    {
        auto* cheat = FindCheat(m_rtCommands, index);
        if (!cheat || !cheat->pUvarInt)
            return;
        switch (cheat->eCheatType)
        {
        case ct_btoggle:
            *cheat->pBool = !*cheat->pBool;
            break;
        case ct_ftoggle:
            *cheat->pFloat = *cheat->pFloat == 0.0f ? 1.0f : 0.0f;
            break;
        case ct_fvalue:
            *cheat->pFloat = static_cast<float>(*cheat->pFloat + direction * 0.1);
            break;
        case ct_fivalue:
        case ct_ivalue:
            *cheat->pInt += direction;
            break;
        case ct_oneshot:
            cheat->pFn();
            break;
        case ct_uvartoggle:
            *cheat->pInt = 1 - *cheat->pInt;
            break;
        case ct_timemult:
        {
            auto& multiplier = g_pSysInterface->m_fTimeMultiplier_override;
            multiplier = static_cast<float>(g_pSysInterface->GetTimeMultiplier() + direction * 0.2);
            if (multiplier < 0.2f)
                multiplier = 0.2f;
            if (multiplier > 10.0f)
                multiplier = 10.0f;
            break;
        }
        default:
            break;
        }
    }

    bool ZCheatMenu::OnKeyDown(uint32_t)
    {
        // PC slot 41 is the shared false stub, not CMenuWindow::OnKeyDown.
        return false;
    }

    bool ZCheatMenu::OnKeyPress(uint32_t key)
    {
        const int count = m_rtCommands.Count();
        switch (key)
        {
        case 13:
        case 127:
            Execute(m_iSelected, 1);
            return true;
        case 123:
            m_iSelected = (m_iSelected + 1) % count;
            break;
        case 124:
            m_iSelected = (count + m_iSelected - 1) % count;
            break;
        case 125:
            Execute(m_iSelected, -1);
            break;
        case 126:
            Execute(m_iSelected, 1);
            break;
        case 134:
            if (!m_iExitCountdown)
                m_iExitCountdown = 2;
            return true;
        default:
            break;
        }
        return CMenuWindow::OnKeyDown(key);
    }

    bool ZCheatMenu::OnWindowOpen(uint32_t window, bool push)
    {
        m_iExitCountdown = -2;
        CMenuWindow::OnWindowOpen(window, push);
        static_cast<ZHM3GameData*>(g_pGameData)->m_Gui->MenuOpened(true, UnknownDemoMapWindow);
        GetSystem()->AddSubscriber(ZWM_KEYDOWN, 127, static_cast<ZWINGROUP*>(GetGeom()), 10.0f, true);
        GetGeom()->Hide(false);
        if (push)
        {
            if (auto* sound = g_pSysInterface->GetSoundDll())
                sound->Pause(true, false);
            GetSystem()->SetShowMouse(true);
            g_pSysInterface->m_pEngineData->m_bPause = true;
        }
        ActivateFrameUpdate(true);
        return false;
    }

    bool ZCheatMenu::OnWindowClose(uint32_t window, bool pop)
    {
        CMenuWindow::OnWindowClose(window, pop);
        GetSystem()->RemoveSubscriber(ZWM_KEYDOWN, 127, static_cast<ZWINGROUP*>(GetGeom()));
        GetGeom()->Hide(true);
        static_cast<ZHM3GameData*>(g_pGameData)->m_Gui->MenuOpened(false, UnknownDemoMapWindow);
        if (pop)
        {
            if (auto* sound = g_pSysInterface->GetSoundDll())
                sound->Pause(false, false);
            GetSystem()->SetShowMouse(false);
            g_pSysInterface->m_pEngineData->m_bPause = false;
        }
        DeactivateFrameUpdate();
        return false;
    }

    int ZCheatMenu::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgOpen)
        {
            if (data)
                GetSystem()->PushWindow(static_cast<ZWINDOW*>(GetGeom()));
            else
            {
                while (GetSystem()->m_WindowStack.Count() > 0)
                    GetSystem()->PopWindow();
            }
        }
        else if (command == 0x8000)
        {
            auto* event = static_cast<ZWMEVENT*>(data);
            if (WndMessage(event))
                event->Return = true;
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(ZCheatMenu, ZWINDOW, CheatMenu, 256, 1,
        0x80E660, nullptr, ZEventBase, nullptr);
}
