#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetail.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetailButton.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/Font/ZTTFONT.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ZUniMemory.h>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZTextSlider) == 0xD8);
    static_assert(sizeof(ZHM3GuiElementContainingTextSlider) == 0x70);
    static_assert(sizeof(ZHM3BriefingDetail) == 0x7C);
    static_assert(sizeof(ZHM3BriefingDetailButton) == 0xE0);
    static_assert(std::is_base_of_v<ZOpenSubwindow, ZHM3BriefingDetailButton>);
    static_assert(std::is_base_of_v<ZHM3GuiElementContainingTextSlider, ZHM3BriefingDetail>);
    static_assert(!std::has_virtual_destructor_v<ZTextSlider>);
    static_assert(!std::has_virtual_destructor_v<ZHM3BriefingDetail>);
    static_assert(!std::has_virtual_destructor_v<ZHM3BriefingDetailButton>);
    static_assert(std::is_same_v<decltype(&ZHM3BriefingDetail::SetText),
        decltype(&ZHM3GuiElementContainingTextSlider::SetText)>);
    static_assert(std::is_same_v<decltype(&ZHM3BriefingDetailButton::ForceSetText),
        decltype(&ZNavigator::ForceSetText)>);

    class DetailText : public ZWINGROUP
    {
    public:
        DetailText() : ZWINGROUP("DetailText", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~DetailText() override { BaseGeom()->m_pExtraGeom = nullptr; }
        void SetText(const char* text) override { Text = zstring(text); ++Writes; }
        zstring Text;
        int Writes = 0;
    };

    class DetailFont : public ZTTFONT
    {
    public:
        DetailFont() : ZTTFONT("DetailFont", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            Glyph.vAdvance[0] = 1;
            Glyph.vAdvance[1] = 10;
        }
        ~DetailFont() override { BaseGeom()->m_pExtraGeom = nullptr; }
        SGlyph* GetCharInfo(UTC4CHAR) const override { return &Glyph; }
        int GetMaxHeight() const override { return 10; }
        mutable SGlyph Glyph{};
    };

    class DetailMenus : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    };

    class DetailGame : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return {}; }
    };

    class DetailEventWindow : public ZWINDOW
    {
    public:
        DetailEventWindow() : ZWINDOW("DetailEventWindow", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~DetailEventWindow() override { BaseGeom()->m_pExtraGeom = nullptr; }
    };

    class DetailWindow : public IWindowInterface
    {
    public:
        DetailWindow() : IWindowInterface(nullptr) {}
        ZWINDOW* GetTopSubWindow() override { return reinterpret_cast<ZWINDOW*>(this); }
        const ZStaticVector<IGUIElement*, 44>* GetCurrentElements() override { return &Elements; }
        ZStaticVector<IGUIElement*, 44> Elements;
    };

    class PageProbe : public ZHM3GuiElementContainingTextSlider
    {
    public:
        void SetText() override { ++Pages; }
        int Pages = 0;
    };

    class ButtonState : public ZHM3BriefingDetailButton
    {
    public:
        static int NextObjective() { return m_iNextObjective; }
        static int NextTarget() { return m_iNextTarget; }
        static void SetCounters(int objective, int target)
        {
            m_iNextObjective = objective;
            m_iNextTarget = target;
        }
    };

    class BriefingDetailTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 16384, 1024, 4096);
        }
        void TearDown() override
        {
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        void Bind(ZTextSlider& slider, DetailText (&lines)[3], int count = 3)
        {
            slider.m_iLineCount = count;
            slider.m_iVisibleLineCount = count;
            for (int i = 0; i < 3; ++i)
                slider.m_apLines[i] = &lines[i];
        }
        void SetLines(ZTextSlider& slider, const char* text, int count)
        {
            slider.m_sWrappedText = zstring(text);
            slider.m_pszText = slider.m_sWrappedText.c_str();
            slider.m_iTextLineCount = count;
        }
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    TEST_F(BriefingDetailTest, ConstructorsPreservePcDefaultsAndDoNotResetSharedEnumeration)
    {
        ZTextSlider slider;
        EXPECT_EQ(slider.m_iLineCount, 13);
        EXPECT_EQ(slider.m_iFirstLine, 0);
        EXPECT_EQ(slider.m_iLineSpace, -5000);
        EXPECT_TRUE(slider.m_bReceiveAllInput);
        EXPECT_FLOAT_EQ(slider.m_fWidth, 400.0f);
        for (auto* line : slider.m_apLines)
            EXPECT_EQ(line, nullptr);
        ZHM3BriefingDetail detail;
        EXPECT_EQ(detail.m_pTextSlider, nullptr);
        EXPECT_FALSE(detail.m_bScrollUp);
        EXPECT_EQ(detail.m_pPicture, nullptr);
        EXPECT_EQ(detail.m_pAttributes, nullptr);
        const int previousObjective = ButtonState::NextObjective();
        const int previousTarget = ButtonState::NextTarget();
        ButtonState::SetCounters(4, 7);
        ZHM3BriefingDetailButton button;
        EXPECT_EQ(ButtonState::NextObjective(), 4);
        EXPECT_EQ(ButtonState::NextTarget(), 7);
        EXPECT_FALSE(button.m_bResetStack);
        EXPECT_STREQ(button.GetWindow(), "");
        ButtonState::SetCounters(previousObjective, previousTarget);
    }

    TEST_F(BriefingDetailTest, OnlyGuiElementChildrenBindTheTextSlider)
    {
        ZHM3BriefingDetail detail;
        ZTextSlider slider;
        detail.addElement("Other", &slider);
        EXPECT_EQ(detail.m_pTextSlider, nullptr);
        detail.addElement("GuiElement", &slider);
        EXPECT_EQ(detail.m_pTextSlider, &slider);
    }

    TEST_F(BriefingDetailTest, LineExtractionKeepsEmptyLinesAndReturnsEmptyPastTheEnd)
    {
        ZTextSlider slider;
        SetLines(slider, "ONE\n\nTHREE\n", 4);
        EXPECT_STREQ(slider.GetLine(0).c_str(), "ONE");
        EXPECT_STREQ(slider.GetLine(1).c_str(), "");
        EXPECT_STREQ(slider.GetLine(2).c_str(), "THREE");
        EXPECT_STREQ(slider.GetLine(3).c_str(), "");
        EXPECT_STREQ(slider.GetLine(4).c_str(), "");
    }

    TEST_F(BriefingDetailTest, SingleLineInputClampsAtBothEndsAndIgnoresOtherEvents)
    {
        ZTextSlider slider;
        DetailText lines[3];
        Bind(slider, lines);
        SetLines(slider, "0\n1\n2\n3\n4", 5);
        slider.Click(eZW_DOWN, 0, nullptr);
        EXPECT_EQ(slider.m_iFirstLine, 1);
        EXPECT_STREQ(lines[0].Text.c_str(), "1");
        slider.Click(eZW_DOWN, 0, nullptr);
        slider.Click(eZW_DOWN, 0, nullptr);
        EXPECT_EQ(slider.m_iFirstLine, 2);
        EXPECT_STREQ(lines[2].Text.c_str(), "4");
        slider.Click(eZW_UP, 0, nullptr);
        slider.Click(eZW_UP, 0, nullptr);
        slider.Click(eZW_UP, 0, nullptr);
        EXPECT_EQ(slider.m_iFirstLine, 0);
        const int writes = lines[0].Writes;
        slider.Click(eZW_SELECT, 0, nullptr);
        EXPECT_EQ(lines[0].Writes, writes);
    }

    TEST_F(BriefingDetailTest, PageDownPreservesPcOvershootAndPagingReversesAtTheBoundaries)
    {
        ZTextSlider slider;
        DetailText lines[3];
        Bind(slider, lines);
        SetLines(slider, "0\n1\n2\n3\n4", 5);
        ZHM3BriefingDetail detail;
        detail.addElement("GuiElement", &slider);
        detail.SetText();
        EXPECT_EQ(slider.m_iFirstLine, 3);
        EXPECT_TRUE(detail.m_bScrollUp);
        EXPECT_STREQ(lines[0].Text.c_str(), "3");
        EXPECT_STREQ(lines[2].Text.c_str(), "");
        detail.SetText();
        EXPECT_EQ(slider.m_iFirstLine, 0);
        EXPECT_FALSE(detail.m_bScrollUp);
    }

    TEST_F(BriefingDetailTest, PagingShortOrMissingTextDoesNothing)
    {
        ZHM3BriefingDetail detail;
        detail.SetText();
        ZTextSlider slider;
        slider.m_iLineCount = 3;
        slider.m_iTextLineCount = 3;
        detail.addElement("GuiElement", &slider);
        detail.SetText();
        EXPECT_EQ(slider.m_iFirstLine, 0);
        EXPECT_FALSE(detail.m_bScrollUp);
    }

    TEST_F(BriefingDetailTest, WrappingUsesFontWidthsAndWordBoundaries)
    {
        ZTextSlider slider;
        DetailFont font;
        DetailText lines[3];
        Bind(slider, lines);
        slider.m_pFont = &font;
        slider.m_fWidth = 5.0f;
        slider.SetText("one two three");
        EXPECT_EQ(slider.m_iTextLineCount, 3);
        EXPECT_STREQ(lines[0].Text.c_str(), "one");
        EXPECT_STREQ(lines[1].Text.c_str(), "two");
        EXPECT_STREQ(lines[2].Text.c_str(), "three");
    }

    TEST_F(BriefingDetailTest, WrappingConsumesWhitespaceAtTheWidthBoundary)
    {
        ZTextSlider slider;
        DetailFont font;
        DetailText lines[3];
        Bind(slider, lines);
        slider.m_pFont = &font;
        slider.m_fWidth = 3.0f;
        slider.SetText("one two");
        EXPECT_EQ(slider.m_iTextLineCount, 2);
        EXPECT_STREQ(lines[0].Text.c_str(), "one");
        EXPECT_STREQ(lines[1].Text.c_str(), "two");
        EXPECT_EQ(lines[2].Writes, 0);
    }

    TEST_F(BriefingDetailTest, WrappingCountsUtf8CharactersAndPreservesPcCrLfAccounting)
    {
        ZTextSlider slider;
        DetailFont font;
        DetailText lines[3];
        Bind(slider, lines);
        slider.m_pFont = &font;
        slider.m_fWidth = 2.0f;
        slider.SetText("\xC3\xA6\xC3\xB8\xC3\xA5\r\nZ");
        EXPECT_EQ(slider.m_iTextLineCount, 4);
        EXPECT_STREQ(lines[0].Text.c_str(), "\xC3\xA6\xC3\xB8");
        EXPECT_STREQ(lines[1].Text.c_str(), "\xC3\xA5\r");
        EXPECT_STREQ(lines[2].Text.c_str(), "Z");
    }

    TEST_F(BriefingDetailTest, ReplacingTextRetainsPcScrollPositionAndOnlyWritesVisibleLines)
    {
        ZTextSlider slider;
        DetailFont font;
        DetailText lines[3];
        Bind(slider, lines);
        slider.m_pFont = &font;
        slider.m_iFirstLine = 2;
        slider.SetText("short");
        EXPECT_EQ(slider.m_iFirstLine, 2);
        EXPECT_EQ(slider.m_iVisibleLineCount, 1);
        EXPECT_STREQ(lines[0].Text.c_str(), "");
        EXPECT_EQ(lines[1].Writes, 0);
        EXPECT_EQ(lines[2].Writes, 0);
    }

    TEST_F(BriefingDetailTest, ButtonPagesEveryNamedDetailOnSelectOrItsConfiguredKey)
    {
        DetailGame game;
        DetailMenus menus;
        auto* previousGame = g_pGameData;
        game.m_pMenuElements = &menus;
        g_pGameData = &game;
        DetailEventWindow eventWindow;
        auto* system = ZUniMemory::New<ZXMLGUISystem>();
        system->InitBaseConRout(&ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
        system->m_pBaseGeom = &eventWindow;
        DetailWindow window;
        PageProbe detail;
        PageProbe unrelated;
        detail.SetName("BriefingDetail");
        unrelated.SetName("Unrelated");
        window.Elements.push_back(&detail);
        window.Elements.push_back(&unrelated);
        menus.m_pXMLGUISystem = system;
        system->m_eCurrentLayer = ZXMLGUISystem::EMENU;
        system->m_iNumOfWindows = 1;
        system->m_apWindowStack[0] = &window;
        ZHM3BriefingDetailButton button;
        button.m_iActivateButton = eZW_SELECT2;
        button.Click(eZW_DOWN, 0, system);
        EXPECT_EQ(detail.Pages, 0);
        button.Click(eZW_SELECT, 0, system);
        button.Click(eZW_SELECT2, 0, system);
        EXPECT_EQ(detail.Pages, 2);
        EXPECT_EQ(unrelated.Pages, 0);
        system->m_iNumOfWindows = 0;
        system->m_pBaseGeom = nullptr;
        menus.m_pXMLGUISystem = nullptr;
        ZUniMemory::Delete(system);
        game.m_pMenuElements = nullptr;
        g_pGameData = previousGame;
    }
}
