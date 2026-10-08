#include <Windows.h>
#include <Glacier/Startup/GlacierStartup.h>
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
