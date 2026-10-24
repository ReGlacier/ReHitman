#include <BloodMoney/Game/UI/Elements/ZUpgradeInfo.h>
#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <BloodMoney/Game/UI/ZGUITool.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>
#include <cstdio>


namespace Hitman
{
    ZUpgradeInfo::ZUpgradeInfo()
        : m_pSmallIcon(nullptr), m_pTierGraphic(nullptr), m_pHeaderColors(nullptr),
          m_pBuyableColors(nullptr), m_pNonBuyableColors(nullptr), m_pModels(nullptr),
          m_fRotation(0.0f), m_pSelector(nullptr), m_iUpgradeInfoOffset(250),
          m_vViewportSize{259.0f, 100.0f}, m_vViewportPos{-12.0f, 40.0f}, m_bShowViewSpace(false)
    {
    }

    void ZUpgradeInfo::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        IGUIElement::readParams(params, elements);
        const char* color = Glacier::GUI::GetAttr(params, "HeaderColorSet", false);
        m_pHeaderColors = elements->GetColorSet(color ? color : "Default");
        color = Glacier::GUI::GetAttr(params, "NonBuyableColorSet", false);
        m_pNonBuyableColors = elements->GetColorSet(color ? color : "Default");
        color = Glacier::GUI::GetAttr(params, "BuyableColorSet", false);
        m_pBuyableColors = elements->GetColorSet(color ? color : "Default");
        color = Glacier::GUI::GetAttr(params, "TierColorSet", false);
        m_pTierColors = elements->GetColorSet(color ? color : "Default");
        char selector[64];
        if (Glacier::ZGUI::ReadText(selector, "UpgradeSelector", params))
            m_pSelector = static_cast<ZUpgradeSelector*>(elements->GetGUIElement(selector));
        else
            ZASSERT(false);
        Glacier::GuiOption::readInt(m_iUpgradeInfoOffset, params, "UpgradeInfoOffset");
        float size[]{m_vViewportSize.x, m_vViewportSize.y};
        Glacier::ReadV2(size, params, "ViewPortSize");
        m_vViewportSize = {size[0], size[1]};
        float position[]{m_vViewportPos.x, m_vViewportPos.y};
        Glacier::ReadV2(position, params, "ViewPortPos");
        m_vViewportPos = {position[0], position[1]};
        Glacier::GuiOption::readBool(&m_bShowViewSpace, params, "ShowViewSpace", false);
    }

    Glacier::ZGUIElementLink ZUpgradeInfo::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_pResources = resources;
        m_pParent = resources->GetWingroup(parent);
        m_pParent->SetPos({position[0], position[1], 0.0f});
        const float offset = static_cast<float>(m_iUpgradeInfoOffset);
        const Glacier::ZVector2 positions[]{
            {60.0f, 30.0f}, {offset, 30.0f}, {410.0f, 30.0f}, {offset, 53.0f},
            {offset, 73.0f}, {offset, 93.0f}, {offset, 113.0f}, {offset, 133.0f},
            {offset, 133.0f}, {110.0f, 90.0f}
        };
        for (int i = 0; i < 10; ++i)
        {
            auto* colors = i <= 2 ? m_pHeaderColors : m_pColorSet;
            if (i == 9) colors = m_pNonBuyableColors;
            m_apText[i] = resources->GetTextGroup(positions[i], colors, m_pParent, 1,
                m_eFontType, m_bShadow, i == 9 ? Glacier::ECENTER : Glacier::ELEFT);
            ZASSERT(m_apText[i]);
        }
        m_iFocus = m_pSelector->m_iFocus;
        auto* upgrades = m_pSelector->m_pWeaponUpgrade;
        m_iUpgradeState = upgrades->GetState(m_iFocus);
        const auto group = upgrades->Get3dGroup();
        int ref = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal(group.c_str(), &ref);
        auto* geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(ref));
        ZASSERT(geom && geom->IsDerivedFrom<Glacier::ZGROUP>());
        m_pModels = static_cast<Glacier::ZGROUP*>(geom);
        m_pCamera = resources->GetMenu3DCam();
        Glacier::ZVector3 parentPosition;
        parent->GetPos(parentPosition);
        m_pCamera->SetViewPort({m_vViewportPos.x + position[0] + parentPosition.x,
            m_vViewportPos.y + position[1] + parentPosition.y}, m_vViewportSize);
        m_pCamera->ClearBackground(m_bShowViewSpace);
        m_pCamera->m_pCamera->GetPos(m_vSavedCameraPosition);
        m_pCamera->m_pCamera->BaseGeom()->GetRootMat(m_mSavedCameraTransform);
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        m_apText[9]->SetText(locale->GetResourceText("AllLevels/Interface", "NotAvailable"));
        Glacier::zstring description;
        Glacier::g_pGameData->InsertIconsInText(description,
            locale->GetResourceText("AllLevels/Interface", "UpgradeDescription"), false);
        m_apText[1]->SetText(description.c_str());
        SetupTextGraphic();
        return {400.0f, 150.0f};
    }

    void ZUpgradeInfo::SetupTextGraphic()
    {
        auto* camera = m_pCamera->m_pCamera;
        camera->SetPos(m_vSavedCameraPosition);
        camera->SetMat(m_mSavedCameraTransform);
        m_pResources->ReleaseGraphic(m_pTierGraphic);
        m_pCamera->DetachGeom(m_pModels);
        m_pTierGraphic = nullptr;
        auto* upgrades = m_pSelector->m_pWeaponUpgrade;
        const auto icon = upgrades->GetSmallIcon(m_iFocus);
        m_pResources->ReleaseGraphic(m_pSmallIcon);
        m_pSmallIcon = m_pResources->GetGraphic({0.0f, 0.0f}, m_pColorSet, m_pParent,
            icon.c_str(), Glacier::ELEFT, -1);
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (m_iUpgradeState == 4)
        {
            for (int i = 2; i < 10; ++i) m_apText[i]->SetText("");
            const char* unavailable = locale->GetResourceText("AllLevels/Interface", "NotAvailable");
            m_apText[9]->SetText(unavailable);
            m_apText[0]->SetText(unavailable);
            m_apText[9]->Hide(false);
            Glacier::zstring text;
            Glacier::g_pGameData->InsertIconsInText(text,
                locale->GetResourceText("AllLevels/Interface", "NotAvailable2"), false);
            m_apText[3]->SetText(text.c_str());
            return;
        }
        m_apText[9]->Hide(true);
        if (m_pTierGraphic) ChangeColor(m_pTierGraphic, m_pTierColors, static_cast<Glacier::ZColorSet::EColorIndex>(1));
        auto path = upgrades->GetLocalePath();
        const auto name = upgrades->GetName(m_iFocus);
        path.append(name.c_str(), name.length());
        m_apText[0]->SetText(locale->GetResourceText(path.c_str(), "Name"));
        for (int i = 0; i < 4; ++i)
        {
            char key[6];
            std::sprintf(key, "Info%d", i + 1);
            Glacier::zstring text;
            Glacier::g_pGameData->InsertIconsInText(text, locale->GetResourceText(path.c_str(), key), false);
            m_apText[i + 3]->SetText(text.c_str());
        }
        Glacier::zstring priceLabel;
        Glacier::g_pGameData->InsertIconsInText(priceLabel,
            locale->GetResourceText("AllLevels/Interface", "Price"), false);
        m_apText[7]->SetText(priceLabel.c_str());
        Glacier::ZVector3 pricePosition;
        GetRightPosOfTextGroup(m_apText[7], &pricePosition, 5);
        m_apText[8]->SetPos(pricePosition);
        if (m_iUpgradeState)
        {
            SetColor(m_pColorSet->GetColor(static_cast<Glacier::ZColorSet::EColorIndex>(0)), m_apText[8]);
            m_apText[8]->SetText(locale->GetResourceText("AllLevels/Interface", "Purchased"));
        }
        else
        {
            Glacier::zstring price;
            upgrades->GetPrice(price, m_iFocus);
            m_apText[8]->SetText(price.c_str());
            ChangeColorSet(m_apText[8], upgrades->IsAffordable(m_iFocus) ? m_pBuyableColors : m_pNonBuyableColors);
        }
        auto* model = m_pModels->FindGeom(name.c_str(), nullptr);
        m_pCamera->AttachGeomToCamParent(model);
        if (!model) return;
        Glacier::ZVector3 modelPosition;
        model->GetPos(modelPosition);
        const Glacier::ZVector3 zero{0.0f, 0.0f, 0.0f};
        model->SetPos(zero);
        ZASSERT(model->IsDerivedFrom<Glacier::ZGROUP>());
        auto* group = static_cast<Glacier::ZGROUP*>(model);
        if (!group->m_NrAttachGeom) return;
        auto* geometry = group->m_pGroupFirst->GetGeom();
        geometry->SetPos(zero);
        ZGUITool::CenterGeom(geometry);
        Glacier::ZVector3 center;
        Glacier::ZVector3 halfSize;
        ZGUITool::GetCenSize(geometry, center, halfSize);
        Glacier::ZVector3 fitPosition;
        ZGUITool::FitInFrustum(fitPosition, halfSize, camera, m_vViewportSize, 1.6f, true);
        modelPosition.z = 0.0f;
        model->SetPos(modelPosition);
        camera->GetPos(m_vSavedCameraPosition);
        camera->BaseGeom()->GetRootMat(m_mSavedCameraTransform);
        auto cameraPosition = m_vSavedCameraPosition - fitPosition;
        cameraPosition.y = static_cast<float>(std::tan(0.1745329350233078) * -cameraPosition.z + cameraPosition.y);
        camera->SetPos(cameraPosition);
        const auto direction = modelPosition - cameraPosition;
        const Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
        Glacier::ZMat3x3 transform;
        Glacier::createmat(transform.Get(), &direction.x, &up.x);
        camera->SetMat(transform);
    }

    void ZUpgradeInfo::Update(bool)
    {
        const int focus = m_pSelector->m_iFocus;
        const int state = m_pSelector->m_pWeaponUpgrade->GetState(focus);
        if (m_iFocus != focus || m_iUpgradeState != state)
        {
            m_iUpgradeState = state;
            m_iFocus = focus;
            SetupTextGraphic();
        }
        m_pCamera->ForceRotation(m_fRotation);
        m_fRotation += Glacier::g_pSysInterface->m_fActualTimeDelta * 45.0f;
        if (m_fRotation > 360.0f) m_fRotation -= 360.0f;
    }

    void ZUpgradeInfo::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (auto*& text : m_apText)
        {
            resources->ReleaseTextGroup(text);
            text = nullptr;
        }
        m_pCamera->m_pCamera->SetPos(m_vSavedCameraPosition);
        m_pCamera->m_pCamera->SetMat(m_mSavedCameraTransform);
        resources->ReleaseGraphic(m_pSmallIcon);
        resources->ReleaseWinGroup(m_pParent);
        resources->ReleaseGraphic(m_pTierGraphic);
        m_pCamera->DetachGeom(m_pModels);
        m_pCamera->SetReserved(false);
    }
}
