#include <BloodMoney/Game/ZHM3ActorMovesets.h>

#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <Glacier/Locomotion/ZStates.h>
#include <Glacier/Locomotion/ZUseDoor.h>
#include <Glacier/Locomotion/ZEnterElevator.h>
#include <Glacier/Locomotion/ZExitElevator.h>
#include <Glacier/Locomotion/ZTravelInElevator.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::Locomotion::ZUseDoor g_UseDoor;
        Glacier::Locomotion::ZEnterElevator g_EnterElevator;
        Glacier::Locomotion::ZExitElevator g_ExitElevator;
        Glacier::Locomotion::ZTravelInElevator g_TravelInElevator;
    }

    ZHM3ActorMovesets::ZHM3ActorMovesets()
    {
        Initialize(); // PC 0x647DA3
    }

    void ZHM3ActorMovesets::Initialize()
    {
        using namespace Glacier::Locomotion;

        Glacier::ZAnimTemplatesNames names;
        if (!names.Init()) // PC 0x646086: failure must leave the owner untouched.
            return;

        // PC 0x646095..0x6463D8: zero all 15 slots, then allocate in slot order.
        for (auto& set : m_Sets)
            set = nullptr;
        for (auto& set : m_Sets)
            set = ZUniMemory::New<ZSet>();

        // PC 0x646421..0x6464AC: publish every set before configuring any of them.
        for (int index = 0; index < ZMoveSets::MaxSets; ++index)
            ZMoveSets::m_pSets[index] = m_Sets[index];
        ZMoveSets::m_iSize = 15;

        float backwardLeft[2] = {-0.0001f, -1.0f}; // PC bits B8D1B717 BF800000
        float backwardRight[2] = {0.0001f, -1.0f}; // PC bits 38D1B717 BF800000
        const float left[2] = {-1.0f, 0.0f};
        const float right[2] = {1.0f, 0.0f};
        float* backwardDirections[] = {backwardLeft, backwardRight};
        // PC 0x6464E6 / 0x646501 -> 0x4371E0: normalize the two nonzero vectors.
        for (float* direction : backwardDirections)
        {
            const double length = std::sqrt(static_cast<double>(direction[1]) * direction[1]
                + static_cast<double>(direction[0]) * direction[0]);
            direction[0] = static_cast<float>(1.0 / length * direction[0]);
            direction[1] = static_cast<float>(1.0 / length * direction[1]);
        }

        m_Sets[0]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x646523
        m_Sets[0]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Forward"); // PC 0x646543
        m_Sets[0]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Forward"); // PC 0x646563
        m_Sets[0]->m_Entries[3].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Up"); // PC 0x64658a
        m_Sets[0]->m_Entries[3].SetFlags(1); // PC 0x646591
        m_Sets[0]->m_Entries[3].SetCompanionEntryTo(1); // PC 0x646598
        m_Sets[0]->m_Entries[4].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Down"); // PC 0x6465bf
        m_Sets[0]->m_Entries[4].SetFlags(2); // PC 0x6465c6
        m_Sets[0]->m_Entries[4].SetCompanionEntryTo(1); // PC 0x6465cd
        m_Sets[0]->m_Entries[5].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Up"); // PC 0x6465f4
        m_Sets[0]->m_Entries[5].SetFlags(1); // PC 0x6465fb
        m_Sets[0]->m_Entries[5].SetCompanionEntryTo(2); // PC 0x646602
        m_Sets[0]->m_Entries[6].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Down"); // PC 0x646629
        m_Sets[0]->m_Entries[6].SetFlags(2); // PC 0x646630
        m_Sets[0]->m_Entries[6].SetCompanionEntryTo(2); // PC 0x646637
        m_Sets[0]->m_Transitions[0].Init(names, 0, 1, "/Movement/Walk/Start", 0.0f, 1.0f); // PC 0x64665c
        m_Sets[0]->m_Transitions[0].SetManualAnimStart(0.416666657f); // PC 0x646663
        m_Sets[0]->m_Transitions[1].Init(names, 1, 0, "/Movement/Walk/Stop_Right", 0.0f, 1.0f); // PC 0x64668a
        m_Sets[0]->m_Transitions[1].SetBlendIn(0.5f); // PC 0x646691
        m_Sets[0]->m_Transitions[1].SetMirrored(true); // PC 0x646698
        m_Sets[0]->m_Transitions[2].Init(names, 1, 0, "/Movement/Walk/Stop_Right", 0.0f, 1.0f); // PC 0x6466b8
        m_Sets[0]->m_Transitions[3].Init(names, 1, 1, "/Movement/Walk/WalkTurn180", backwardLeft); // PC 0x6466d6
        m_Sets[0]->m_Transitions[4].Init(names, 1, 1, "/Movement/Walk/WalkTurn180", backwardRight); // PC 0x646700
        m_Sets[0]->m_Transitions[4].SetBlendOut(1.0f, 0.5f); // PC 0x646707
        m_Sets[0]->m_Transitions[4].SetMirrored(true); // PC 0x64670e
        m_Sets[0]->m_Transitions[5].Init(names, 0, 2, "/Movement/Run/Start", 0.0f, 1.0f); // PC 0x646735
        m_Sets[0]->m_Transitions[5].SetBlendOut(0.319999993f, 0.0f); // PC 0x64673c
        m_Sets[0]->m_Transitions[6].Init(names, 0, 2, "/Movement/Run/Start_Left", left); // PC 0x646764
        m_Sets[0]->m_Transitions[6].SetBlendOut(0.565217376f, 0.5f); // PC 0x64676b
        m_Sets[0]->m_Transitions[7].Init(names, 0, 2, "/Movement/Run/Start_Right", right); // PC 0x646789
        m_Sets[0]->m_Transitions[8].Init(names, 0, 2, "/Movement/Run/Start_Backward", backwardLeft); // PC 0x6467b1
        m_Sets[0]->m_Transitions[8].SetBlendOut(0.653846145f, 0.5f); // PC 0x6467b8
        m_Sets[0]->m_Transitions[9].Init(names, 0, 2, "/Movement/Run/Start_Backward", backwardRight); // PC 0x6467df
        m_Sets[0]->m_Transitions[9].SetBlendOut(0.653846145f, 0.0f); // PC 0x6467e6
        m_Sets[0]->m_Transitions[9].SetMirrored(true); // PC 0x6467ed
        m_Sets[0]->m_Transitions[10].Init(names, 2, 0, "/Movement/Run/Stop", 0.0f, 1.0f); // PC 0x64680d
        m_Sets[0]->m_Transitions[11].Init(names, 2, 0, "/Movement/Run/Stop", 0.0f, 1.0f); // PC 0x64682f
        m_Sets[0]->m_Transitions[11].SetMirrored(true); // PC 0x646836
        m_Sets[0]->m_Transitions[12].Init(names, 2, 0, "/Movement/Run/Stop_Right", 0.0f, 1.0f); // PC 0x64685d
        m_Sets[0]->m_Transitions[12].SetBlendIn(0.5f); // PC 0x646864
        m_Sets[0]->m_Transitions[12].SetMirrored(true); // PC 0x64686b
        m_Sets[0]->m_Transitions[13].Init(names, 2, 0, "/Movement/Run/Stop_Right", 0.0f, 1.0f); // PC 0x64688b
        m_Sets[0]->m_Transitions[14].Init(names, 2, 2, "/Movement/Run/Turn_180", backwardLeft); // PC 0x6468b5
        m_Sets[0]->m_Transitions[14].SetBlendOut(1.0f, 0.5f); // PC 0x6468bc
        m_Sets[0]->m_Transitions[14].SetMirrored(true); // PC 0x6468c3
        m_Sets[0]->m_Transitions[15].Init(names, 2, 2, "/Movement/Run/Turn_180", backwardRight); // PC 0x6468e1
        m_Sets[0]->m_Transitions[16].Init(names, 1, 2, "/Movement/Run/Turn_180", backwardLeft); // PC 0x64690b
        m_Sets[0]->m_Transitions[16].SetBlendOut(1.0f, 0.5f); // PC 0x646912
        m_Sets[0]->m_Transitions[16].SetMirrored(true); // PC 0x646919
        m_Sets[0]->m_Transitions[17].Init(names, 1, 2, "/Movement/Run/Turn_180", backwardRight); // PC 0x646937
        m_Sets[0]->SetOpenDoorAnim(names, "/UpperBody/Open_Door"); // PC 0x646948
        m_Sets[0]->SetOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door"); // PC 0x646959
        m_Sets[0]->SetRunOpenDoorAnim(names, "/UpperBody/UB_Open_Door_Run"); // PC 0x64696a
        m_Sets[0]->SetRunOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door_Run"); // PC 0x64697b
        m_Sets[0]->m_iEntries = 7; // PC 0x646984
        m_Sets[0]->m_iTransitions = 18; // PC 0x64698a
        m_Sets[0]->m_DefaultState = 1; // PC 0x646991
        m_Sets[0]->m_fTurnSpeed = 8.0f; // PC 0x646998
        m_Sets[3]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 10000.0f, "/Movement/Stand"); // PC 0x6469ba
        m_Sets[3]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 10000.0f, "/Movement/Walk"); // PC 0x6469da
        m_Sets[3]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 10000.0f, "/Movement/Run"); // PC 0x6469fa
        m_Sets[3]->m_AccelerationFactor = 3.0f; // PC 0x646a12
        m_Sets[3]->m_DecelerationFactor = 3.0f; // PC 0x646a15
        m_Sets[3]->m_iEntries = 3; // PC 0x646a18
        m_Sets[3]->m_iTransitions = 0; // PC 0x646a1f
        m_Sets[3]->m_DefaultState = 2; // PC 0x646a26
        m_Sets[3]->m_fTurnSpeed = 12.0f; // PC 0x646a2d
        m_Sets[4]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Stand_Relaxed"); // PC 0x646a45
        m_Sets[4]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk_Forward"); // PC 0x646a65
        m_Sets[4]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run_Forward"); // PC 0x646a85
        m_Sets[4]->m_iEntries = 3; // PC 0x646a98
        m_Sets[4]->m_iTransitions = 0; // PC 0x646a9f
        m_Sets[4]->m_DefaultState = 2; // PC 0x646aa6
        m_Sets[4]->m_fTurnSpeed = 20.0f; // PC 0x646aad
        m_Sets[4]->m_AccelerationFactor = 1.0f; // PC 0x646ab4
        m_Sets[4]->m_DecelerationFactor = 2.0f; // PC 0x646abb
        m_Sets[1]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x646ad3
        m_Sets[1]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Escort_Patient"); // PC 0x646af3
        m_Sets[1]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Up"); // PC 0x646b17
        m_Sets[1]->m_Entries[2].SetFlags(1); // PC 0x646b1e
        m_Sets[1]->m_Entries[2].SetCompanionEntryTo(1); // PC 0x646b25
        m_Sets[1]->m_Entries[3].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Down"); // PC 0x646b4c
        m_Sets[1]->m_Entries[3].SetFlags(2); // PC 0x646b53
        m_Sets[1]->m_Entries[3].SetCompanionEntryTo(1); // PC 0x646b5a
        m_Sets[1]->m_Transitions[0].Init(names, 0, 1, "/Movement/Walk/Escort_Start", 0.0f, 1.0f); // PC 0x646b7a
        m_Sets[1]->m_Transitions[1].Init(names, 1, 0, "/Movement/Walk/Escort_Stop", 0.0f, 1.0f); // PC 0x646b9a
        m_Sets[1]->SetOpenDoorAnim(names, "/UpperBody/Open_Door"); // PC 0x646bab
        m_Sets[1]->SetOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door"); // PC 0x646bbc
        m_Sets[1]->SetRunOpenDoorAnim(names, "/UpperBody/UB_Open_Door_Run"); // PC 0x646bcd
        m_Sets[1]->SetRunOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door_Run"); // PC 0x646bde
        m_Sets[1]->m_iEntries = 4; // PC 0x646be3
        m_Sets[1]->m_iTransitions = 2; // PC 0x646bea
        m_Sets[1]->m_DefaultState = 1; // PC 0x646bf1
        m_Sets[1]->m_fTurnSpeed = 8.0f; // PC 0x646bf8
        m_Sets[2]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Drunk/Stand"); // PC 0x646c1e
        m_Sets[2]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Drunk/Walk"); // PC 0x646c3e
        m_Sets[2]->m_Transitions[0].Init(names, 0, 1, "/Drunk/Start", 0.0f, 1.0f); // PC 0x646c5e
        m_Sets[2]->SetOpenDoorAnim(names, "/UpperBody/Open_Door"); // PC 0x646c6f
        m_Sets[2]->SetOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door"); // PC 0x646c80
        m_Sets[2]->SetRunOpenDoorAnim(names, "/UpperBody/UB_Open_Door_Run"); // PC 0x646c91
        m_Sets[2]->SetRunOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door_Run"); // PC 0x646ca2
        m_Sets[2]->m_iEntries = 2; // PC 0x646cba
        m_Sets[2]->m_iTransitions = 1; // PC 0x646cc1
        m_Sets[2]->m_DefaultState = 1; // PC 0x646cc4
        m_Sets[2]->m_fTurnSpeed = 8.0f; // PC 0x646cc7
        m_Sets[5]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Drag/Ambient"); // PC 0x646cdf
        m_Sets[5]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Drag/Forward"); // PC 0x646cff
        m_Sets[5]->m_iEntries = 2; // PC 0x646d1f
        m_Sets[5]->m_iTransitions = 0; // PC 0x646d26
        m_Sets[5]->m_DefaultState = 1; // PC 0x646d2d
        m_Sets[5]->m_fTurnSpeed = 8.0f; // PC 0x646d34
        m_Sets[6]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x646d3b
        m_Sets[6]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Forward"); // PC 0x646d5b
        m_Sets[6]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special_Walk_Run/Run_Forward"); // PC 0x646d7b
        m_Sets[6]->m_Entries[3].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Up"); // PC 0x646da5
        m_Sets[6]->m_Entries[3].SetFlags(1); // PC 0x646dac
        m_Sets[6]->m_Entries[3].SetCompanionEntryTo(1); // PC 0x646db3
        m_Sets[6]->m_Entries[4].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Down"); // PC 0x646dd9
        m_Sets[6]->m_Entries[4].SetFlags(2); // PC 0x646de0
        m_Sets[6]->m_Entries[4].SetCompanionEntryTo(1); // PC 0x646de7
        m_Sets[6]->m_Entries[5].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Up"); // PC 0x646e0d
        m_Sets[6]->m_Entries[5].SetFlags(1); // PC 0x646e14
        m_Sets[6]->m_Entries[5].SetCompanionEntryTo(2); // PC 0x646e1b
        m_Sets[6]->m_Entries[6].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Down"); // PC 0x646e42
        m_Sets[6]->m_Entries[6].SetFlags(2); // PC 0x646e49
        m_Sets[6]->m_Entries[6].SetCompanionEntryTo(2); // PC 0x646e50
        m_Sets[6]->m_Transitions[0].Init(names, 0, 1, "/_Special_Walk_Run/Run_Start", 0.0f, 1.0f); // PC 0x646e6f
        m_Sets[6]->m_Transitions[1].Init(names, 2, 0, "/_Special_Walk_Run/Run_Stop_Right", 0.0f, 1.0f); // PC 0x646e95
        m_Sets[6]->m_Transitions[1].SetBlendIn(0.5f); // PC 0x646e9c
        m_Sets[6]->m_Transitions[1].SetMirrored(true); // PC 0x646ea3
        m_Sets[6]->m_Transitions[2].Init(names, 2, 0, "/_Special_Walk_Run/Run_Stop_Right", 0.0f, 1.0f); // PC 0x646ec3
        m_Sets[6]->SetOpenDoorAnim(names, "/UpperBody/Open_Door"); // PC 0x646ed4
        m_Sets[6]->SetOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door"); // PC 0x646ee5
        m_Sets[6]->SetRunOpenDoorAnim(names, "/UpperBody/UB_Open_Door_Run"); // PC 0x646ef6
        m_Sets[6]->SetRunOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door_Run"); // PC 0x646f07
        m_Sets[6]->m_iEntries = 7; // PC 0x646f27
        m_Sets[6]->m_iTransitions = 3; // PC 0x646f2d
        m_Sets[6]->m_DefaultState = 1; // PC 0x646f34
        m_Sets[6]->m_fTurnSpeed = 12.0f; // PC 0x646f37
        m_Sets[7]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x646f3e
        m_Sets[7]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special_Walk_Run/Walk_Forward"); // PC 0x646f5e
        m_Sets[7]->m_Entries[2].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special_Walk_Run/Run_Forward"); // PC 0x646f7e
        m_Sets[7]->m_Entries[3].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Up"); // PC 0x646fa3
        m_Sets[7]->m_Entries[3].SetFlags(1); // PC 0x646faa
        m_Sets[7]->m_Entries[3].SetCompanionEntryTo(1); // PC 0x646fb1
        m_Sets[7]->m_Entries[4].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Walk/Stairs_Down"); // PC 0x646fd7
        m_Sets[7]->m_Entries[4].SetFlags(2); // PC 0x646fde
        m_Sets[7]->m_Entries[4].SetCompanionEntryTo(1); // PC 0x646fe5
        m_Sets[7]->m_Entries[5].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Up"); // PC 0x64700b
        m_Sets[7]->m_Entries[5].SetFlags(1); // PC 0x647012
        m_Sets[7]->m_Entries[5].SetCompanionEntryTo(2); // PC 0x647019
        m_Sets[7]->m_Entries[6].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Run/Stairs_Down"); // PC 0x647040
        m_Sets[7]->m_Entries[6].SetFlags(2); // PC 0x647047
        m_Sets[7]->m_Entries[6].SetCompanionEntryTo(2); // PC 0x64704e
        m_Sets[7]->m_Transitions[0].Init(names, 0, 1, "/_Special_Walk_Run/Walk_Start", 0.0f, 1.0f); // PC 0x64706d
        m_Sets[7]->m_Transitions[1].Init(names, 1, 0, "/_Special_Walk_Run/Walk_Stop", 0.0f, 1.0f); // PC 0x64708c
        m_Sets[7]->m_Transitions[2].Init(names, 1, 0, "/_Special_Walk_Run/Walk_Stop", 0.0f, 1.0f); // PC 0x6470ac
        m_Sets[7]->m_Transitions[2].SetMirrored(true); // PC 0x6470b3
        m_Sets[7]->SetOpenDoorAnim(names, "/UpperBody/Open_Door"); // PC 0x6470c4
        m_Sets[7]->SetOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door"); // PC 0x6470d5
        m_Sets[7]->SetRunOpenDoorAnim(names, "/UpperBody/UB_Open_Door_Run"); // PC 0x6470e6
        m_Sets[7]->SetRunOpenDoubleDoorAnim(names, "/UpperBody/UB_Open_2_Door_Run"); // PC 0x6470f7
        m_Sets[7]->m_iEntries = 7; // PC 0x647105
        m_Sets[7]->m_iTransitions = 3; // PC 0x64710b
        m_Sets[7]->m_DefaultState = 1; // PC 0x647112
        m_Sets[7]->m_fTurnSpeed = 12.0f; // PC 0x647115
        std::memcpy(m_Sets[8], m_Sets[0], sizeof(ZSet)); // PC 0x647131
        m_Sets[8]->m_Transitions[0].Init(names, 0, 1, "/_Special/TouristGuideWalk", 0.0f, 1.0f); // PC 0x64713a
        m_Sets[9]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Sneak/Ambient"); // PC 0x64715c
        m_Sets[9]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Sneak/Forward"); // PC 0x64717a
        m_Sets[9]->m_iEntries = 2; // PC 0x647190
        m_Sets[9]->m_iTransitions = 0; // PC 0x647196
        m_Sets[9]->m_DefaultState = 1; // PC 0x647199
        m_Sets[9]->m_fTurnSpeed = 8.0f; // PC 0x64719c
        m_Sets[10]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x6471b0
        m_Sets[10]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special/Barrell_WalkForward"); // PC 0x6471ce
        m_Sets[10]->m_Transitions[0].Init(names, 0, 1, "/_Special/Barrell_Start", 0.0f, 1.0f); // PC 0x6471eb
        m_Sets[10]->m_Transitions[1].Init(names, 1, 0, "/_Special/Barrell_Stop", 0.0f, 1.0f); // PC 0x647208
        m_Sets[10]->m_iEntries = 2; // PC 0x647219
        m_Sets[10]->m_iTransitions = 2; // PC 0x64721f
        m_Sets[10]->m_DefaultState = 1; // PC 0x647226
        m_Sets[10]->m_fTurnSpeed = 12.0f; // PC 0x647229
        m_Sets[11]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x647241
        m_Sets[11]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special_Walk_Run/Walk_Forward"); // PC 0x64725f
        m_Sets[11]->m_Transitions[0].Init(names, 0, 1, "/_Special_Walk_Run/Walk_Start", 0.0f, 1.0f); // PC 0x64727c
        m_Sets[11]->m_iEntries = 2; // PC 0x64728d
        m_Sets[11]->m_iTransitions = 1; // PC 0x647293
        m_Sets[11]->m_DefaultState = 1; // PC 0x647296
        m_Sets[11]->m_fTurnSpeed = 8.0f; // PC 0x647299
        m_Sets[12]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x6472ad
        m_Sets[12]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special/Cart_Wheel_Left"); // PC 0x6472d1
        m_Sets[12]->m_Entries[1].SeekFullMoveCycles(true); // PC 0x6472d8
        m_Sets[12]->m_Entries[1].SetCycleCorrectionSpeed(0.5f); // PC 0x6472df
        m_Sets[12]->m_iEntries = 2; // PC 0x6472f0
        m_Sets[12]->m_iTransitions = 0; // PC 0x6472f6
        m_Sets[12]->m_DefaultState = 1; // PC 0x6472f9
        m_Sets[12]->m_fTurnSpeed = 8.0f; // PC 0x6472fc
        m_Sets[13]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x647310
        m_Sets[13]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special/Cart_Wheel_Right"); // PC 0x647334
        m_Sets[13]->m_Entries[1].SeekFullMoveCycles(true); // PC 0x64733b
        m_Sets[13]->m_Entries[1].SetCycleCorrectionSpeed(0.5f); // PC 0x647342
        m_Sets[13]->m_iEntries = 2; // PC 0x647353
        m_Sets[13]->m_iTransitions = 0; // PC 0x647359
        m_Sets[13]->m_DefaultState = 1; // PC 0x64735c
        m_Sets[13]->m_fTurnSpeed = 8.0f; // PC 0x64735f
        m_Sets[14]->m_Entries[0].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/Movement/Ambient/Stand_Relaxed"); // PC 0x647373
        m_Sets[14]->m_Entries[1].Init(names, 1.0f, 0.0f, 0.0f, 100000.0f, "/_Special/Run_Forward_Fast"); // PC 0x647391
        m_Sets[14]->m_fTurnSpeed = 8.0f; // PC 0x647396
        m_Sets[14]->m_iEntries = 2; // PC 0x647399
        m_Sets[14]->m_iTransitions = 0; // PC 0x64739f
        m_Sets[14]->m_DefaultState = 1; // PC 0x6473a2

        ZStates::SetState(6, &g_UseDoor); // PC 0x6473A6
        ZStates::SetActionMap(7, 6); // PC 0x6473B0
        ZStates::SetState(7, &g_EnterElevator); // PC 0x6473BA
        ZStates::SetActionMap(8, 7); // PC 0x6473C4
        ZStates::SetState(8, &g_ExitElevator); // PC 0x6473CE
        ZStates::SetActionMap(9, 8); // PC 0x6473D8
        ZStates::SetState(9, &g_TravelInElevator); // PC 0x6473E2
        ZStates::SetActionMap(6, 9); // PC 0x6473EC
    }
}
