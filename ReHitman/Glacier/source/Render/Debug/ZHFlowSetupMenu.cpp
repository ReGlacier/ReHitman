#include <Glacier/Render/Debug/ZHFlowSetupMenu.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace
    {
        // Item label buffers, PS2 .data strings (0x9E3400.., 32-byte cells,
        // interleaved off/on pairs in pHFlowDisplayTexts at 0x937B78).
        char s_HFlowCrowdDebugOff[] = " Crowd debug          false ";
        char s_HFlowCrowdDebugOn[] = " Crowd debug          true  ";
        char s_HFlowMapsInRootOff[] = " Maps in root         false ";
        char s_HFlowMapsInRootOn[] = " Maps in root         true  ";
        char s_HFlowHeroDistancesOff[] = " Hero Distances       false ";
        char s_HFlowHeroDistancesOn[] = " Hero Distances       true  ";
        char s_HFlowDistanceMapOff[] = " Distance map         false ";
        char s_HFlowDistanceMapOn[] = " Distance map         true  ";
        char s_HFlowLightMapOff[] = " Light map            false ";
        char s_HFlowLightMapOn[] = " Light map            true  ";
        char s_HFlowCollisionMapOff[] = " Collision map        false ";
        char s_HFlowCollisionMapOn[] = " Collision map        true  ";
        char s_HFlowDirectionMapOff[] = " Direction map        false ";
        char s_HFlowDirectionMapOn[] = " Direction map        true  ";
        char s_HFlowTraceMapOff[] = " Trace map            false ";
        char s_HFlowTraceMapOn[] = " Trace map            true  ";
        char s_HFlowInstancesMapOff[] = " Instances map        false ";
        char s_HFlowInstancesMapOn[] = " Instances map        true  ";
        char s_HFlowInstanceDebugOff[] = " Instance debug       false ";
        char s_HFlowInstanceDebugOn[] = " Instance debug       true  ";

        char* const s_HFlowOffTexts[ZHFlowSetupMenu::SETTING_COUNT] = {
            s_HFlowCrowdDebugOff,
            s_HFlowMapsInRootOff,
            s_HFlowHeroDistancesOff,
            s_HFlowDistanceMapOff,
            s_HFlowLightMapOff,
            s_HFlowCollisionMapOff,
            s_HFlowDirectionMapOff,
            s_HFlowTraceMapOff,
            s_HFlowInstancesMapOff,
            s_HFlowInstanceDebugOff,
        };

        char* const s_HFlowOnTexts[ZHFlowSetupMenu::SETTING_COUNT] = {
            s_HFlowCrowdDebugOn,
            s_HFlowMapsInRootOn,
            s_HFlowHeroDistancesOn,
            s_HFlowDistanceMapOn,
            s_HFlowLightMapOn,
            s_HFlowCollisionMapOn,
            s_HFlowDirectionMapOn,
            s_HFlowTraceMapOn,
            s_HFlowInstancesMapOn,
            s_HFlowInstanceDebugOn,
        };

        ZSimpleMenuItem s_HFlowSetupItems[] = {
            { s_HFlowCrowdDebugOff,    nullptr },
            { s_HFlowMapsInRootOff,    nullptr },
            { s_HFlowHeroDistancesOff, nullptr },
            { s_HFlowDistanceMapOff,   nullptr },
            { s_HFlowLightMapOff,      nullptr },
            { s_HFlowCollisionMapOff,  nullptr },
            { s_HFlowDirectionMapOff,  nullptr },
            { s_HFlowTraceMapOff,      nullptr },
            { s_HFlowInstancesMapOff,  nullptr },
            { s_HFlowInstanceDebugOff, nullptr },
            { nullptr,                 nullptr },
        };

        ZSimpleMenu s_HFlowSetupMenu = {
            nullptr,
            nullptr,
            &Glacier::HFlowMoveLeft,
            &Glacier::HFlowMoveRight,
            s_HFlowSetupItems,
        };
    }

    ZHFlowSetupMenu g_HFlowSetupMenu;

    uint8_t g_ZHFlowDisplaySettings[ZHFlowSetupMenu::SETTING_COUNT] {};

    ZHFlowSetupMenu::ZHFlowSetupMenu()
    {
        // Do nothing (the PS2 ctor only installs the vtable)
    }

    uint8_t* ZHFlowSetupMenu::GetValue(uint32_t lIndex)
    {
        ZASSERT(lIndex < SETTING_COUNT);
        return &g_ZHFlowDisplaySettings[lIndex];
    }

    void ZHFlowSetupMenu::BeginEdit()
    {
        m_pCurrentMenu = &s_HFlowSetupMenu;
        ZSimpleDebugMenu::BeginEdit();
        SetValues();
    }

    void ZHFlowSetupMenu::EndEdit()
    {
        ZSimpleDebugMenu::EndEdit();
    }

    void ZHFlowSetupMenu::SetValues()
    {
        for (uint32_t i = 0; i < SETTING_COUNT; ++i)
        {
            s_HFlowSetupItems[i].pText = g_ZHFlowDisplaySettings[i]
                ? s_HFlowOnTexts[i]
                : s_HFlowOffTexts[i];
        }
    }

    void ZHFlowSetupMenu::MoveLeft(bool bRepeat)
    {
        if (KeyRepeatWait(bRepeat))
            return;

        *GetValue(m_lSelectedMenuItem) ^= 1u;
        SetValues();
    }

    void ZHFlowSetupMenu::MoveRight(bool bRepeat)
    {
        if (KeyRepeatWait(bRepeat))
            return;

        *GetValue(m_lSelectedMenuItem) ^= 1u;
        SetValues();
    }

    void HFlowMoveLeft(ZSimpleDebugMenu* pMenu, bool bRepeat)
    {
        static_cast<ZHFlowSetupMenu*>(pMenu)->MoveLeft(bRepeat);
    }

    void HFlowMoveRight(ZSimpleDebugMenu* pMenu, bool bRepeat)
    {
        static_cast<ZHFlowSetupMenu*>(pMenu)->MoveRight(bRepeat);
    }

    // Registration site (PS2 humanflow.cpp, ZHFlow::ClassInit2 0x48FD58, once):
    //   if (g_pDrawDebugText) g_pDrawDebugText->AddMenu("Crowd", EnableHFlowSetupMenu, this);
    // TODO: Finish me after ZHFlow reversed.
    void EnableHFlowSetupMenu(const void* /*pData*/, bool bActive)
    {
        if (bActive)
            g_HFlowSetupMenu.BeginEdit();
        else
            g_HFlowSetupMenu.Update();
    }
}
