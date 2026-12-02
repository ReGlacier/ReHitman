#include <BloodMoney/Game/UI/CMenuWindow.h>

#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    using namespace Glacier;

    void CMenuWindow::Init()
    {
        m_rFadeDown = 0;
        m_fOtherVis = 1.0f;
        m_fVisibility = 1.0f;
        m_fPushTime = 0.0f;
        m_bDeactivateFrmupdWhenFaded = true;
    }

    bool CMenuWindow::OnWindowOpen(uint32_t, bool)
    {
        m_fVisibility = 0.0f;
        m_fOtherVis = -1.0f;
        ActivateFrameUpdate(true);
        FrameUpdate();
        m_fPushTime = static_cast<float>(g_pSysInterface->m_fActualTime);
        return false;
    }

    bool CMenuWindow::OnWindowClose(uint32_t, bool)
    {
        m_fOtherVis = std::fabs(m_fOtherVis);
        if (!m_rFadeDown)
            DeactivateFrameUpdate();
        return false;
    }

    bool CMenuWindow::OnKeyDown(uint32_t key)
    {
        if (key != 134)
            return false;
        const auto pushTicks = static_cast<int32_t>(static_cast<uint64_t>(m_fPushTime * 1024.0));
        if (pushTicks < g_pSysInterface->m_fActualTime.secs - 204)
            GetSystem()->PopWindow();
        return true;
    }

    void CMenuWindow::SetVisibility(float visibility, ZGROUP* group)
    {
        if (!group)
            group = static_cast<ZGROUP*>(GetGeom());
        for (auto* base = group->BaseGeom(); base; group->RecurGetNext(&base))
        {
            if (auto* object = geom_cast<ZWINOBJ>(base->GetGeom()))
                object->SetAlpha(static_cast<uint8_t>(visibility * 255.0));
        }
    }

    void CMenuWindow::FrameUpdate()
    {
        if (m_fVisibility != 1.0f)
        {
            m_fVisibility = static_cast<float>(g_pSysInterface->m_fActualTimeDelta * 15.0 + m_fVisibility);
            if (m_fVisibility >= 1.0f)
            {
                m_fVisibility = 1.0f;
                if (m_bDeactivateFrmupdWhenFaded)
                    DeactivateFrameUpdate();
            }
            SetVisibility(m_fVisibility * m_fVisibility);
        }

        if (!m_rFadeDown)
            return;
        auto* group = geom_cast<ZGROUP>(ZGEOM::RefToPtr(m_rFadeDown));
        if (!group)
            return;

        if (m_fOtherVis < 0.0f)
        {
            m_fOtherVis = g_pSysInterface->m_fActualTimeDelta * 2.0f + m_fOtherVis;
            if (m_fOtherVis > -0.4f)
                m_fOtherVis = -0.4f;
            SetVisibility(-m_fOtherVis, group);
        }
        else
        {
            m_fOtherVis = g_pSysInterface->m_fActualTimeDelta * 2.0f + m_fOtherVis;
            if (m_fOtherVis > 1.0f)
            {
                m_fOtherVis = 1.0f;
                DeactivateFrameUpdate();
            }
            SetVisibility(m_fOtherVis, group);
        }
    }
}
