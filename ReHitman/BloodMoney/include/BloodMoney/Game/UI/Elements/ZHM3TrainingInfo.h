#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3TrainingInfo : public Glacier::ZOpenWindow
    {
    public:
        ZHM3TrainingInfo();
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;
        void Invalidate() override;
        void SetText() override;

        Glacier::ZWINGROUP* m_pHeader; // +0xB8
        Glacier::ZWINGROUP* m_pText; // +0xBC
        Glacier::ZResourceManager* m_pResources; // +0xC0
        Glacier::ZVector2 m_vPosition; // +0xC4
        Glacier::ZWINGROUP* m_pParent; // +0xCC
        Glacier::SREF m_rDialog; // +0xD0
        uint32_t m_iPendingSound; // +0xD4
        uint8_t m_iSoundDelay; // +0xD8
    };
    RE_VERIFY_SIZE(ZHM3TrainingInfo, 0xDC);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_pHeader, 0xB8);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_pText, 0xBC);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_pResources, 0xC0);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_vPosition, 0xC4);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_pParent, 0xCC);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_rDialog, 0xD0);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_iPendingSound, 0xD4);
    RE_VERIFY_OFFSET(ZHM3TrainingInfo, m_iSoundDelay, 0xD8);
}
