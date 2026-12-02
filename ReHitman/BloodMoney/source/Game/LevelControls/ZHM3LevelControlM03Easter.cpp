#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM03.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/IK/ZLNKOBJ.h>

namespace Hitman
{
    namespace
    {
        void Attach(Glacier::ZLNKOBJ* rat, Glacier::ZGEOM* object, unsigned bone, Glacier::ZVector3 offset,
            unsigned axis, float angle, unsigned secondAxis = 0, float secondAngle = 0.0f)
        {
            Glacier::ZMat3x3 matrix, rotation;
            Glacier::ZVector3 position{};
            Glacier::mreset(matrix.data);
            rat->GetBoneMatPos(&matrix, &position, bone);
            Glacier::vmmul(offset, matrix.data);
            position += offset;
            rat->GetRootMatPos(matrix, position);
            Glacier::mrotaxis(rotation.data, angle, matrix.data[axis], matrix.data[axis + 1], matrix.data[axis + 2]);
            Glacier::mmmul(matrix.data, rotation.data);
            if (secondAngle != 0.0f)
            {
                Glacier::mrotaxis(rotation.data, secondAngle, matrix.data[secondAxis], matrix.data[secondAxis + 1], matrix.data[secondAxis + 2]);
                Glacier::mmmul(matrix.data, rotation.data);
            }
            object->SetRootTM(matrix, position);
        }
        void AttachList(Glacier::REFTAB& rats, Glacier::REFTAB& props, unsigned bone, Glacier::ZVector3 offset,
            unsigned axis, float angle, unsigned secondAxis = 0, float secondAngle = 0.0f)
        {
            for (int i = 0; i < rats.Count(); ++i)
            {
                const auto ratRef = rats.GetRefNr(i);
                if (i < props.Count())
                {
                    const auto propRef = props.GetRefNr(i);
                    auto* rat = static_cast<Glacier::ZLNKOBJ*>(Glacier::ZGEOM::RefToPtr(ratRef));
                    auto* prop = Glacier::ZGEOM::RefToPtr(propRef);
                    if (rat && prop) Attach(rat, prop, bone, offset, axis, angle, secondAxis, secondAngle);
                }
            }
        }
    }
    void ZHM3LevelControlM03::Easter()
    {
        // PC0x6B8ED0: preserve separate loops and all bone-specific offsets/rotation order.
        if (!m_bHitmanInRatRoom) return;
        for (int i = 0, glove = 1; i < m_rtFightRats.Count(); ++i, glove += 2)
        {
            const auto ratRef = m_rtFightRats.GetRefNr(i);
            if (glove < m_rtFightRatsGloves.Count())
            {
                const auto leftRef = m_rtFightRatsGloves.GetRefNr(glove - 1);
                const auto rightRef = m_rtFightRatsGloves.GetRefNr(glove);
                auto* rat = static_cast<Glacier::ZLNKOBJ*>(Glacier::ZGEOM::RefToPtr(ratRef));
                auto* left = Glacier::ZGEOM::RefToPtr(leftRef);
                auto* right = Glacier::ZGEOM::RefToPtr(rightRef);
                if (rat && left && right)
                {
                    Attach(rat, left, 20, {0.0f, 0.0f, 3.0f}, 3, 90.0f);
                    Attach(rat, right, 25, {0.75f, 1.0f, 3.0f}, 3, 90.0f);
                }
            }
        }
        AttachList(m_rtPokerRats, m_rtPokerRatsCards, 25, {0.0f, 4.5f, -3.0f}, 3, 90.0f, 6, -90.0f);
        AttachList(m_rtPokerRats, m_rtPokerRatsHats, 7, {6.0f, 0.0f, -2.0f}, 6, -90.0f, 0, -30.0f);
        AttachList(m_rtPokerRats, m_rtPokerRatsCigars, 7, {5.0f, -3.0f, -1.0f}, 0, -75.0f);
        AttachList(m_rtWaitressRats, m_rtWaitressRatsTrays, 25, {2.5f, 0.0f, 3.0f}, 3, 90.0f);
    }
    void ZHM3LevelControlM03::MakeEasterDynamic(bool enabled)
    {
        // PC0x6B9BC0: only accessory lists, and only geoms whose dynamic flag differs.
        Glacier::REFTAB* lists[]{&m_rtFightRatsGloves, &m_rtPokerRatsCards, &m_rtPokerRatsHats,
            &m_rtPokerRatsCigars, &m_rtWaitressRatsTrays};
        for (auto* list : lists)
        {
            Glacier::RefRun run;
            list->RunInitNxtRef(&run);
            for (auto reference = list->RunNxtRef(&run); run; reference = list->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(reference);
                if (((geom->m_baseGeom->m_lControl & 0x40000u) != 0) != enabled) geom->MakeDynamic(enabled);
            }
        }
    }
}
