#pragma once

#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier { class ZCHAROBJ; }

namespace Hitman
{
    class ZDropDisplay : public ZActionMenuFade
    {
    public:
        DECLARE_ROUT_CLASS(ZDropDisplay);
        ZDropDisplay() = default;
        ~ZDropDisplay() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void Init2() override;
        void LoadInit();
        void FrameUpdate() override;
        void SetVisibility(float visibility) override;
        void SetModified(bool modified) override;
        void Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const Glacier::ZMat3x3& transform, const Glacier::ZVector3& position);
        void ConvertInputRefs();

        Glacier::ZREF m_rText;
        Glacier::ZREF m_rTextOutline;
        Glacier::ZREF m_rFocusBar;
        Glacier::ZREF m_rButtonSymbol;
        Glacier::ZREF m_rBigButtonSymbol_PcOnly;
        Glacier::ZREF m_rButtonSymbolChar_PcOnly;
        Glacier::ZREF m_rButtonSymbolChar_PcOnlyOutline;
        float m_fXPos;
        float m_fYPos;
        bool m_bHasLabel;
        Glacier::ZCHAROBJ* m_pText;
        Glacier::ZCHAROBJ* m_pTextOutline;
        Glacier::ZVector3 m_vFocusBarPosition;
        Glacier::ZVector3 m_vLabelPosition;
        Glacier::ZVector3 m_vButtonPosition;
        float m_fLabelSeparation;
        Glacier::ZVector3 m_vButtonCharacterPosition;
        Glacier::ZItem* m_pCachedRightHandItem;
        Glacier::ZItem* m_pCachedLeftHandItem;
        bool m_bDropBody;
    };
    RE_VERIFY_SIZE(ZDropDisplay, 0xD0);
    RE_VERIFY_OFFSET(ZDropDisplay, m_rText, 0x60);
    RE_VERIFY_OFFSET(ZDropDisplay, m_fXPos, 0x7C);
    RE_VERIFY_OFFSET(ZDropDisplay, m_fYPos, 0x80);
    RE_VERIFY_OFFSET(ZDropDisplay, m_bHasLabel, 0x84);
    RE_VERIFY_OFFSET(ZDropDisplay, m_pText, 0x88);
    RE_VERIFY_OFFSET(ZDropDisplay, m_pTextOutline, 0x8C);
    RE_VERIFY_OFFSET(ZDropDisplay, m_vFocusBarPosition, 0x90);
    RE_VERIFY_OFFSET(ZDropDisplay, m_vLabelPosition, 0x9C);
    RE_VERIFY_OFFSET(ZDropDisplay, m_vButtonPosition, 0xA8);
    RE_VERIFY_OFFSET(ZDropDisplay, m_fLabelSeparation, 0xB4);
    RE_VERIFY_OFFSET(ZDropDisplay, m_vButtonCharacterPosition, 0xB8);
    RE_VERIFY_OFFSET(ZDropDisplay, m_pCachedRightHandItem, 0xC4);
    RE_VERIFY_OFFSET(ZDropDisplay, m_pCachedLeftHandItem, 0xC8);
    RE_VERIFY_OFFSET(ZDropDisplay, m_bDropBody, 0xCC);
}
