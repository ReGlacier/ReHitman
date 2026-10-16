#pragma once

#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/Windows/ZGUIElementLink.h>
#include <Glacier/GUI/eZWUserEvents.h>
#include <Glacier/GUI/XMLInterface/Elements/ZColorSet.h>


namespace Glacier
{
    // fwds
    class ZWINDOW;
    class ZXMLGUISystem;
    class ZResourceManager;
    class ZButtonGraphic;

    enum EFontType
    {
        FT_HEADER = 0,
        FT_MENU = 1,
        FT_TEXT = 2,
        NUM_OF_FONTS = 3,
    };

    class IGUIElement : public ZGUIBase
    {
    public:
        // vtbl
        virtual void readParams(const char** ppParams, ZMenuElements* pElems) override;
        virtual void Update(bool);
        virtual void Click(eZWUserEvents, int, ZXMLGUISystem*);
        virtual void OpenSubwindow();
        virtual void SetValue(int);
        virtual bool Use();
        virtual void FocusUpdate();
        virtual ZGUIElementLink Setup(float*, ZResourceManager* pResourceManager, ZWINGROUP* pGroup);
        virtual void ReleaseResources(ZResourceManager* pResourceManager);
        virtual bool SetFocus(bool);
        virtual void Cancel();
        virtual void Invalidate();
        virtual const char* GetWindow();

        // methods
        IGUIElement();
        int32_t GenerateSubId(int iId);
        int32_t GetId(int iSubId);
        int32_t GetIndexFromId(int iSubId);
        void CloseWindow(bool bCloseAll);
        void RollBackIfOnStack(const char* pszWindowName, bool bPushWindow, bool bResetStack);
        void ChangeColorSet(ZWINGROUP* pGroup, ZColorSet* pColorSet);
        void ChangeColor(ZWINGROUP* pGroup, ZColorSet* pColorSet, ZColorSet::EColorIndex eColorIndex);
        void SetColor(uint32_t rgba, ZWINGROUP* pGroup, uint32_t mask = 0xFFFFFFFFu);
        void GetRightPosOfTextGroup(ZWINGROUP*, Glacier::Vector3* pPos, int iOffsetByX);
        void SetLineSpace(ZWINGROUP* pGroup, int iSpace);
        void SetLineWidth(ZWINGROUP* pGroup, int iWidth);
        void ChangeType(ZWINGROUP* pGroup, uint8_t uType);
        void SetAnimateAlpha(ZWINGROUP* pGroup, bool bAnimate);
        void SetAnimateAlphaRecur(ZWINGROUP* pGroup, bool bAnimate);
        void Fade(ZWINGROUP* pGroup, uint8_t alpha);
        void FadeRecur(ZWINGROUP* pGroup, uint8_t alpha);

        // members
        ZColorSet* m_pColorSet;
        int32_t m_iIndex;
        int32_t m_iControlPrompt;
        EFontType m_eFontType;
        EAlignment m_eAlignment;
        ZButtonGraphic* m_pButtonGraphic;
        bool m_bShadow;
    };
    RE_VERIFY_SIZE(IGUIElement, 0x68); // Verified by PS2 and previous comment
}
