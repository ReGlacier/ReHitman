#include <BloodMoney/Game/ZNotorietyPapers.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC factory 0x6ADBA0 constructs only the event base before InitBaseConRout.
    // Keep event-arena metadata intact instead of value-initializing the object.
    ZNotorietyPapers::ZNotorietyPapers()
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZNotorietyPapers::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x6AD2E0
        return Info;
    }

    void ZNotorietyPapers::PostInit2()
    {
        // VERIFIED WITH PC AT 0x6AD930
        ZASSERT(m_pBaseGeom);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZGROUP>())
        {
            auto* group = static_cast<Glacier::ZGROUP*>(GetGeom());
            if (group)
            {
                const auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                uint32_t level = game->m_LevelLinking.GetNotoriety() / 10u;
                if (level >= 10u)
                    level = 9u;
                const uint32_t visibleIndex = level - 1u;
                uint32_t index = 0;
                for (auto* child = group->FirstChild(); child; child = child->Next())
                    child->HideRecursive(index++ != visibleIndex);
            }
        }
        Remove();
    }

    DEFINE_ROUT_CLASS_NAMED(ZNotorietyPapers, ZGEOM, NotorietyPapers, 0, 0,
        0x00812EA8, nullptr, Glacier::ZEventBase, nullptr);
}
