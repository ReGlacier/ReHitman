#pragma once

// Golden data decoded from captured hyper PC instructions, not the ported C++.
// Initialize 0x646060; each row records the PC Init call that supplies its name.
namespace Tests::ActorMovesetsPC
{
    struct Set { int Entries, Transitions; float Turn; int Default; float Accel, Decel; };
    inline constexpr Set Sets[] =
    {
        {7, 18, 8.0f, 1, 1.0f, 1.0f}, // set 0
        {4, 2, 8.0f, 1, 1.0f, 1.0f}, // set 1
        {2, 1, 8.0f, 1, 1.0f, 1.0f}, // set 2
        {3, 0, 12.0f, 2, 3.0f, 3.0f}, // set 3
        {3, 0, 20.0f, 2, 1.0f, 2.0f}, // set 4
        {2, 0, 8.0f, 1, 1.0f, 1.0f}, // set 5
        {7, 3, 12.0f, 1, 1.0f, 1.0f}, // set 6
        {7, 3, 12.0f, 1, 1.0f, 1.0f}, // set 7
        {7, 18, 8.0f, 1, 1.0f, 1.0f}, // set 8
        {2, 0, 8.0f, 1, 1.0f, 1.0f}, // set 9
        {2, 2, 12.0f, 1, 1.0f, 1.0f}, // set 10
        {2, 1, 8.0f, 1, 1.0f, 1.0f}, // set 11
        {2, 0, 8.0f, 1, 1.0f, 1.0f}, // set 12
        {2, 0, 8.0f, 1, 1.0f, 1.0f}, // set 13
        {2, 0, 8.0f, 1, 1.0f, 1.0f}, // set 14
    };

