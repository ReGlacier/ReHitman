#include <Glacier/System/ZIniFileParserSimple.h>
#include <Glacier/ZUniMemory.h>

#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace Glacier
{
    class ZIniFileParserEngineFixture : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();

            m_PreviousSysInterface = Glacier::g_pSysInterface;
            Glacier::g_pSysInterface = &SysInterface();
        }

        void TearDown() override
        {
            Glacier::g_pSysInterface = m_PreviousSysInterface;
            EngineFixture::TearDown();
        }

    private:
        Glacier::ZSysInterface* m_PreviousSysInterface{};
    };

    TEST(ZIniFileParserSimple, ProcessCmdLineReturnsMainIniForEmptyCommandLine)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("");

        EXPECT_STREQ(static_cast<const char*>(result), "main.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineStripsAtPrefix)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("@profiles/player.ini");

        EXPECT_STREQ(static_cast<const char*>(result), "profiles/player.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineIgnoresPlainTokensAndKeepsDefault)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("custom.ini \t\r\n");

        EXPECT_STREQ(static_cast<const char*>(result), "main.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineIgnoresQuotedExePathToken)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("\"B:\\Projects\\ReHitman.exe\" -windowed");

        EXPECT_STREQ(static_cast<const char*>(result), "main.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineStripsQuotesFromAtRedirect)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("@\"B:\\dir with space\\ReHitman.ini\"");

        EXPECT_STREQ(static_cast<const char*>(result), "B:\\dir with space\\ReHitman.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineReadsIniFromSwitchI)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("-i profiles/custom.ini");

        EXPECT_STREQ(static_cast<const char*>(result), "profiles/custom.ini");
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineSwallowsDbgIniWithoutArgument)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("-dbg_ini @custom.ini");

        EXPECT_STREQ(static_cast<const char*>(result), "custom.ini");
        EXPECT_EQ(parser.m_pExtraOptions->size(), 0u);
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineCollectsExtraOptions)
    {
        ZIniFileParserSimple parser;

        const MYSTR result = parser.ProcessCmdLine("-o \"VideoMode 1024 768\" -o Windowed");

        EXPECT_STREQ(static_cast<const char*>(result), "main.ini");
        ASSERT_EQ(parser.m_pExtraOptions->size(), 2u);
        EXPECT_TRUE((*parser.m_pExtraOptions)[0] == zstring("VideoMode 1024 768"));
        EXPECT_TRUE((*parser.m_pExtraOptions)[1] == zstring("Windowed"));
    }

    TEST(ZIniFileParserSimple, ProcessCmdLineWritesDefines)
    {
        ZIniFileParserSimple parser;

        parser.ProcessCmdLine("-d Flag -D Name=Value");

        ASSERT_EQ(parser.m_pDefines->size(), 2u);
        EXPECT_TRUE((*parser.m_pDefines)[zstring("Flag")] == zstring("1"));
        EXPECT_TRUE((*parser.m_pDefines)[zstring("Name")] == zstring("Value"));
    }

    TEST_F(ZIniFileParserEngineFixture, ParseIniFileDropsPendingExtraOptionsAndParsesLines)
    {
        ZIniFileParserSimple parser;
        parser.m_pExtraOptions->push_back(zstring("ExtraOption 1"));

        EXPECT_TRUE(parser.ParseIniFile("IniOption 2\n"));

        EXPECT_EQ(parser.m_pExtraOptions->size(), 0u);
        EXPECT_STREQ(static_cast<const char*>(g_GlobalCom.GetVal("IniOption")), "2");
    }

    TEST_F(ZIniFileParserEngineFixture, ParseIniFileToleratesNullContents)
    {
        ZIniFileParserSimple parser;
        parser.m_pExtraOptions->push_back(zstring("Keep 1"));

        EXPECT_TRUE(parser.ParseIniFile(nullptr));

        EXPECT_EQ(parser.m_pExtraOptions->size(), 1u);
    }

    TEST_F(ZIniFileParserEngineFixture, GetOptionReturnsStoredOptionValue)
    {
        g_pSysInterface->SetOption("Window", "1");

        char* pszValue = nullptr;
        EXPECT_TRUE(ZSysInterface::GetOption("Window", &pszValue));
        ASSERT_NE(pszValue, nullptr);
        EXPECT_STREQ(pszValue, "1");

        char* pszMissing = nullptr;
        EXPECT_FALSE(ZSysInterface::GetOption("Missing", &pszMissing));
        EXPECT_EQ(pszMissing, nullptr);
    }

    TEST_F(ZIniFileParserEngineFixture, GetOption_OverwriteReturnsLatestValue)
    {
        g_pSysInterface->SetOption("Window", "1");
        g_pSysInterface->SetOption("Window", "0");

        char* pszValue = nullptr;
        EXPECT_TRUE(ZSysInterface::GetOption("Window", &pszValue));
        ASSERT_NE(pszValue, nullptr);
        EXPECT_STREQ(pszValue, "0");
    }

    TEST_F(ZIniFileParserEngineFixture, GetOption_EmptyValueIsPresentButBlank)
    {
        // PC ParseOptions treats a present-but-empty value differently from a
        // missing one (e.g. a bare "Window" line still means windowed).
        g_pSysInterface->SetOption("Window", "");

        char* pszValue = nullptr;
        EXPECT_TRUE(ZSysInterface::GetOption("Window", &pszValue));
        ASSERT_NE(pszValue, nullptr);
        EXPECT_EQ(*pszValue, '\0');
    }

    TEST_F(ZIniFileParserEngineFixture, CorrectSceneFileName_PrefixesScenesPath)
    {
        // Bisect: the state straight out of the ZSysInterface ctor chain.
        EXPECT_STREQ(static_cast<const char*>(g_pSysInterface->m_sScenesPath), "SCENES");
        EXPECT_STREQ(static_cast<const char*>(g_pSysInterface->m_sProjectPath), "");

        const MYSTR directSum = g_pSysInterface->m_sProjectPath + g_pSysInterface->m_sScenesPath;
        EXPECT_STREQ(static_cast<const char*>(directSum), "SCENES");

        const MYSTR qualified = g_pSysInterface->ZSysInterface::ScenesPath();
        EXPECT_STREQ(static_cast<const char*>(qualified), "SCENES");

        EXPECT_STREQ(static_cast<const char*>(g_pSysInterface->ScenesPath()), "SCENES");

        g_pSysInterface->SetOption("DefaultScene", "M14/M14_main.GMS");

        EXPECT_STREQ(static_cast<const char*>(g_pSysInterface->ScenesPath()), "SCENES");

        const MYSTR corrected = g_pSysInterface->CorrectSceneFileName("M14/M14_main.GMS");

        EXPECT_STREQ(static_cast<const char*>(corrected), "SCENES\\M14/M14_main.GMS");
    }

    TEST_F(ZIniFileParserEngineFixture, EngineDataCtorKeepsSceneName)
    {
        g_pSysInterface->SetOption("DefaultScene", "M14/M14_main.GMS");

        ZEngineDataBase* pEngineData = ZUniMemory::New<ZEngineDataBase>("M14/M14_main.GMS");
        EXPECT_STREQ(static_cast<const char*>(pEngineData->m_FileName), "M14/M14_main.GMS");
        ZUniMemory::Delete(pEngineData);
    }

    TEST(ZIniFileParserSimple, NextTokenSplitsOnWhitespaceAndKeepsQuotedSpaces)
    {
        const char* cursor = "abc \"def ghi\" jkl";
        char token[512]{};

        EXPECT_TRUE(ZIniFileParserSimpleTests::NextToken(&cursor, token));
        EXPECT_STREQ(token, "abc");
        EXPECT_TRUE(ZIniFileParserSimpleTests::NextToken(&cursor, token));
        EXPECT_STREQ(token, "def ghi");
        EXPECT_TRUE(ZIniFileParserSimpleTests::NextToken(&cursor, token));
        EXPECT_STREQ(token, "jkl");
        EXPECT_FALSE(ZIniFileParserSimpleTests::NextToken(&cursor, token));
    }

    TEST(ZIniFileParserSimple, ParseOptionLineSplitsNameAndArgsAtEquals)
    {
        char name[512]{};
        char args[512]{};

        ZIniFileParserSimpleTests::ParseOptionLine("  VideoMode = 1024 768 32   ", name, args);

        EXPECT_STREQ(name, "VideoMode");
        EXPECT_STREQ(args, "1024 768 32");
    }

    TEST(ZIniFileParserSimple, ParseOptionLineUsesFirstWhitespaceWhenEqualsIsAbsent)
    {
        char name[512]{};
        char args[512]{};

        ZIniFileParserSimpleTests::ParseOptionLine("ConsoleCmd stat fps   ", name, args);

        EXPECT_STREQ(name, "ConsoleCmd");
        EXPECT_STREQ(args, "stat fps");
    }

    TEST(ZIniFileParserSimple, CopyNameReturnsPointerToArguments)
    {
        char name[512]{};
        const char* source = "\tOptionName value";

        const char* args = ZIniFileParserSimpleTests::CopyName(name, source);

        EXPECT_STREQ(name, "OptionName");
        EXPECT_EQ(*args, ' ');
    }

    TEST(ZIniFileParserSimple, RemoveTrailingSpacesMatchesOriginalWhitespaceSet)
    {
        char text[] = "value \t\r\n";

        ZIniFileParserSimpleTests::RemoveTrailingSpaces(text);

        EXPECT_STREQ(text, "value");
        EXPECT_TRUE(ZIniFileParserSimpleTests::IsSpace(' '));
        EXPECT_TRUE(ZIniFileParserSimpleTests::IsSpace('\t'));
        EXPECT_TRUE(ZIniFileParserSimpleTests::IsSpace('\r'));
        EXPECT_TRUE(ZIniFileParserSimpleTests::IsSpace('\n'));
        EXPECT_FALSE(ZIniFileParserSimpleTests::IsSpace('\v'));
    }

    TEST(ZIniFileParserSimple, RemoveTrailingSpacesLeavesSingleSpaceLikeOriginalLoop)
    {
        char text[] = " ";

        ZIniFileParserSimpleTests::RemoveTrailingSpaces(text);

        EXPECT_STREQ(text, " ");
    }

    TEST(ZIniFileParserSimple, ParseOptionLineAssertsOnTooLongLine)
    {
        char name[512]{};
        char args[512]{};
        const std::string tooLong(0x1FF, 'a');

        EXPECT_THROW(
            ZIniFileParserSimpleTests::ParseOptionLine(tooLong.c_str(), name, args),
            std::runtime_error);
    }
}
