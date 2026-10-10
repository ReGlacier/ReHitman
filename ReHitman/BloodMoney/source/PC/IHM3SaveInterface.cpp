#include <BloodMoney/PC/IHM3SaveInterface.h>

namespace Hitman
{
    SProfileInfo::SProfileInfo()
        : iProfileId(0)
        , bCorrupt(false)
    {
    }

    SProfileInfo::SProfileInfo(const SProfileInfo& copy)
        : sProfileName(copy.sProfileName)
        , iProfileId(copy.iProfileId)
        , bCorrupt(copy.bCorrupt)
    {
    }

    bool SProfileInfo::operator==(const SProfileInfo& rhs) const
    {
        return sProfileName == rhs.sProfileName;
    }

    SGameInfo::SGameInfo()
        : iLevelNum(-1)
        , iSaveSlot(0)
        , iFileTime(0)
        , bEmpty(true)
    {
    }

    SGameInfo::SGameInfo(const SGameInfo& copy)
        : iLevelNum(copy.iLevelNum)
        , iSaveSlot(copy.iSaveSlot)
        , iFileTime(copy.iFileTime)
        , bEmpty(copy.bEmpty)
    {
    }

    bool SGameInfo::operator==(const SGameInfo& rhs) const
    {
        return iSaveSlot == rhs.iSaveSlot;
    }
}
