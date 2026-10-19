#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    // PC 0x617940. Bindings must be installed before clearing the input state.
    ZHM3InputControl::ZHM3InputControl()
    {
        if (Glacier::g_pSysInterface->m_bUseGameController)
            Glacier::Action::instance->AddBindings("HMControl={UseGameController=true;};");
        m_Movements = {};
        m_Weapons = {};
        m_Camera = {};
        m_bDropBody = false;
        m_bCancelExit = false;
        m_bDropItem = false;
        m_bThrowItem = false;
        m_bPickupItem = false;
        m_bUseAction = false;
        m_fCutSeqTime = 0.0f;
        m_fThrowTime = 0.0f;
        m_bActive = true;
    }

    // PC 0x617DB0 leaves the weapon-template group to level initialization.
    ZHM3Inventory::ZHM3Inventory()
        : m_pInventoryEvent(nullptr)
        , m_pInventory(nullptr)
    {
    }

    // PC 0x603460. Scalar members not assigned here or in Initialize belong to
    // RTP/ClassInit; do not blanket-zero the complete object or its base classes.
    ZHitman3::ZHitman3(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZPlayer(name, baseGeom)
        , ZHM3InputControl()
        , ZHM3MovementControl()
        , ZHM3WeaponsControl()
        , ZHM3Inventory()
        , ZHM3ActionControl()
        , m_bIsInWater(false)
        , m_UBAnimArray()
        , m_pFootPrints(nullptr)
        , m_pBloodTrails(nullptr)
        , m_ttDamageGraceTime{ -1022976 }
        , m_ttDeathCutsequenceTime{ 0 }
        , m_ttCrouchSneakStartTime{ 0 }
        , m_ttLastHitAnimTime{ 0 }
        , m_ttLastUpdateActionControl{ 0 }
        , m_iNumAccessoryGeoms(0)
        , m_GrabData{}
        , m_ttStartBreathTime{ 0 }
        , m_pAttachedRHandItem(nullptr)
        , m_LastUpdateBloodTrails{ 0 }
        , m_RailInfo{}
        , m_bDeathSequenceActive(false)
        , m_ttDeathSequenceStartTime{ 0 }
        , m_fDeathSequenceTimeMultiplier(0.2f)
        , m_fDeathSequenceTimeToDie(2.0f)
        , m_iDeathSequenceNrKills(0)
        , m_fDeathSequenceNrKillsAbortSequence(3.0f)
        , m_bDiePostfilterEnabled(false)
        , m_AudioEffect_Dying(0)
        , m_AudioEffect_Sneaking(0)
    {
        m_CombineItems.m_lNrEntries = 0;
        m_NearEnemiesList.m_lNrEntries = 0;
        m_DualWeaponsTemplateList.m_lNrEntries = 0;
        m_PlantedBombs.m_lNrEntries = 0;
        Initialize();
    }
}
