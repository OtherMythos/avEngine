#include "Logger/Log.h"
#include "System/Base.h"
#include "System/SystemSetup/SystemSetup.h"

#include <stdlib.h>
#include <vector>
#include <string>

#ifdef AV_PLAYER
extern "C" const char* avPlayerChooseProject();
#endif

#if defined(TARGET_APPLE_IPHONE) || defined(TARGET_ANDROID)
    //SDL provides the wrapped startup on mobile.
    #include <SDL3/SDL_main.h>
#endif

#if defined(TARGET_ANDROID)
    #include "System/OgreSetup/AndroidSetupHelper.h"
#endif

#ifdef WIN32

#include <windows.h>
#include <stdio.h>
#include <shellapi.h>
#include <atlstr.h>


//int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
//In future I can consider having a preprocessor definition to make sure the correct function is called.
int main(int argc, char **argv){
#else
int main(int argc, char **argv){
#endif

    std::vector<std::string> args;

#ifdef WIN32
    SetConsoleOutputCP(CP_UTF8);
    //Windows makes things nice and complicated, and this was the first way I found to get arguments from the user.
    LPWSTR *szArglist;
    int nArgs;
    int i;

    szArglist = CommandLineToArgvW(GetCommandLineW(), &nArgs);
    if (NULL == szArglist)
    {
        wprintf(L"CommandLineToArgvW failed\n");
        return 0;
    }
    else for (i = 0; i < nArgs; i++) {
        args.push_back(std::string(CW2A(szArglist[i])));
    }

    LocalFree(szArglist);
#else
    for(int i = 0; i < argc; i++){
        args.push_back(std::string(argv[i]));
    }
#endif

#ifdef AV_PLAYER
    const char* playerProject = avPlayerChooseProject();
    if(!playerProject) return 0;
    args.insert(args.begin() + 1, playerProject);
#endif

    //Initialised here rather than at the top of main so --logFile can redirect the
    //log destination. Nothing above this point logs through the AV logger.
    AV::Log::Init(AV::SystemSetup::getLogFilePathFromArgs(args));

    #if defined(TARGET_ANDROID)
        //Do this so I'm able to proper read setup files
        AV::AndroidSetupHelper::setupAndroidAssetManager();
    #endif

    AV::SystemSetup::setup(args);

    AV::Base base;
    while(base.isOpen()){
        base.update();
    }

    base.shutdown();

    const int exitCode = base.getExitCode();

    AV::Log::Shutdown();

    return exitCode;
}
