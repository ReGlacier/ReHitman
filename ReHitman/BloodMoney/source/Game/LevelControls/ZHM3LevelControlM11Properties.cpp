#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM11.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        using namespace Glacier::RTP;
        using ColiItems = ZHM3Item*[3];
        using ColiActors = ZHM3Actor*[3];
        using ColiLengths = float[3];
#define M11_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM11, Field))};
        // PC chain0x817B68 -> inherited six bindings ->0x80EBCC ...0x80E910.
        M11_PROPERTY(Glacier::ZGEOMREF, Crowd, m_rCrowdController, nullptr, Data_ZGEOMREF, 2)
        M11_PROPERTY(float, KaraokeTime, m_TimeKaraokeStarted, Crowd, Data_float, 2)
        M11_PROPERTY(Glacier::ZGEOMREF, Singer, m_rKaraokeSinger, KaraokeTime, Data_ZGEOMREF, 2)
        M11_PROPERTY(uint32_t, Vocals, m_rKaraokeVocals, Singer, Data_uint, 2)
        M11_PROPERTY(bool, Projector, m_bProjectorRunning, Vocals, Data_bool, 2)
        M11_PROPERTY(Glacier::ZGEOMREF, Spitter, m_rSpittingPerson, Projector, Data_ZGEOMREF, 2)
        M11_PROPERTY(float, BurnTime, m_fTimeBurnArranger, Spitter, Data_float, 2)
        M11_PROPERTY(bool, Burning, m_bBurnArranger, BurnTime, Data_bool, 2)
        M11_PROPERTY(float, WaterPollTime, m_fWaterBoxSendTime, Burning, Data_float, 2)
        M11_PROPERTY(float, NoDamageTime, m_fTimeNoDamage, WaterPollTime, Data_float, 2)
        M11_PROPERTY(ColiLengths, Lengths, m_fColiCheckLength, NoDamageTime, Data_float_3, 2)
        M11_PROPERTY(ColiActors, Actors, m_pColiCheckActor, Lengths, Data_ZHM3Actor_ptr_3, 2)
        M11_PROPERTY(ColiItems, ItemsToCheck, m_pColiCheckItem, Actors, Data_ZHM3Item_ptr_3, 2)
        M11_PROPERTY(ZHM3Actor*, Angel, m_pAngel, ItemsToCheck, Data_ZHM3Actor_ptr, 2)
        M11_PROPERTY(ZHM3Actor*, Arranger, m_pArranger, Angel, Data_ZHM3Actor_ptr, 2)
        M11_PROPERTY(bool, AngelCheck, m_bColiCheckAngel, Arranger, Data_bool, 2)
        M11_PROPERTY(bool, ArrangerCheck, m_bColiCheckArranger, AngelCheck, Data_bool, 2)
        M11_PROPERTY(bool, VoicePlaying, m_bKaraokeVoicePlaying, ArrangerCheck, Data_bool, 2)
        M11_PROPERTY(bool, KaraokePlaying, m_bKaraokeMusicPlaying, VoicePlaying, Data_bool, 2)
        M11_PROPERTY(Glacier::ZGEOMREF, ValidPosition, m_rHackValidHitmanPos, KaraokePlaying, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, KaraokeVoice, m_rKaraokeVoice, ValidPosition, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, KaraokeMusic, m_rKaraokeMusic, KaraokeVoice, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, HellMusic, m_rHellMusic, KaraokeMusic, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, HeavenMusic, m_rHeavenMusic, HellMusic, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, WaterBox, m_rWaterBox, HeavenMusic, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, Shark, m_rEatingShark, WaterBox, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, FilmBottom, m_rProjectorFilmRollBotto, Shark, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, FilmTop, m_rProjectorFilmRollTop, FilmBottom, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, SpitDrink, m_rSpitDrink, FilmTop, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::REFTAB, BurnEmitters, m_lBurn, SpitDrink, Data_REFTAB, 1)
        M11_PROPERTY(Glacier::REFTAB, PukeEmitters, m_lPuke, BurnEmitters, Data_REFTAB, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, Sword3, m_rArrangerSword3, PukeEmitters, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, Sword1, m_rArrangerSword1, Sword3, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, PartyArranger, m_rPartyGirlArranger, Sword1, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, BarfingGuy, m_rBarfingGuy, PartyArranger, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::REFTAB, NoDisarm, m_lNoDisarm, BarfingGuy, Data_REFTAB, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, NoDisarm, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M11_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M11_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M11_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M11_PROPERTY(Glacier::REFTAB32, BeginningItems, m_BeginningItems, Clothes, Data_REFTAB32, 1)
#undef M11_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM11, ZBoxPrimitive, LevelControlM11, 0x130, 1, 0x80EBE0, BeginningItems, ZHM3LevelControl);
}
