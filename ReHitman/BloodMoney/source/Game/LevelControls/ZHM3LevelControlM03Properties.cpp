#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM03.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        using namespace Glacier::RTP;
#define M03_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM03, Field))};
        M03_PROPERTY(char, BombNumber, m_iBombAddedToHitmanGeomNumbe, nullptr, Data_char, 2)
        M03_PROPERTY(bool, RatRoom, m_bHitmanInRatRoom, BombNumber, Data_bool, 2)
        M03_PROPERTY(bool, IgnoreWeapons, m_bIgnoreWeapons, RatRoom, Data_bool, 2)
        M03_PROPERTY(Glacier::ZGEOM*, Flash, m_pCameraFlash, IgnoreWeapons, Data_ZGEOM_ptr, 2)
        M03_PROPERTY(Glacier::ZGEOM*, Camera, m_pCamera, Flash, Data_ZGEOM_ptr, 2)
        M03_PROPERTY(Glacier::ZGEOMREF, Ambassador, m_rAmbassador, Camera, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, Singer, m_rOperaSinger, Ambassador, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::REFTAB, Trays, m_rtWaitressRatsTrays, Singer, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, Waitresses, m_rtWaitressRats, Trays, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, Cigars, m_rtPokerRatsCigars, Waitresses, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, Hats, m_rtPokerRatsHats, Cigars, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, Cards, m_rtPokerRatsCards, Hats, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, PokerRats, m_rtPokerRats, Cards, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, Gloves, m_rtFightRatsGloves, PokerRats, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::REFTAB, FightRats, m_rtFightRats, Gloves, Data_REFTAB, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, BombBox2, m_rBoxHitmanBomb2, FightRats, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, BombBox1, m_rBoxHitmanBomb1, BombBox2, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, Clothes, m_rMauserClothes, BombBox1, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, Debris, m_rChandelierDebris, Clothes, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, Debris, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M03_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M03_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M03_PROPERTY(Glacier::REFTAB32, BaseClothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M03_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, BaseClothes, Data_REFTAB32, 1)
#undef M03_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM03, ZBoxPrimitive, LevelControlM03, 0x130, 1, 0x80A4E4, Items, ZHM3LevelControl);
}
