#include <Windows.h>
#include <Glacier/Startup/GlacierStartup.h>
#include <Glacier/System/ZSysInterfaceWintel.h>
#include <BuildInfo.h>
#include <cstdio>


namespace
{
    void PrintBuilInfo()
    {
        printf(R"(
 mmmmm                m    m   "      m                        
 #   "#  mmm          #    # mmm    mm#mm  mmmmm   mmm   m mm  
 #mmmm" #"  #    #    #mmmm#   #      #    # # #  "   #  #"  # 
 #   "m #""""         #    #   #      #    # # #  m"""#  #   # 
 #    " "#mm"    #    #    # mm#mm    "mm  # # #  "mm"#  #   # 

)");

        printf("ReHitman build %s (Git commit %s / branch %s) compiler %s\n",
            BuildInfo::g_psBuildTag,
            BuildInfo::g_psGitCommit,
            BuildInfo::g_psGitBranch,
            BuildInfo::g_psCompiler
        );
    }

#   ifndef NDEBUG
    void CreateDebugConsole()
    {
        AllocConsole();
        freopen_s((FILE**)stdout, "CONOUT$", "w", stdout);
        freopen_s((FILE**)stderr, "CONOUT$", "w", stderr);

        HANDLE hConsoleInput = GetStdHandle(STD_INPUT_HANDLE);
        DWORD lConsoleMode = 0;
        if (hConsoleInput != INVALID_HANDLE_VALUE && GetConsoleMode(hConsoleInput, &lConsoleMode))
        {
            lConsoleMode |= ENABLE_EXTENDED_FLAGS;
            lConsoleMode &= ~ENABLE_QUICK_EDIT_MODE;
            SetConsoleMode(hConsoleInput, lConsoleMode);
        }

        // The debug console and debugger are separate foreground windows. Keep the
        // engine running when focus moves between them and the render window.
        Glacier::g_lRunOutOfFocus = 1;
    }
#   endif
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
{
#   ifndef NDEBUG
    CreateDebugConsole(); // Not hbm code
#   endif

    PrintBuilInfo();      // Not hbm code
    using namespace Glacier;

    if (!IsDebuggerPresent())
    {
        return Glacier_RunNormal(reinterpret_cast<intptr_t>(hInstance), nShowCmd, lpCmdLine);
    }

    g_sProjectID = "hitman3";
    return Glacier_Main(reinterpret_cast<intptr_t>(hInstance), nShowCmd, lpCmdLine);
}
