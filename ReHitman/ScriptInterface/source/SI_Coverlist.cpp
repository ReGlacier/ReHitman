#include <SI/SI_Coverlist.h>
#include <BloodMoney/Background/ZHM3CoverList.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    RE_VERIFY_SIZE(sCover, 0x24);
    RE_VERIFY_OFFSET(sCover, indx, 0x20);

    namespace
    {
        Hitman::ZHM3CoverList* GetCoverList(ZREF reference)
        {
            return static_cast<Hitman::ZHM3CoverList*>(ZEventBase::RefToPtr(reference));
        }
    }
    void Coverlist__Releasecover(ZREF rCoverList, sCover& cover)
    {
        if (cover.indx != -1)
        {
            if (auto* list = GetCoverList(rCoverList))
            {
                list->ReleaseCover(cover.indx);
                cover.indx = -1;
            }
        }
    }

    // PC 0x6A9E20: sCover is returned through a hidden first result pointer.
    sCover Coverlist__Checkcoverfrompos(ZREF rCoverList, ZREF rCover, v3 position, float distance, eDirection direction)
    {
        sCover cover;
        cover.indx = -1;
        if (auto* list = GetCoverList(rCoverList))
            cover.indx = list->GetBestCoverIndx(rCover, position, distance, direction, nullptr);
        return cover;
    }

    sCover Coverlist__Getbestcoverfrompos(ZREF rCoverList, ZREF rCover, v3 position, float distance, eDirection direction)
    {
        sCover cover;
        cover.indx = -1;
        if (auto* list = GetCoverList(rCoverList))
        {
            cover.indx = list->GetBestCoverIndx(rCover, position, distance, direction, nullptr);
            if (cover.indx != -1)
                list->OccupyCover(cover.indx, rCover, 0);
        }
        return cover;
    }

    sCover Coverlist__Getbestcover(ZREF rCoverList, ZREF rCover, ZREF rPosition, float distance, eDirection direction)
    {
        sCover cover;
        cover.indx = -1;
        if (auto* list = GetCoverList(rCoverList))
            cover.indx = list->GetBestCoverIndx(rCover, rPosition, distance, direction);
        return cover;
    }

    int Coverlist__Getcoverindexesaroundpos(ZREF rCoverList, v3 position, float distance, int maxCount, int& coverIndex)
    {
        auto* list = GetCoverList(rCoverList);
        return list ? list->getCoversIndexesAroundPos(position, distance, maxCount, &coverIndex) : 0;
    }

    sCover Coverlist__Getpisscover(ZREF rCoverList, ZREF rCover, float distance)
    {
        sCover cover;
        cover.indx = -1;
        if (auto* list = GetCoverList(rCoverList))
            cover.indx = list->GetPissCoverIndx(rCover, distance);
        return cover;
    }

    void Coverlist__Getpissposdir(ZREF rCoverList, ZREF rCover, sCover& cover)
    {
        ZASSERT(cover.indx != -1);
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetPissPosDir(rCover, cover);
    }

    void Coverlist__Getcoverposdir(ZREF rCoverList, sCover& cover)
    {
        ZASSERT(cover.indx != -1);
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetCoverPosDir(cover, nullptr);
    }

    void Coverlist__Getcoverposdir_Pos(ZREF rCoverList, sCover& cover, v3 position)
    {
        ZASSERT(cover.indx != -1);
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetCoverPosDir(cover, &position);
    }

    // PC 0x6AA110 returns three DWORDs through the hidden result pointer; the third ZREF is unused.
    v3 Coverlist__Getcoverposition(ZREF rCoverList, int coverIndex, ZREF, v3 position)
    {
        sCover cover;
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(coverIndex))
                point->GetCoverPosDir(cover, &position);
        return cover.position;
    }

    void Coverlist__Getshootposdir(ZREF rCoverList, sCover& cover, bool alternate)
    {
        ZASSERT(cover.indx != -1);
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetShootPosDir(cover, nullptr, alternate);
    }

    void Coverlist__Getshootposdir_Pos(ZREF rCoverList, sCover& cover, v3 position, bool alternate)
    {
        ZASSERT(cover.indx != -1);
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetShootPosDir(cover, &position, alternate);
    }

    // PC 0x6AA220 initializes the returned vector from the second vector argument.
    v3 Coverlist__Getintermediateposition(ZREF rCoverList, sCover cover, v3 position, v3 target, float distance)
    {
        ZASSERT(cover.indx != -1);
        v3 result = target;
        if (auto* list = GetCoverList(rCoverList))
            if (auto* point = list->GetCoverPoint(cover.indx))
                point->GetIntermediatePos(position, target, distance, result);
        return result;
    }
}
