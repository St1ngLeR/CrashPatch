#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

#include <dinput.h>

#include "injector/injector.hpp"

#include "cdmain.h"

#include "patch/global.h"
#include "patch/texlimit.h"
#include "patch/mp.h"
#include "patch/testdrive.h"
#include "patch/intrface.h"
#include "patch/textedit.h"
#include "patch/gameplay.h"
#include "patch/gammaramp.h"
#include "patch/vegetation.h"

using namespace std::chrono_literals;

HMODULE g_hModule = nullptr;

LONG WINAPI CrashHandler(EXCEPTION_POINTERS* pExceptionInfo)
{
    try
    {
        const std::string dumpPath = CDDir() + "\\minidumps\\";
        std::error_code ec;
        std::filesystem::create_directories(dumpPath, ec);

        const auto now = std::chrono::system_clock::now();
        const auto timestamp = std::chrono::system_clock::to_time_t(now);
        const std::string filename = dumpPath + "crashpatch_" +
            std::to_string(static_cast<long long>(timestamp)) + ".dmp";

        HANDLE hFile = CreateFileA(
            filename.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE)
        {
            MINIDUMP_EXCEPTION_INFORMATION minidumpInfo{};
            minidumpInfo.ExceptionPointers = pExceptionInfo;
            minidumpInfo.ThreadId = GetCurrentThreadId();
            minidumpInfo.ClientPointers = FALSE;
            MiniDumpWriteDump(
                GetCurrentProcess(), GetCurrentProcessId(), hFile,
                MiniDumpNormal, &minidumpInfo, nullptr, nullptr);
            CloseHandle(hFile);
        }
    }
    catch (...) {}

    return EXCEPTION_EXECUTE_HANDLER;
}

namespace
{
    // Configuration keys
    constexpr auto CONFIG_SECTION = "CrashPatch";
    constexpr auto KEY_PLAYER_IDLE = "PlayerIdleInPTB";
    constexpr auto KEY_TESTDRIVE_RESPAWN = "TestDriveRespawn";
    constexpr auto KEY_SKIP_TITLE = "SkipTitleScreen";
    constexpr auto KEY_SHOW_USERNAME = "ShowUserNameInMainMenu";
    constexpr auto KEY_SPEED_LIMITER = "EnableSpeedLimiter";
    constexpr auto KEY_SPEED_HACK = "AllowSpeedHack";
    constexpr auto KEY_TESTDRIVE_MP = "TestDriveInMultiplayer";
    constexpr auto KEY_RANDOM_PLATES = "AllowRandomNumPlates";
    constexpr auto KEY_DYNAMIC_SKYBOX = "DynamicSkyBox";
    constexpr auto KEY_VIGNETTE_GAMEPLAY = "ShowVignetteDuringGameplay";
    constexpr auto KEY_OIL_TIRES = "OilOnTires";
    constexpr auto KEY_ANIMATED_VEGETATION = "AnimatedVegetation";

    // Configuration structure
    struct PatchConfig
    {
        bool playerIdleInPTB = false;
        bool testDriveRespawn = false;
        bool skipTitleScreen = false;
        bool showUserNameInMainMenu = false;
        bool enableSpeedLimiter = false;
        bool allowSpeedHack = false;
        bool testDriveInMultiplayer = false;
        bool allowRandomNumPlates = false;
        bool dynamicSkyBox = false;
        bool showVignetteDuringGameplay = false;
        bool oilOnTires = false;
        bool animatedVegetation = false;

        static PatchConfig loadFromFile(const std::filesystem::path& configPath)
        {
            PatchConfig cfg;
            try
            {
                // Assume ini::open returns an object compatible with .get<int>(key)
                auto iniFile = ini::open(configPath.string());

                // Helper lambda to read boolean values (0/1) with default
                auto readBool = [&](const char* key, bool defaultValue) -> bool
                {
                    try
                    {
                        return iniFile[CONFIG_SECTION].get<int>(key) != 0;
                    }
                    catch (...)
                    {
                        return defaultValue;
                    }
                };

                auto readInt = [&](const char* key, int defaultValue) -> int
                {
                    try
                    {
                        return iniFile[CONFIG_SECTION].get<int>(key);
                    }
                    catch (...)
                    {
                        return defaultValue;
                    }
                };
                
                cfg.playerIdleInPTB = readBool(KEY_PLAYER_IDLE, false);
                cfg.testDriveRespawn = readBool(KEY_TESTDRIVE_RESPAWN, false);
                cfg.skipTitleScreen = readBool(KEY_SKIP_TITLE, false);
                cfg.showUserNameInMainMenu = readBool(KEY_SHOW_USERNAME, false);
                cfg.enableSpeedLimiter = readBool(KEY_SPEED_LIMITER, false);
                cfg.allowSpeedHack = readBool(KEY_SPEED_HACK, false);
                cfg.testDriveInMultiplayer = readBool(KEY_TESTDRIVE_MP, false);
                cfg.allowRandomNumPlates = readBool(KEY_RANDOM_PLATES, false);
                cfg.dynamicSkyBox = readBool(KEY_DYNAMIC_SKYBOX, false);
                cfg.showVignetteDuringGameplay = readBool(KEY_VIGNETTE_GAMEPLAY, false);
                cfg.oilOnTires = readBool(KEY_OIL_TIRES, false);
                cfg.animatedVegetation = readBool(KEY_ANIMATED_VEGETATION, false);
            }
            catch (...)
            {
                // Keep defaults when the optional configuration cannot be read.
            }
            return cfg;
        }
    };

