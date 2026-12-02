#include <BloodMoney/Game/ZWantedPoster.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZWantedPoster::ZWantedPoster(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZWantedPoster::GetProperties() const { return Info; }
    uint32_t ZWantedPoster::GetObjectId() const { return m_Id; }
    void ZWantedPoster::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZWantedPoster::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x5DDE40.
    void ZWantedPoster::ClassInit2()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        Glacier::ZVector3 point;
        Glacier::vaddscalar(point, position, matrix.YAxis(), 50.0f);
        Glacier::vaddscalar(point, point, matrix.ZAxis(), -100.0f);
        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        bool mapped = pathfinder->MapLocation(point, m_Location);
        if (!mapped)
        {
            Glacier::vaddscalar(point, point, matrix.ZAxis(), -50.0f);
            mapped = pathfinder->MapLocation(point, m_Location);
        }
        if (mapped)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_WantedPosts.Add(GetRef());
    }

    // PC's property table is anonymous and has no own properties.

    STATIC_CLASS_VAR_IMPL(ZWantedPoster, const char*, FactoryName, 0x78D5AC, "ZWantedPoster");
    STATIC_CLASS_VAR_IMPL(ZWantedPoster, Glacier::RTP::ZPropertyInfo, Info, 0x812C6C,
        (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZWantedPoster, 0x9B08F0, 0x9B08F4);
    REGISTER_GLACIER_GEOM_CLASS(ZWantedPoster, ZSTDOBJ, 0x20045Du, 0x9B0940);
}