    struct Entry
    {
        int Set, Slot; const char* Name;
        float DirectionX, DirectionY, MinDistance, MaxDistance;
        int Flags, Companion; bool FullCycles; float Correction;
    };
    inline constexpr Entry Entries[] =
    {
        {0, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646523
        {0, 1, "/Movement/Walk/Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646543
        {0, 2, "/Movement/Run/Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646563
        {0, 3, "/Movement/Walk/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 1, false, 0.05f}, // PC 0x64658a
        {0, 4, "/Movement/Walk/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 1, false, 0.05f}, // PC 0x6465bf
        {0, 5, "/Movement/Run/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 2, false, 0.05f}, // PC 0x6465f4
        {0, 6, "/Movement/Run/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 2, false, 0.05f}, // PC 0x646629
        {1, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646ad3
        {1, 1, "/Movement/Walk/Escort_Patient", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646af3
        {1, 2, "/Movement/Walk/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 1, false, 0.05f}, // PC 0x646b17
        {1, 3, "/Movement/Walk/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 1, false, 0.05f}, // PC 0x646b4c
        {2, 0, "/Drunk/Stand", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646c1e
        {2, 1, "/Drunk/Walk", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646c3e
        {3, 0, "/Movement/Stand", 1.0f, 0.0f, 0.0f, 10000.0f, 0, -1, false, 0.05f}, // PC 0x6469ba
        {3, 1, "/Movement/Walk", 1.0f, 0.0f, 0.0f, 10000.0f, 0, -1, false, 0.05f}, // PC 0x6469da
        {3, 2, "/Movement/Run", 1.0f, 0.0f, 0.0f, 10000.0f, 0, -1, false, 0.05f}, // PC 0x6469fa
        {4, 0, "/Movement/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646a45
        {4, 1, "/Movement/Walk_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646a65
        {4, 2, "/Movement/Run_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646a85
        {5, 0, "/Drag/Ambient", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646cdf
        {5, 1, "/Drag/Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646cff
        {6, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646d3b
        {6, 1, "/Movement/Walk/Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646d5b
        {6, 2, "/_Special_Walk_Run/Run_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646d7b
        {6, 3, "/Movement/Walk/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 1, false, 0.05f}, // PC 0x646da5
        {6, 4, "/Movement/Walk/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 1, false, 0.05f}, // PC 0x646dd9
        {6, 5, "/Movement/Run/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 2, false, 0.05f}, // PC 0x646e0d
        {6, 6, "/Movement/Run/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 2, false, 0.05f}, // PC 0x646e42
        {7, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646f3e
        {7, 1, "/_Special_Walk_Run/Walk_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646f5e
        {7, 2, "/_Special_Walk_Run/Run_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x646f7e
        {7, 3, "/Movement/Walk/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 1, false, 0.05f}, // PC 0x646fa3
        {7, 4, "/Movement/Walk/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 1, false, 0.05f}, // PC 0x646fd7
        {7, 5, "/Movement/Run/Stairs_Up", 1.0f, 0.0f, 0.0f, 100000.0f, 1, 2, false, 0.05f}, // PC 0x64700b
        {7, 6, "/Movement/Run/Stairs_Down", 1.0f, 0.0f, 0.0f, 100000.0f, 2, 2, false, 0.05f}, // PC 0x647040
        {9, 0, "/Sneak/Ambient", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x64715c
        {9, 1, "/Sneak/Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x64717a
        {10, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x6471b0
        {10, 1, "/_Special/Barrell_WalkForward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x6471ce
        {11, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x647241
        {11, 1, "/_Special_Walk_Run/Walk_Forward", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x64725f
        {12, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x6472ad
        {12, 1, "/_Special/Cart_Wheel_Left", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, true, 0.5f}, // PC 0x6472d1
        {13, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x647310
        {13, 1, "/_Special/Cart_Wheel_Right", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, true, 0.5f}, // PC 0x647334
        {14, 0, "/Movement/Ambient/Stand_Relaxed", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x647373
        {14, 1, "/_Special/Run_Forward_Fast", 1.0f, 0.0f, 0.0f, 100000.0f, 0, -1, false, 0.05f}, // PC 0x647391
    };
    static_assert(sizeof(Entries) / sizeof(Entries[0]) == 47);

    struct Transition
    {
        int Set, Slot, From, To; const char* Name;
        float X, Y, BlendIn, BlendOut, ManualStart, EndFrame; bool Mirrored;
    };
    inline constexpr Transition Transitions[] =
    {
        {0, 0, 0, 1, "/Movement/Walk/Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.416666657f, 1.0f, false}, // PC 0x64665c
        {0, 1, 1, 0, "/Movement/Walk/Stop_Right", 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, true}, // PC 0x64668a
        {0, 2, 1, 0, "/Movement/Walk/Stop_Right", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x6466b8
        {0, 3, 1, 1, "/Movement/Walk/WalkTurn180", -9.99999975e-05f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x6466d6
        {0, 4, 1, 1, "/Movement/Walk/WalkTurn180", 9.99999975e-05f, -1.0f, 0.0f, 0.5f, 0.0f, 1.0f, true}, // PC 0x646700
        {0, 5, 0, 2, "/Movement/Run/Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.319999993f, false}, // PC 0x646735
        {0, 6, 0, 2, "/Movement/Run/Start_Left", -1.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.565217376f, false}, // PC 0x646764
        {0, 7, 0, 2, "/Movement/Run/Start_Right", 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646789
        {0, 8, 0, 2, "/Movement/Run/Start_Backward", -9.99999975e-05f, -1.0f, 0.0f, 0.5f, 0.0f, 0.653846145f, false}, // PC 0x6467b1
        {0, 9, 0, 2, "/Movement/Run/Start_Backward", 9.99999975e-05f, -1.0f, 0.0f, 0.0f, 0.0f, 0.653846145f, true}, // PC 0x6467df
        {0, 10, 2, 0, "/Movement/Run/Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64680d
        {0, 11, 2, 0, "/Movement/Run/Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, true}, // PC 0x64682f
        {0, 12, 2, 0, "/Movement/Run/Stop_Right", 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, true}, // PC 0x64685d
        {0, 13, 2, 0, "/Movement/Run/Stop_Right", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64688b
        {0, 14, 2, 2, "/Movement/Run/Turn_180", -9.99999975e-05f, -1.0f, 0.0f, 0.5f, 0.0f, 1.0f, true}, // PC 0x6468b5
        {0, 15, 2, 2, "/Movement/Run/Turn_180", 9.99999975e-05f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x6468e1
        {0, 16, 1, 2, "/Movement/Run/Turn_180", -9.99999975e-05f, -1.0f, 0.0f, 0.5f, 0.0f, 1.0f, true}, // PC 0x64690b
        {0, 17, 1, 2, "/Movement/Run/Turn_180", 9.99999975e-05f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646937
        {1, 0, 0, 1, "/Movement/Walk/Escort_Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646b7a
        {1, 1, 1, 0, "/Movement/Walk/Escort_Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646b9a
        {2, 0, 0, 1, "/Drunk/Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646c5e
        {6, 0, 0, 1, "/_Special_Walk_Run/Run_Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646e6f
        {6, 1, 2, 0, "/_Special_Walk_Run/Run_Stop_Right", 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, true}, // PC 0x646e95
        {6, 2, 2, 0, "/_Special_Walk_Run/Run_Stop_Right", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x646ec3
        {7, 0, 0, 1, "/_Special_Walk_Run/Walk_Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64706d
        {7, 1, 1, 0, "/_Special_Walk_Run/Walk_Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64708c
        {7, 2, 1, 0, "/_Special_Walk_Run/Walk_Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, true}, // PC 0x6470ac
        {8, 0, 0, 1, "/_Special/TouristGuideWalk", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64713a
        {10, 0, 0, 1, "/_Special/Barrell_Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x6471eb
        {10, 1, 1, 0, "/_Special/Barrell_Stop", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x647208
        {11, 0, 0, 1, "/_Special_Walk_Run/Walk_Start", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, false}, // PC 0x64727c
    };
    static_assert(sizeof(Transitions) / sizeof(Transitions[0]) == 31);

    inline constexpr const char* DoorNames[] =
    {
        "/UpperBody/Open_Door",
        "/UpperBody/UB_Open_2_Door",
        "/UpperBody/UB_Open_Door_Run",
        "/UpperBody/UB_Open_2_Door_Run",
    };
}
