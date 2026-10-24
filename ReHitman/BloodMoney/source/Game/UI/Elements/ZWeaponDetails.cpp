#include <BloodMoney/Game/UI/Elements/ZWeaponDetails.h>
#include <BloodMoney/Game/UI/ZGUITool.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    ZWeaponDetails::ZWeaponDetails()
        : m_pModelParent(nullptr), m_pItem(nullptr), m_afViewportSize{0.0f, 0.0f}, m_bShowViewSpace(false),
          m_Pan("WeaponDetailsPan"), m_Rotate("WeaponDetailsRotate"), m_PanX("WeaponDetailsPanX"),
          m_PanY("WeaponDetailsPanY"), m_RotateX("WeaponDetailsRotateX"), m_RotateY("WeaponDetailsRotateY"),
          m_ZoomIn("WeaponDetailsZoomIn"), m_ZoomOut("WeaponDetailsZoomOut"), m_fIdleTime(0.0f), m_fIdleThreshold(2.0f)
    {
    }

    void ZWeaponDetails::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        IGUIElement::readParams(params, elements);
        Glacier::GuiOption::readInt2(m_afViewportSize[0], params, "W");
        Glacier::GuiOption::readInt2(m_afViewportSize[1], params, "H");
        Glacier::GuiOption::readInt2(m_fIdleThreshold, params, "IdleTime");
        Glacier::GuiOption::readBool(&m_bShowViewSpace, params, "ShowViewSpace", false);
    }

    Glacier::ZItemTemplate* ZWeaponDetails::FindTemplate(EHM3ItemType type)
    {
        const char* name = ZHM3ItemTool::GetHM3ItemName(type);
        const char* groups[]{"WeaponsGroup", "ItemsGroup", "EquipmentsGroup"};
        for (const char* groupName : groups)
        {
            int ref = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal(groupName, &ref);
            auto* group = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(ref)));
            if (auto* item = ZHM3ItemTemplate::FindInGroup(group, name)) return item;
        }
        return nullptr;
    }

    void ZWeaponDetails::ResetView()
    {
        m_fIdleTime = 0.0f;
        m_fRotationY = 0.0f;
        m_fRotationX = 0.0f;
        const Glacier::ZVector3 forward{1.0f, 0.0f, 0.0f};
        const Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
        Glacier::ZMat3x3 transform;
        Glacier::createmat(transform.Get(), &forward.x, &up.x);
        m_pModelParent->SetMat(transform);
        Glacier::vmmul(&m_vRotatedHalfSize.x, &m_vHalfSize.x, transform.Get());
        m_vRotatedHalfSize.x = std::fabs(m_vRotatedHalfSize.x);
        m_vRotatedHalfSize.y = std::fabs(m_vRotatedHalfSize.y);
        m_vRotatedHalfSize.z = std::fabs(m_vRotatedHalfSize.z);
        Glacier::ZVector3 position;
        ZGUITool::FitInFrustum(position, m_vRotatedHalfSize, m_pCamera->m_pCamera,
            {m_afViewportSize[0], m_afViewportSize[1]}, 1.0f, true);
        m_pModelParent->SetPos(position);
        m_fMaxZoomZ = position.z;
    }

    void ZWeaponDetails::ApplySelectedUpgrades(EHM3ItemType type, EUpgradeType upgrade)
    {
        const int itemType = static_cast<int>(type);
        if (itemType < 2 || itemType > 7) return;
        ZASSERT(m_pItem && m_pItem->IsDerivedFrom<ZHM3ItemWeaponCustom>());
        auto* custom = static_cast<ZHM3ItemWeaponCustom*>(m_pItem);
        custom->ClearUpgrades();
        if (upgrade != UT_Dummy)
        {
            ZASSERT(upgrade > UT_Dummy && upgrade < UT_NumUpgradeTypes);
            custom->AddUpgrade(upgrade);
        }
        else
        {
            sSuitcaseItem item;
            const int index = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetAvailableItem(itemType, item);
            ZASSERT(index != -1);
            if (item.m_lUpgradeMask)
            {
                ZWeaponUpgradeUtils utils;
                EUpgradeType enabled;
                if (utils.GetNextEnabledUpgrade(type, enabled, true))
                    do { custom->AddUpgrade(enabled); }
                    while (utils.GetNextEnabledUpgrade(type, enabled, false));
            }
        }
        custom->ApplyUpgrades(true);
    }

    Glacier::ZGUIElementLink ZWeaponDetails::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_pCamera = resources->GetMenu3DCam();
        Glacier::ZVector3 parentPosition;
        parent->GetPos(parentPosition);
        m_pCamera->SetViewPort({parentPosition.x + position[0], parentPosition.y + position[1]},
            {m_afViewportSize[0], m_afViewportSize[1]});
        m_pCamera->ClearBackground(m_bShowViewSpace);
        m_pMenuElements = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        const auto type = static_cast<EHM3ItemType>(m_pMenuElements->m_CurrentDetailedWeapon.m_Data[0]);
        int ref = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("WeaponDetails", &ref);
        m_pModelParent = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(ref)));
        auto* itemTemplate = FindTemplate(type);
        m_pItem = itemTemplate ? itemTemplate->CreateItemAndActuallyUseDestinationParameter(m_pModelParent,
            0x4954494Du, false, false) : nullptr;
        if (m_pItem)
        {
            Glacier::ZVector3 center;
            ZGUITool::GetCenSize(m_pItem, center, m_vHalfSize);
            m_pItem->SetPos(center * -1.0f);
            m_pModelParent->AttachGeom(m_pItem, true);
            m_pCamera->AttachGeomToCamParent(m_pModelParent);
        }
        ResetView();
        ApplySelectedUpgrades(type, UT_Dummy);
        m_pMenuElements->m_pXMLGUISystem->AddRecieveAllInput(this);
        m_fIdleTime = m_fIdleThreshold;
        return {};
    }

    void ZWeaponDetails::LimitNearPlane(Glacier::ZVector3& position, const Glacier::ZMat3x3& transform)
    {
        auto* camera = m_pCamera->m_pCamera;
        Glacier::ZVector3 cameraPosition;
        camera->GetPos(cameraPosition);
        Glacier::ZMat3x3 cameraTransform;
        camera->BaseGeom()->GetRootMat(cameraTransform);
        Glacier::ZVector3 forward{0.0f, 0.0f, 1.0f};
        Glacier::TransformRootVector(forward, cameraTransform);
        cameraPosition = cameraPosition + forward * (camera->Near + 5.0f);
        const auto& size = m_vHalfSize;
        Glacier::ZVector3 corners[]{
            {size.x, size.y, size.z}, {size.x, size.y, -size.z},
            {size.x, -size.y, size.z}, {size.x, -size.y, -size.z},
            {-size.x, size.y, size.z}, {-size.x, size.y, -size.z},
            {-size.x, -size.y, size.z}, {-size.x, -size.y, -size.z}
        };
        float minimum = 0.0f;
        bool clipped = false;
        for (auto corner : corners)
        {
            Glacier::TransformRootVector(corner, transform);
            const auto delta = corner + position - cameraPosition;
            const double distance = static_cast<double>(delta.z) * forward.z +
                static_cast<double>(delta.y) * forward.y + static_cast<double>(delta.x) * forward.x;
            if (distance < 0.0)
            {
                if (distance < minimum) minimum = static_cast<float>(distance);
                clipped = true;
            }
        }
        if (clipped) position.z -= minimum;
    }

    void ZWeaponDetails::Update(bool)
    {
        const float delta = Glacier::g_pSysInterface->m_fActualTimeDelta;
        m_fIdleTime += delta;
        Glacier::ZVector3 position;
        m_pModelParent->GetPos(position);
        float y = m_fRotationY;
        float x = m_fRotationX;
        if (m_Rotate.Digital())
        {
            if (m_RotateX.Analog() != 0.0f || m_RotateY.Analog() != 0.0f) m_fIdleTime = 0.0f;
            y += m_RotateX.Analog();
            x += m_RotateY.Analog();
        }
        if (y < 0.0f) y += 360.0f;
        if (y > 360.0f) y -= 360.0f;
        if (x < 0.0f) x += 360.0f;
        if (x > 360.0f) x -= 360.0f;
        if (m_Pan.Digital())
        {
            if (m_PanX.Analog() != 0.0f || m_PanY.Analog() != 0.0f) m_fIdleTime = 0.0f;
            const double panX = static_cast<double>(m_PanX.Analog()) * 0.2 + position.x;
            if (panX < m_vRotatedHalfSize.x && panX > -m_vRotatedHalfSize.x) position.x = static_cast<float>(panX);
            const double panY = position.y - static_cast<double>(m_PanY.Analog()) * 0.2;
            if (panY < m_vRotatedHalfSize.y && panY > -m_vRotatedHalfSize.y) position.y = static_cast<float>(panY);
        }
        if (m_ZoomIn.Digital()) { m_fIdleTime = 0.0f; position.z -= 2.0f; }
        if (m_ZoomOut.Digital())
        {
            if (position.z < m_fMaxZoomZ) position.z += 2.0f;
            m_fIdleTime = 0.0f;
        }
        const Glacier::ZVector3 forward{1.0f, 0.0f, 0.0f};
        const Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
        Glacier::ZMat3x3 transform;
        Glacier::createmat(transform.Get(), &forward.x, &up.x);
        Glacier::ZMat3x3 rotationX;
        Glacier::ZMat3x3 rotationY;
        Glacier::mrotaxis(rotationX.Get(), x, 1.0f, 0.0f, 0.0f);
        Glacier::mrotaxis(rotationY.Get(), y, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(rotationX.Get(), rotationY.Get());
        Glacier::mmmul(transform.Get(), rotationX.Get());
        LimitNearPlane(position, transform);
        m_pModelParent->SetMat(transform);
        m_pModelParent->SetPos(position);
        m_fRotationY = y;
        m_fRotationX = x;
        auto& data = m_pMenuElements->m_CurrentDetailedWeapon.m_Data;
        if (data[2] & 0xFFu)
        {
            const uint32_t saved[]{data[0], data[1], data[2]};
            ResetView();
            data[0] = saved[0];
            data[1] = saved[1];
            data[2] = saved[2] & 0xFFFFFF00u;
        }
        if (m_fIdleTime > m_fIdleThreshold)
        {
            m_fIdleTime = 2.0f;
            m_fRotationY += delta * 10.0f;
            if (m_fRotationX <= 180.0f) m_fRotationX -= delta * 10.0f;
            else m_fRotationX += delta * 10.0f;
        }
    }

    void ZWeaponDetails::ReleaseResources(Glacier::ZResourceManager*)
    {
        m_pCamera->DetachGeom(Glacier::g_pSysInterface->m_pEngineData->m_pRoot);
        if (m_pItem)
        {
            m_pItem->Delete();
            m_pItem = nullptr;
        }
        m_pCamera->SetReserved(false);
        m_pMenuElements->m_pXMLGUISystem->RemoveRecieveAllInput(this);
    }
}