    // Compile‑time hash of __TIME__ (original logic preserved)
    constexpr unsigned int hashTime()
    {
        const char* time = __TIME__;   // format "HH:MM:SS"
        unsigned int hash = 0;
        for (int i = 0; time[i] != '\0'; ++i)
            hash = hash * 31 + static_cast<unsigned int>(time[i]);
        return hash;
    }

    // Global flag to allow clean exit (if needed)
    std::atomic<bool> g_running{ true };
}

void Init()
{
    SetUnhandledExceptionFilter(CrashHandler);

    int gamever = hashTime();
    injector::WriteMemory<int>(0x485C86, gamever, true);
    injector::WriteMemory<int>(0x695432, gamever >> 16, true);
    injector::WriteMemory<short>(0x695434, 0, true);
    injector::WriteMemory<int>(0x69541C, gamever & 0xFFFF, true);

    // Load configuration from INI file
    wchar_t modulePath[MAX_PATH];
    GetModuleFileNameW(g_hModule, modulePath, MAX_PATH);
    std::filesystem::path moduleDir = std::filesystem::path(modulePath).parent_path();
    std::filesystem::path configPath = moduleDir / "CrashPatch.ini";
    PatchConfig cfg = PatchConfig::loadFromFile(configPath);

    AnimatedVegetationPatch::SetUpdateInterval(static_cast<DWORD>(10));
    AnimatedVegetationPatch::SetEnabled(cfg.animatedVegetation);

    // Apply one‑time patches
    skip_intro = cfg.skipTitleScreen; 

    if (cfg.showUserNameInMainMenu)
        ShowUserName();

    if (cfg.testDriveInMultiplayer)
        TestDriveInMultiplayer();

    if (cfg.showVignetteDuringGameplay)
        VignetteDuringGameplay();

    if (cfg.testDriveRespawn)
        TestDriveRespawn();

    // Always‑called one‑time patches (no condition)
    SaveContentUnlimit();
    FixLaunchParameters();
    NoPauseOnWindowNotFocused();
    ExtendedViewRange();
    NoOppsBombRun();
    FixNotAvailablePTP();
    FixCrash_GarageCurrLine();
    FinishScreenBlinds();
    CarColorSlider();
    CarCulling();
    TrackEditorSlopeLimit();
    ReplayShowHUD();
    LODImprovements();
    TestDriveOptions();
    MasterServerIP();
    HideTrackEditorHelp();
    BombRunHUD();
    FixObjectiveTextNewLineAppend();
    FixAfterRaceFinishPos();
    DamageFromExplosion();
    WreckingMissileLethalDamageFix();
    ColoredCarsOnRadar();
    AirTimeLogic();
    FixCrash_TrackEditorHiddenTileSelect();
    TrackEditorCheckpointIndexFix();
    DisableHeightDependentCarRespawn();
    DisableRpmtexDependency();
    SkipEventLoading();
    TestDriveTweaks();
    FixDriverModels();
    ExtendAISetupsLimit();
    SetupEventTimeSettings();
    FixMenuAmb();
    SkyboxBottomFaceFix();
    SoundSlotsFix();
    CustomizableGarageAmb();
    SecretBonusCash();
    TypoFix_WreckPerfectWin();
    EventParticipationCond();
    MissileCapacity();
    MissileFlightStabilityFix();
    MPKick();
    MultiplayerLobbyAmbienceTextDrawHook();
    FixCrash_MissileAmmo();
    SwitchToSpectator();
    DisableCarHorn();
    InputBoxCursorFix();
    InputBoxTextEdit();
    LookBackCamFix();
    SmoothedLoadingBar();
    AllCarsInMP();
    CareerProgressPercentFix();
    IronhorzeBumperFix();
    ScreenshotHUD();
    StuntScoreFix();
    StuntShowAirTime();
    PassTheBombPerfectWin();
    ScreenshotAlphaFix();   // by Fixik
    FixGarageBackFromEmptyTuningList();
    MinigunGameDBSValues();

    // --- Main loop ---
    while (g_running.load(std::memory_order_relaxed))
    {
        // Apply periodic patches (some conditional on config)
        if (cfg.playerIdleInPTB)
            PTBPlayerIdle();

        if (cfg.enableSpeedLimiter)
            CarSpeedLimiter();

        if (!cfg.allowSpeedHack)
            DisableCarSpeedHack();

        if (cfg.allowRandomNumPlates)
            RandomNumPlates();

        if (cfg.dynamicSkyBox)
            DynamicSkyBox();

        if (cfg.oilOnTires)
            OilEffect();

        // Always‑called periodic patches
        ChangeKeyboardLayout();
        VehicleBlastBomb();
        IntroMenu();
        HideUIInMenus();
        EnvSound();
        AftBurParams();
        NewRandomSeed();
        FixSelTrackPreview();
        HideUnusedElemsTrkLoad();
        NoDamage();
        MPFinishScreen();
        FixTaskbar();
        MaintainGammaRamp();

        std::this_thread::sleep_for(10ms);
    }
}