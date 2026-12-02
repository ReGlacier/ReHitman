#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHM3AccessoryGeom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    // PC 0x5F65C0: an existing virtual override, not a new slot.
    bool ZHitman3::ChangeMesh(Glacier::ZGROUP* clothes)
    {
        ZASSERT(!IsFirstPersonCamera());
        ZASSERT(clothes->IsDerivedFrom<ZHM3HmAs>());
        m_pCurrentSuit = static_cast<ZHM3HmAs*>(clothes);
        return Glacier::ZLNKOBJ::ChangeMesh(clothes);
    }

    // PC 0x5F6AA0; x86 instructions resolve Hex-Rays' corrupted suit/source locals.
    void ZHitman3::ChangeIntoNewClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* source, bool bloody,
        SAccessoryGeom* accessories, int8_t count)
    {
        if (clothes)
        {
            auto* ground = static_cast<Glacier::ZLNKOBJ*>(clothes->FindGeom("Ground", 0));
            ZASSERT(ground);
            for (int i = 0; i < m_iNumAccessoryGeoms; ++i)
            {
                auto* accessory = static_cast<ZHM3AccessoryGeom*>(
                    Glacier::ZGEOM::RefToPtr(m_aAccessoryGeoms[i].rGeom));
                accessory->SetOnHitman(false);
                accessory->Hide(true);
                auto* base = accessory->BaseGeom();
                base->SetOwnerDraw(false);
                DetachBaseGeomFromBone(base, m_aAccessoryGeoms[i].iBoneId);
            }
            ChangeMesh(clothes);
            m_iNumAccessoryGeoms = count;
            if (count)
            {
                if (accessories)
                    std::memcpy(m_aAccessoryGeoms, accessories, sizeof(m_aAccessoryGeoms));
                for (int i = 0; i < m_iNumAccessoryGeoms; ++i)
                {
                    auto* accessory = static_cast<ZHM3AccessoryGeom*>(
                        Glacier::ZGEOM::RefToPtr(m_aAccessoryGeoms[i].rGeom));
                    accessory->SetOnHitman(true);
                    accessory->Hide(false);
                    auto* base = accessory->BaseGeom();
                    base->SetOwnerDraw(true);
                    AttachBaseGeomToBone(base, m_aAccessoryGeoms[i].iBoneId, nullptr, nullptr);
                }
            }
            // +0x4C is copied from the Ground geom, not the suit's cloth-bundle reference.
            m_pPoseAnim = ground->m_pPoseAnim;
            Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), true);
            m_pCurrentSuit = clothes;
            m_SoundMappingMaterial = clothes->m_FootwearMaterial;
            m_bBloodyDress = bloody;
            if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                level->OnHitmanChangeClothes(clothes, source);
        }
        m_bRequestZoneValidate = true;
    }
}
