// Modifications for iOS platform by Felix Tudoran (c) 2026
// These changes apply only to the iOS adaptation.
// Original code from the OpenClaw project: https://github.com/pjasicek/OpenClaw
// The original project is licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#include "BaseGameApp.h"
#include "MainLoop.h"
#include <fstream>

#if !(defined(__ANDROID__) || defined(__WINDOWS__))
#include <pwd.h>
#include <unistd.h>
#include <sys/stat.h>
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

int RunGameEngine(int argc, char** argv)
{
    if (SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH) != 0)
    {
        LOG_WARNING("Failed to set high priority class to this process");
    }

    std::string userDirectory = "";

#if defined(__ANDROID__)
    userDirectory = "/sdcard/claw/";
#elif defined(__WINDOWS__)
    userDirectory = "";
#else
    const char* homedir;

    if ((homedir = getenv("HOME")) == NULL) 
    {
        homedir = getpwuid(getuid())->pw_dir;
    }
    assert(homedir != NULL);

#if defined(__APPLE__) && TARGET_OS_IPHONE
    userDirectory = std::string(homedir) + "/Documents/Claw/";
    // Create the directory if it doesn't exist; iOS removes it automatically on uninstall
    mkdir(userDirectory.c_str(), 0755);
#else
    userDirectory = std::string(homedir) + "/.config/openclaw/";
#endif

#endif

    LOG("Looking for: " + userDirectory + "config.xml");

#if !(defined(__APPLE__) && TARGET_OS_IPHONE)
    // Temporary hack - always prefer config in the same folder as binary to default config
    if (TryToFindFile("config.xml"))
    {
        // File was found in a working directory
        userDirectory = "";
    }
#endif

    LOG("Expecting config.xml in path: " + userDirectory + "config.xml");

    // Load options
    if (!g_pApp->LoadGameOptions(std::string(userDirectory + "config.xml").c_str()))
    {
        LOG_ERROR("Could not load game options. Exiting.");
        return -1;
    }

    g_pApp->GetGameConfig()->userDirectory = userDirectory;

#if defined(__APPLE__) && TARGET_OS_IPHONE
    // On iOS, assets live in the same Claw folder as config.xml (Files app > On My iPhone > OpenClaw Engine Unofficial > Claw)
    if (g_pApp->GetGameConfig()->assetsFolder.empty())
    {
        g_pApp->GetGameConfig()->assetsFolder = userDirectory;
    }
#endif

    std::string savesFilePath = g_pApp->GetGameConfig()->userDirectory + g_pApp->GetGameConfig()->savesFile;
    LOG("Loaded with:\n\tConfig File: " + userDirectory + "config.xml" + "\n\tSaves File: " + savesFilePath);

    // Initialize game instance
    if (!g_pApp->Initialize(argc, argv))
    {
        LOG_ERROR("Failed to initialize. Exiting.");
        return -1;
    }

    // Run the game
    return g_pApp->Run();
}

bool TryToFindFile(const char *path) {
    {
        std::ifstream f(path);
        if (f.good()) {
            return true;
        }
    }
#ifdef __EMSCRIPTEN__
    // File does not exist. Try to download
    emscripten_wget(path, path);
    {
        // Check is file downloaded
        std::ifstream f(path);
        if (f.good()) {
            return true;
        }
    }
#endif
    return false;
}
