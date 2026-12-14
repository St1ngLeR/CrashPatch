#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

/* Gameplay patches */

float vehicleblast_timer;

bool AftBurParams_init;

std::string aftbur_fullpath;

double expldam = -300000000;

// Keep the default plate names at index zero: this is the original game policy
// used by multiplayer and non-race loading/menu states. Additional entries are
// discovered once through Crashday's native directory-enumeration functions.
std::vector<std::string> numplates_l = { "l_def.tga" };
std::vector<std::string> numplates_s = { "s_def.tga" };
std::vector<std::string> numplates_u = { "u_def.tga" };
bool RandomNumPlates_init = false;

// Mirrors the original function: -1 means choose randomly on every call, 0
// means use the stock *_def.tga entry. Updated after applying the current tick.
static int numplate_index = -1;


const char* oileffect_key = "OILWARNING";
const char* oileffect_section = "gametext/hud.txt";

float old_latforce[255] = { 0 };
float old_tractionat90[255] = { 0 };
float oileffect_latforce[255] = { 0 };
float oileffect_tractionat90[255] = { 0 };
bool oileffect_init[255] = { false };

float oileffect_latforce_subtract = 0.5f;
float oileffect_tractionat90_subtract = 0.05f;
float oileffect_subtract_multiplier = 5.f;

const char* nodamage_key = "COUNTERNONE";
const char* nodamage_section = "gametext/general.txt";
const char* nodamage_value = "-1";

bool NoDamage_init;


void __declspec(naked) a_VehicleBlastBomb()
{
    __asm
    {
        mov eax, esi
        push[esp + 0x14]
        call sub_509AA0
        mov eax, [esp + 0x90]
        jmp loc_508FA6

        sub_509AA0 :
        push 0x509AA0
            retn

            loc_508FA6 :
        push 0x508FA6
            retn
    }
}

void __declspec(naked) a_Test()
{
    __asm
    {
        call sub_504CE0
        mov eax, [esp + 0x9E8]
        fstp dword ptr [esp + 0x9EC]
        call sub_504DA0
        jmp loc_4FAFA0

    sub_504CE0:
        push 0x504CE0
        retn

    sub_504DA0:
        push 0x504DA0
        retn

    loc_4FAFA0:
        push 0x4FAFA0
        retn
    }
}

void __declspec(naked) a_DamageFromExplosion()
{
    __asm
    {
        fld dword ptr [eax + 0x65F0]
        fdiv dword ptr [eax + 0x944]
        fmul qword ptr [expldam]
        faddp st(1), st(0)
        jmp loc_5C05C6

    loc_5C05C6:
        push 0x5C05C6
        retn
    }
}

namespace StuntShowAirTimePatch
{
    constexpr DWORD kGameVarControl = 0x7A8D34;
    constexpr DWORD kFlightControl = 0x7A8D38;
    constexpr DWORD kTimeLimitControl = 0x7A8D3C;
    constexpr DWORD kCurrentEventInfo = 0x7A8800;
    constexpr DWORD kSavedStuntShowInfo = 0x7A8B08;
    constexpr DWORD kGameModeId = 0x7A87FC;

    const char* kAirTimeGameVar = "stunt-airtime";
    const char* kTimeLimitGameVar = "stunt-timelimit";


    void NativeStringCreate(int* object, const char* value)
    {
        if (!object || !value)
            return;

        std::memset(object, 0, sizeof(int) * 4);
        const char* source = value;
        __asm
        {
            mov eax, object
            mov edx, source
            mov ebx, 0FFFFFFFFh
            mov ecx, 69586Ch
            call ecx
        }
    }

    void NativeStringDestroy(int* object)
    {
        if (!object)
            return;

        __asm
        {
            mov eax, object
            mov ecx, 6959C9h
            call ecx
        }
    }

    bool IsReadableRange(const void* address, size_t size)
    {
        if (!address || size == 0)
            return false;

        const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
        const uintptr_t end = begin + size;
        if (end < begin)
            return false;

        uintptr_t cursor = begin;
        while (cursor < end)
        {
            MEMORY_BASIC_INFORMATION mbi = {};
            if (!VirtualQuery(reinterpret_cast<const void*>(cursor), &mbi, sizeof(mbi)))
                return false;
            if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) ||
                (mbi.Protect & 0xFF) == PAGE_NOACCESS ||
                (mbi.Protect & 0xFF) == PAGE_EXECUTE)
                return false;

            const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            if (regionEnd <= cursor)
                return false;
            cursor = (regionEnd < end) ? regionEnd : end;
        }
        return true;
    }

    std::string ReadNativeStringObject(const void* objectAddress)
    {
        if (!IsReadableRange(objectAddress, sizeof(DWORD) * 3))
            return std::string();

        const DWORD* object = static_cast<const DWORD*>(objectAddress);
        const DWORD storage = object[0];
        const DWORD offset = object[1];
        const DWORD length = object[2];

        if (!storage || length == 0 || length > 65536)
            return std::string();

        const uintptr_t storageAddress = static_cast<uintptr_t>(storage);
        const uintptr_t dataAddress = storageAddress + static_cast<uintptr_t>(offset) + 0x0C;
        if (dataAddress < storageAddress ||
            !IsReadableRange(reinterpret_cast<const void*>(dataAddress), length))
            return std::string();

        return std::string(reinterpret_cast<const char*>(dataAddress), length);
    }

    std::string ReadDropdownValue(DWORD controlSlot)
    {
        void* control = injector::ReadMemory<void*>(controlSlot);
        if (!control)
            return std::string();

        int value[4] = {};
        __asm
        {
            mov eax, control
            lea edx, value
            mov ecx, 4B4050h
            call ecx
        }

        const std::string result = ReadNativeStringObject(value);
        NativeStringDestroy(value);
        return result;
    }

    void SetDropdownValue(DWORD controlSlot, const std::string& value)
    {
        void* control = injector::ReadMemory<void*>(controlSlot);
        if (!control || value.empty())
            return;

        int nativeValue[4] = {};
        NativeStringCreate(nativeValue, value.c_str());
        __asm
        {
            mov eax, control
            lea edx, nativeValue
            mov ecx, 4B37B0h
            call ecx
        }
        NativeStringDestroy(nativeValue);
    }

    int ParseSeconds(const std::string& value, int fallback)
    {
        if (value.empty())
            return fallback;
        try
        {
            return std::stoi(value);
        }
        catch (...)
        {
            return fallback;
        }
    }

    int ReadSelectedTimeLimit()
    {
        const int value = ParseSeconds(ReadDropdownValue(kTimeLimitControl), 180);
        return (value == 120 || value == 180 || value == 300) ? value : 180;
    }

    std::string ReplaceEventToken(const std::string& input,
        const std::string& key, const std::string& value)
    {
        std::istringstream stream(input);
        std::string token;
        std::string output;
        bool written = false;

        while (stream >> token)
        {
            const size_t equals = token.find('=');
            const bool isTarget = equals != std::string::npos &&
                token.compare(0, equals, key) == 0;

            if (isTarget)
            {
                if (!value.empty() && !written)
                {
                    if (!output.empty()) output += ' ';
                    output += key + "=" + value;
                    written = true;
                }
                continue;
            }

            if (!output.empty()) output += ' ';
            output += token;
        }

        if (!value.empty() && !written)
        {
            if (!output.empty()) output += ' ';
            output += key + "=" + value;
        }
        return output;
    }

    void SetDropdownCaption(DWORD controlSlot, const char* caption)
    {
        void* control = injector::ReadMemory<void*>(controlSlot);
        if (!control || !caption)
            return;

        int source[4] = {};
        int copy[4] = {};
        NativeStringCreate(source, caption);
        __asm
        {
            mov ecx, 0FFFFFFFFh
            lea edx, source
            lea eax, copy
            xor ebx, ebx
            mov esi, 696097h
            call esi

            mov edx, eax
            mov eax, control
            mov edi, [eax + 164h]
            call dword ptr [edi + 4]
        }
        NativeStringDestroy(copy);
        NativeStringDestroy(source);
    }

    void AddDropdownOption(void* control, const std::string& value,
        const std::string& label)
    {
        if (!control)
            return;

        int noneValue[4] = {};
        int nativeLabel[4] = {};
        int nativeValue[4] = {};
        NativeStringCreate(noneValue, "NONE");
        NativeStringCreate(nativeLabel, label.c_str());
        NativeStringCreate(nativeValue, value.c_str());

        __asm
        {
            mov eax, control
            lea edx, nativeValue
            lea ebx, nativeLabel
            lea ecx, noneValue
            mov esi, 4B3460h
            call esi
        }

        NativeStringDestroy(nativeValue);
        NativeStringDestroy(nativeLabel);
        NativeStringDestroy(noneValue);
    }

    void ResetDropdown(void* control, int count)
    {
        if (!control)
            return;

        __asm
        {
            mov eax, control
            mov ecx, 4B26F0h
            call ecx

            mov eax, control
            mov edx, count
            mov ebx, 0FFFFFFFFh
            mov ecx, 4B2790h
            call ecx
        }
    }

    std::string ReadCurrentEventInfo()
    {
        return GetString(injector::ReadMemory<void*>(kCurrentEventInfo));
    }

    int ClampFlightTime(int desired, int totalLimit)
    {
        const int maximum = totalLimit - 60;
        if (maximum < 60)
            return 60;

        if (desired < 60)
            desired = 60;
        if (desired > maximum)
            desired = maximum;
        desired = (desired / 60) * 60;
        if (desired < 60)
            desired = 60;
        return desired;
    }

    void RebuildFlightTimeOptions(int preferredFlightSeconds)
    {
        void* flightControl = injector::ReadMemory<void*>(kFlightControl);
        if (!flightControl)
            return;

        const int totalLimit = ReadSelectedTimeLimit();
        const int count = (totalLimit / 60) - 1;
        if (count < 1)
            return;

        const int selectedFlight = ClampFlightTime(preferredFlightSeconds, totalLimit);
        ResetDropdown(flightControl, count);

        const std::string minutesFormat = LocStr(
            "CrashPatch.seltrack", "AIRTIMEMINUTES");
        for (int minute = 1; minute < (totalLimit / 60); ++minute)
        {
            const int seconds = minute * 60;
            const std::string label = FormatStr(minutesFormat, minute);
            AddDropdownOption(flightControl, std::to_string(seconds), label);
        }

        SetDropdownValue(kFlightControl, std::to_string(selectedFlight));
    }

    void RestoreAirTimeSelectionFromEvent()
    {
        const BYTE modeId = injector::ReadMemory<BYTE>(kGameModeId);
        if (modeId != 1)
            return;

        const auto params = ParseEventInfo(ReadCurrentEventInfo());
        if (GetStringEventParam(params, "gamevar") == kTimeLimitGameVar &&
            GetStringEventParam(params, "winningcond") == "stunt-airtime")
        {
            AllocString(0x7A8D8C, kAirTimeGameVar);
            SetDropdownValue(kGameVarControl, kAirTimeGameVar);
        }
    }

    void PopulateTimeLimitDropdown(int dropdownIndex)
    {
        int descriptor[4] = {};
        NativeStringCreate(descriptor, kTimeLimitGameVar);

        __asm
        {
            mov eax, dropdownIndex
            lea edx, descriptor
            mov ebx, 1
            mov ecx, 57EAB0h
            call ecx
        }

        NativeStringDestroy(descriptor);
    }

    void NormalizeStuntShowEventInfo()
    {
        const BYTE modeId = injector::ReadMemory<BYTE>(kGameModeId);
        if (modeId != 1)
            return;

        std::string info = ReadCurrentEventInfo();
        if (info.empty())
            return;

        if (ReadDropdownValue(kGameVarControl) == kAirTimeGameVar)
        {
            const int totalLimit = ReadSelectedTimeLimit();
            int flight = ParseSeconds(ReadDropdownValue(kFlightControl), 60);
            flight = ClampFlightTime(flight, totalLimit);

            info = ReplaceEventToken(info, "gamevar", kTimeLimitGameVar);
            info = ReplaceEventToken(info, "gamemodetime", std::to_string(totalLimit));
            info = ReplaceEventToken(info, "gamemodevalue", "");
            info = ReplaceEventToken(info, "winningcond", "stunt-airtime");
            info = ReplaceEventToken(info, "winningcondvalue", std::to_string(flight));
        }
        else
        {
            const auto params = ParseEventInfo(info);
            if (GetStringEventParam(params, "winningcond") == "stunt-airtime")
            {
                info = ReplaceEventToken(info, "winningcond", "");
                info = ReplaceEventToken(info, "winningcondvalue", "");
            }
        }

        AllocString(kCurrentEventInfo, info);
        AllocString(kSavedStuntShowInfo, info);
    }

    void InitializeFlightTimeDropdown()
    {
        if (injector::ReadMemory<BYTE>(kGameModeId) != 1)
        {
            return;
        }

        const auto params = ParseEventInfo(ReadCurrentEventInfo());
        const bool savedAirTime =
            GetStringEventParam(params, "gamevar") == kTimeLimitGameVar &&
            GetStringEventParam(params, "winningcond") == "stunt-airtime";
        const bool selectedAirTime =
            ReadDropdownValue(kGameVarControl) == kAirTimeGameVar;

        if (!selectedAirTime && !savedAirTime)
        {
            return;
        }

        if (savedAirTime && !selectedAirTime)
            RestoreAirTimeSelectionFromEvent();

        if (ReadDropdownValue(kGameVarControl) != kAirTimeGameVar)
        {
            return;
        }
        PopulateTimeLimitDropdown(1);
        PopulateTimeLimitDropdown(2);
        SetDropdownCaption(kFlightControl, LocStr(
            "gametext/hud.txt", "MAINVALUESTUNTAIRTIME"));

        const int totalLimit = GetIntEventParam(params, "gamemodetime", 180);
        if (totalLimit == 120 || totalLimit == 180 || totalLimit == 300)
            SetDropdownValue(kTimeLimitControl, std::to_string(totalLimit));

        int preferred = GetIntEventParam(params, "winningcondvalue", 60);
        RebuildFlightTimeOptions(preferred);
        NormalizeStuntShowEventInfo();
    }

    void AddAirTimeVariationOption()
    {
        if (injector::ReadMemory<BYTE>(kGameModeId) != 1)
            return;

        void* gameVarControl = injector::ReadMemory<void*>(kGameVarControl);
        if (!gameVarControl)
            return;

        const std::string label = LocStr(
            "gametext/hud.txt", "MAINVALUESTUNTAIRTIME");
        AddDropdownOption(gameVarControl, kAirTimeGameVar, label);
    }

    bool IsAirTimeActive()
    {
        return injector::ReadMemory<BYTE>(kGameModeId) == 1 &&
            ReadDropdownValue(kGameVarControl) == kAirTimeGameVar;
    }

    void SerializeAndNormalizeCurrentEvent()
    {
        __asm
        {
            mov ecx, 584510h
            call ecx
        }
        NormalizeStuntShowEventInfo();
    }

    int OnFlightTimeChanged(unsigned char eventCode)
    {
        if ((eventCode == 3 || eventCode == 5) && IsAirTimeActive())
        {
            SerializeAndNormalizeCurrentEvent();
        }
        return eventCode;
    }

    int OnFlightTimeLimitChanged(unsigned char eventCode)
    {
        if (eventCode != 3 && eventCode != 5)
            return eventCode;
        if (!IsAirTimeActive())
            return eventCode;
        const int currentFlight = ParseSeconds(ReadDropdownValue(kFlightControl), 60);
        RebuildFlightTimeOptions(currentFlight);
        SerializeAndNormalizeCurrentEvent();
        return eventCode;
    }

    int ReplaceResultRowValue(int resultStringObject, int playerIndex)
    {
        if (injector::ReadMemory<BYTE>(0x7CBFD0) != 1 ||
            injector::ReadMemory<BYTE>(0x7CBFE1) != 3)
            return 0;

        if (resultStringObject < 0x10000 || playerIndex < 0)
            return 0;

        const DWORD playerCount = injector::ReadMemory<BYTE>(0x7BC9EC);
        if (!playerCount || static_cast<DWORD>(playerIndex) >= playerCount)
            return 0;

        const DWORD playersArray = injector::ReadMemory<DWORD>(0x78CEE0);
        if (playersArray < 0x10000 || playersArray > 0x7FFF0000)
            return 0;

        const uintptr_t playerSlotAddress =
            static_cast<uintptr_t>(playersArray) +
            static_cast<uintptr_t>(playerIndex) * 8 + 4;
        if (!IsReadableRange(reinterpret_cast<const void*>(playerSlotAddress), sizeof(DWORD)))
            return 0;

        const DWORD playerInfo = injector::ReadMemory<DWORD>(
            static_cast<DWORD>(playerSlotAddress));
        if (playerInfo < 0x10000 || playerInfo > 0x7FFF0000)
            return 0;

        const DWORD playerData = playerInfo + 0x7990;
        const DWORD flightTimeAddress = playerData + 0x1D10;
        if (flightTimeAddress < playerData ||
            !IsReadableRange(reinterpret_cast<const void*>(flightTimeAddress), sizeof(float)))
            return 0;

        const float flightTime = injector::ReadMemory<float>(flightTimeAddress);
        if (!(flightTime >= 0.0f && flightTime <= 360000.0f))
            return 0;

        typedef int(__stdcall* FormatRaceTimeFn)(float, int, char);
        const auto formatRaceTime = reinterpret_cast<FormatRaceTimeFn>(0x00484C80);
        char timeText[32] = {};
        formatRaceTime(flightTime, reinterpret_cast<int>(timeText), 1);
        if (!timeText[0])
            return 0;

        int nativeTimeText[4] = {};
        NativeStringCreate(nativeTimeText, timeText);
        __asm
        {
            mov eax, resultStringObject
            lea edx, nativeTimeText
            mov ecx, 695F1Dh
            call ecx
        }
        NativeStringDestroy(nativeTimeText);
        return 1;
    }

}

int __fastcall PassTheBombPerfectWin_TopControlCallback(void* control, unsigned char eventCode);

namespace PassTheBombPerfectWinPatch
{
    constexpr DWORD kVariationControl = 0x7A8D34; // swtModeOptions1, moved to Winning condition for PTB
    constexpr DWORD kCurrentEventInfo = 0x7A8800;
    constexpr DWORD kSavedPassTheBombInfo = 0x7A8B58;
    constexpr DWORD kGameModeId = 0x7A87FC;

    const char* kGameVar = "ptb-default";
    const char* kDefaultValue = "none";
    const char* kPerfectWinValue = "ptb-perfectwin";

    std::string ReadCurrentEventInfo()
    {
        return StuntShowAirTimePatch::ReadCurrentEventInfo();
    }

    std::string ReadPassTheBombEventInfo()
    {
        std::string info = ReadCurrentEventInfo();
        auto params = ParseEventInfo(info);
        if (GetStringEventParam(params, "gamevar") != kGameVar)
        {
            const std::string saved = GetString(
                injector::ReadMemory<void*>(kSavedPassTheBombInfo));
            const auto savedParams = ParseEventInfo(saved);
            if (GetStringEventParam(savedParams, "gamevar") == kGameVar)
            {
                info = saved;
                AllocString(kCurrentEventInfo, info);
            }
        }
        if (info.empty())
            info = "gamevar=ptb-default";
        return info;
    }

    void ForceMultiplayerDefaultEventInfo()
    {
        if (injector::ReadMemory<BYTE>(kGameModeId) != 6 || !CDNetwork())
            return;

        std::string info = ReadPassTheBombEventInfo();
        info = StuntShowAirTimePatch::ReplaceEventToken(info, "gamevar", kGameVar);
        info = StuntShowAirTimePatch::ReplaceEventToken(info, "winningcond", "");
        info = StuntShowAirTimePatch::ReplaceEventToken(info, "winningcondvalue", "");
        AllocString(kCurrentEventInfo, info);
    }

    void SetNativeVariationControlCallback(void* control)
    {
        if (!control)
            return;

        void* callback = reinterpret_cast<void*>(0x00589A80);
        __asm
        {
            mov eax, control
            mov edx, callback
            mov ecx, 497060h
            call ecx
        }
    }

    void SetControlVisible(DWORD controlSlot)
    {
        void* control = injector::ReadMemory<void*>(controlSlot);
        if (!control)
            return;

        __asm
        {
            mov eax, control
            mov dl, 1
            call sub_4970E0
            jmp visible_done

        sub_4970E0:
            push 4970E0h
            retn

        visible_done:
        }
    }

    void SetVariationControlCallback(void* control)
    {
        if (!control)
            return;

        void* callback = reinterpret_cast<void*>(
            &PassTheBombPerfectWin_TopControlCallback);
        __asm
        {
            mov eax, control
            mov edx, callback
            mov ecx, 497060h
            call ecx
        }
    }

    void InitializeNativeVariationControl()
    {
        int descriptor[4] = {};
        StuntShowAirTimePatch::NativeStringCreate(descriptor, "winningcond");

        __asm
        {
            push ebx
            mov eax, 0
            lea edx, descriptor
            mov ebx, 6
            mov ecx, 57EAB0h
            call ecx
            pop ebx
        }

        StuntShowAirTimePatch::NativeStringDestroy(descriptor);
    }

    void NormalizeEventInfo()
    {
        if (injector::ReadMemory<BYTE>(kGameModeId) != 6)
            return;

        if (CDNetwork())
        {
            ForceMultiplayerDefaultEventInfo();
            return;
        }

        std::string info = ReadPassTheBombEventInfo();
        info = StuntShowAirTimePatch::ReplaceEventToken(info, "gamevar", kGameVar);

        const auto params = ParseEventInfo(info);
        const std::string existingCondition = GetStringEventParam(params, "winningcond");
        const std::string selected = StuntShowAirTimePatch::ReadDropdownValue(kVariationControl);

        if (selected == kPerfectWinValue ||
            (selected.empty() && existingCondition == kPerfectWinValue))
        {
            info = StuntShowAirTimePatch::ReplaceEventToken(
                info, "winningcond", kPerfectWinValue);
        }
        else if (selected == kDefaultValue ||
            (selected.empty() && existingCondition == kDefaultValue))
        {
            info = StuntShowAirTimePatch::ReplaceEventToken(info, "winningcond", "");
            info = StuntShowAirTimePatch::ReplaceEventToken(info, "winningcondvalue", "");
        }

        AllocString(kCurrentEventInfo, info);
        AllocString(kSavedPassTheBombInfo, info);
    }

    bool InitializeVariationDropdown()
    {
        if (injector::ReadMemory<BYTE>(kGameModeId) != 6)
            return false;

        void* control = injector::ReadMemory<void*>(kVariationControl);
        if (CDNetwork())
        {
            ForceMultiplayerDefaultEventInfo();
            SetNativeVariationControlCallback(control);
            return false;
        }
        if (!control)
            return false;

        std::string info = ReadPassTheBombEventInfo();
        info = StuntShowAirTimePatch::ReplaceEventToken(info, "gamevar", kGameVar);
        AllocString(kCurrentEventInfo, info);
        AllocString(kSavedPassTheBombInfo, info);

        InitializeNativeVariationControl();

        StuntShowAirTimePatch::ResetDropdown(control, 2);
        StuntShowAirTimePatch::AddDropdownOption(
            control, kDefaultValue, LocStr("CrashPatch.seltrack", "VARPTBDEFAULT"));
        StuntShowAirTimePatch::AddDropdownOption(
            control, kPerfectWinValue, LocStr("CrashPatch.seltrack", "VARPTBPERFECTWIN"));
        StuntShowAirTimePatch::SetDropdownCaption(
            kVariationControl, LocStr("CrashPatch.seltrack", "PTBGAMETYPENAME"));

        const auto params = ParseEventInfo(info);
        const bool perfectWin =
            GetStringEventParam(params, "winningcond") == kPerfectWinValue;
        StuntShowAirTimePatch::SetDropdownValue(
            kVariationControl, perfectWin ? kPerfectWinValue : kDefaultValue);
        SetVariationControlCallback(control);
        SetControlVisible(kVariationControl);
        NormalizeEventInfo();
        return true;
    }

    void SerializeAndNormalizeCurrentEvent()
    {
        __asm
        {
            mov ecx, 584510h
            call ecx
        }
        NormalizeEventInfo();
    }

    int OnVariationChanged(unsigned char eventCode)
    {
        if ((eventCode == 3 || eventCode == 5) &&
            injector::ReadMemory<BYTE>(kGameModeId) == 6)
        {
            const std::string selected =
                StuntShowAirTimePatch::ReadDropdownValue(kVariationControl);
            if (selected == kDefaultValue || selected == kPerfectWinValue)
                SerializeAndNormalizeCurrentEvent();
        }
        return eventCode;
    }
}

int __fastcall PassTheBombPerfectWin_TopControlCallback(
    void* control, unsigned char eventCode)
{
    if (injector::ReadMemory<BYTE>(PassTheBombPerfectWinPatch::kGameModeId) == 6 &&
        !CDNetwork())
        return PassTheBombPerfectWinPatch::OnVariationChanged(eventCode);

    typedef int(__fastcall* NativeGameVarCallback)(void*, unsigned char);
    const auto nativeCallback = reinterpret_cast<NativeGameVarCallback>(0x00589A80);
    return nativeCallback(control, eventCode);
}

extern "C" void __cdecl PassTheBombPerfectWin_BeforeNativeRebuild_C()
{
    PassTheBombPerfectWinPatch::ForceMultiplayerDefaultEventInfo();
}

extern "C" void __cdecl PassTheBombPerfectWin_AfterNativeRebuild_C()
{
    PassTheBombPerfectWinPatch::InitializeVariationDropdown();
}

static volatile BYTE g_PassTheBombShiftNativeRows = 0;

extern "C" int __cdecl PassTheBombPerfectWin_ShouldShiftNativeRows_C()
{
    return CDNetwork() ? 0 : 1;
}

void __declspec(naked) PassTheBomb_ShiftNativeRowIndexHook()
{
    __asm
    {
        pushfd
        pushad
        call PassTheBombPerfectWin_ShouldShiftNativeRows_C
        mov byte ptr [g_PassTheBombShiftNativeRows], al
        popad
        popfd

        pushfd
        cmp byte ptr [g_PassTheBombShiftNativeRows], 0
        je no_shift
        inc eax
    no_shift:
        popfd
        push 57EAB0h
        retn
    }
}

void __declspec(naked) PassTheBombPerfectWin_EnterFromModeListHook()
{
    __asm
    {
        pushfd
        pushad
        call PassTheBombPerfectWin_BeforeNativeRebuild_C
        popad
        popfd

        call sub_583820

        pushfd
        pushad
        call PassTheBombPerfectWin_AfterNativeRebuild_C
        popad
        popfd
        ret

    sub_583820:
        push 583820h
        retn
    }
}

extern "C" void __cdecl StuntShowAirTime_AddOption_C()
{
    StuntShowAirTimePatch::AddAirTimeVariationOption();
}

extern "C" void __cdecl StuntShowAirTime_NormalizeEvent_C()
{
    StuntShowAirTimePatch::NormalizeStuntShowEventInfo();
    PassTheBombPerfectWinPatch::NormalizeEventInfo();
}

void __declspec(naked) StuntShowAirTime_AddOptionHook()
{
    __asm
    {
        pushad
        call StuntShowAirTime_AddOption_C
        popad
        call sub_6959C9
        ret

    sub_6959C9:
        push 6959C9h
        ret
    }
}

void __declspec(naked) StuntShowAirTime_SerializeHook()
{
    __asm
    {
        pushad
        call sub_584510
        mov [esp + 28], eax

        pushad
        call StuntShowAirTime_NormalizeEvent_C
        popad

        popad
        ret

    sub_584510:
        push 584510h
        ret
    }
}

int __fastcall StuntShowAirTime_FlightTimeCallback(void* /*control*/, unsigned char eventCode)
{
    return StuntShowAirTimePatch::OnFlightTimeChanged(eventCode);
}

int __fastcall StuntShowAirTime_TimeLimitCallback(void* /*control*/, unsigned char eventCode)
{
    return StuntShowAirTimePatch::OnFlightTimeLimitChanged(eventCode);
}

extern "C" void __cdecl StuntShowAirTime_BeforeNativeRebuild_C()
{
    StuntShowAirTimePatch::NormalizeStuntShowEventInfo();
    PassTheBombPerfectWinPatch::NormalizeEventInfo();
}

extern "C" void __cdecl StuntShowAirTime_AfterNativeRebuild_C()
{
    StuntShowAirTimePatch::InitializeFlightTimeDropdown();
    PassTheBombPerfectWinPatch::InitializeVariationDropdown();
}

void __declspec(naked) StuntShowAirTime_NativeRebuildHook()
{
    __asm
    {
        pushfd
        pushad
        call StuntShowAirTime_BeforeNativeRebuild_C
        popad
        popfd

        call sub_583820

        pushfd
        pushad
        call StuntShowAirTime_AfterNativeRebuild_C
        popad
        popfd
        ret

    sub_583820:
        push 0x583820
        retn
    }
}

void __declspec(naked) StuntShowAirTime_ReturnFromTrackRebuildHook()
{
    __asm
    {
        pushfd
        pushad
        call PassTheBombPerfectWin_BeforeNativeRebuild_C
        popad
        popfd

        call sub_583820

        pushfd
        pushad
        call StuntShowAirTime_AfterNativeRebuild_C
        popad
        popfd
        ret

    sub_583820:
        push 0x583820
        retn
    }
}

void __declspec(naked) StuntShowAirTime_EnterFromModeListHook()
{
    __asm
    {
        call sub_583820

        pushfd
        pushad
        call StuntShowAirTime_AfterNativeRebuild_C
        popad
        popfd
        ret

    sub_583820:
        push 0x583820
        retn
    }
}

extern "C" int __cdecl AirTimeResultRowValue_C(int resultStringObject, int playerIndex)
{
    return StuntShowAirTimePatch::ReplaceResultRowValue(resultStringObject, playerIndex);
}

void __declspec(naked) AirTimeResultRowValueHook()
{
    __asm
    {
        mov al, byte ptr ds:[7CBFD0h]
        cmp al, 1
        jne original_case
        cmp byte ptr ds:[7CBFE1h], 3
        jne original_case

        mov ecx, dword ptr [edx + 7BCA04h]

        pushad
        lea eax, [esp + 120h]
        push esi
        push eax
        call AirTimeResultRowValue_C
        add esp, 8

        mov dword ptr [esp + 1Ch], eax
        popad
        test eax, eax
        jz loc_57462A

        jmp loc_574678

    original_case:
        cmp al, 1
        jne loc_57477F
        jmp loc_57462A

    loc_57462A:
        push 57462Ah
        retn

    loc_574678:
        push 574678h
        retn

    loc_57477F:
        push 57477Fh
        retn
    }
}

void StuntShowAirTime()
{
    injector::WriteMemory<DWORD>(0x57EB60, 5, true);
    injector::MakeCALL(0x57EDA0, StuntShowAirTime_AddOptionHook, true);

    injector::MakeCALL(0x589B07, StuntShowAirTime_NativeRebuildHook, true);

    injector::MakeCALL(0x589DAE, StuntShowAirTime_ReturnFromTrackRebuildHook, true);

    injector::MakeCALL(0x589365, StuntShowAirTime_EnterFromModeListHook, true);

    injector::MakeCALL(0x5897BB, StuntShowAirTime_SerializeHook, true);
    injector::MakeCALL(0x58993F, StuntShowAirTime_SerializeHook, true);
    injector::MakeCALL(0x5899E6, StuntShowAirTime_SerializeHook, true);

    injector::MakeJMP(0x589B90, StuntShowAirTime_FlightTimeCallback, true);
    injector::MakeJMP(0x589BC0, StuntShowAirTime_TimeLimitCallback, true);

    injector::MakeJMP(0x57461D, AirTimeResultRowValueHook, true);
}

void PassTheBombPerfectWin()
{
    injector::MakeCALL(0x58433C, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x58436E, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x5843B5, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x5843E7, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x584429, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x58445C, PassTheBomb_ShiftNativeRowIndexHook, true);
    injector::MakeCALL(0x58448E, PassTheBomb_ShiftNativeRowIndexHook, true);

    injector::MakeCALL(0x589635, PassTheBombPerfectWin_EnterFromModeListHook, true);
}

void __declspec(naked) AirTimeList()
{
    __asm
    {
        cmp byte ptr [eax + 0x6D], 3
        je airtime
        mov eax, ds: [0x78CEE0]
        jmp loc_5AAE7F

    airtime:
        mov eax, ds : [0x78CEE0]
        add eax, esi
        mov eax, [eax + 0x4]
        call sub_5061B0
        push 1
        push 0x7CC780
        push[eax + 0x1D10]
        call sub_484C80
        jmp loc_5AAEB1

    loc_5AAE7F:
        push 0x5AAE7F
        retn

    sub_5061B0:
        push 0x5061B0
        retn

    sub_484C80:
        push 0x484C80
        retn

    loc_5AAEB1:
        push 0x5AAEB1
        retn
    }
}

void __declspec(naked) AirTimeListRanking()
{
    __asm
    {
        mov eax, ds: [0x78D5F0]
        cmp byte ptr [eax + 0x6D], 3
        je airtime
        cmp bh, 01
        jne loc_63E243
        jmp loc_63E190

    airtime:
        mov eax, ds: [0x78CEE0]
        mov eax,[ecx+eax+04]
        call sub_5061B0
        fild dword ptr [eax + 0x1D10]
        mov eax, ds: [0x78CEE0]
        fstp dword ptr [esp+edx+0x80]
        mov eax,[ecx+eax+0x4]
        call sub_5061B0
        fild dword ptr [eax+0x1D14]
        fstp dword ptr [esp+edx+0x20]
        jmp loc_63E10D

    sub_5061B0:
        push 0x5061B0
        retn

    loc_63E10D:
        push 0x63E10D
        retn

    loc_63E243:
        push 0x63E243
        retn

    loc_63E190:
        push 0x63E190
        retn
    }
}

void __declspec(naked) NoDamageSelect()
{
    __asm
    {
        call sub_6959C9

        cmp byte ptr ds: [0x7A87FC], 0
        je loc_5835F9
        jmp nodamage
              
    nodamage:
        mov edx, 4
        mov eax, esi
        mov ebx, -1
        call sub_4B2790

        mov edx, 0x6DCC16
        lea eax, [esp + 0xC30]
        call sub_69586C
        mov ebx, dword ptr [nodamage_key]
        mov edx, dword ptr [nodamage_section]
        mov ecx, eax
        mov eax, ds: [0x7E3110]
        call sub_66F410
        mov ebx, -1
        mov edx, eax
        lea eax, [esp + 0xC40]
        call sub_69586C
        mov ebx, -1
        mov edx, dword ptr [nodamage_value]
        mov edi, eax
        lea eax, [esp + 0xC50]
        call sub_69586C
        mov ebx, edi
        mov edx, eax
        mov eax, esi
        call sub_4B3460
        lea eax, [esp + 0xC50]
        xor edx, edx
        call sub_6959C9
        lea eax, [esp + 0xC40]
        xor edx, edx
        call sub_6959C9
        lea eax, [esp + 0xC30]
        xor edx, edx
        mov ebx, -1
        call sub_6959C9
        jmp loc_58360A
        

    sub_4B2790:
        push 0x4B2790
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    sub_4B3460:
        push 0x4B3460
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_66F410:
        push 0x66F410
        retn

    loc_5835F9:
        push 0x5835F9
        retn

    loc_58360A:
        push 0x58360A
        retn
    }
}

void __declspec(naked) NoDamageSelect_MP()
{
    __asm
    {
        mov ebx, -1
        mov edx, 0x6D638E
        lea eax, [esp + 0x160]
        call sub_69586C
        mov edx, 0x7A7764
        mov ebx, eax
        lea eax, [esp + 0x20]
        call sub_677C00
        mov edx, dword ptr [nodamage_value]
        call sub_696058
        test eax, eax
        setne bl
        xor edx, edx
        lea eax, [esp + 0x20]
        call sub_6959C9
        lea eax, [esp + 0x160]
        xor edx, edx
        call sub_6959C9
        test bl, bl
        jne truecond

        mov ebx, -1
        jmp loc_561F4C

    truecond:
        mov ebx, dword ptr [nodamage_key]
        mov edx, dword ptr [nodamage_section]
        mov eax, ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x40]
        call sub_69586C
        mov edx,eax
        mov eax,0x7A7B58
        call sub_695F1D
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        jmp loc_562050

    sub_695F1D:
        push 0x695F1D
        retn

    sub_66F410:
        push 0x66F410
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    loc_562050:
        push 0x562050
        retn

    sub_696058:
        push 0x696058
        retn

    sub_677C00:
        push 0x677C00
        retn

    sub_69586C:
        push 0x69586C
        retn

    loc_561F4C:
        push 0x561F4C
        retn
    }
}

void __declspec(naked) NoDamageSelect_MP2()
{
    __asm
    {
        mov ebx, -1
        mov edx, 0x6D63C1
        lea eax, [esp + 0x70]
        call sub_69586C
        mov edx, 0x7A7764
        mov ebx, eax
        lea eax, [esp + 0x80]
        call sub_677C00
        mov edx, dword ptr [nodamage_value]
        call sub_696058
        test eax, eax
        setne bl
        xor edx, edx
        lea eax, [esp + 0x80]
        call sub_6959C9
        lea eax, [esp + 0x70]
        xor edx, edx
        call sub_6959C9
        test bl, bl
        je end
        mov ebx, dword ptr [nodamage_key]
        mov edx, dword ptr [nodamage_section]
        mov eax, ds: [0x7E3110]
        call sub_66F410
        mov ebx, -1
        mov edx, eax
        lea eax, [esp + 0xC0]
        call sub_69586C
        mov edx, eax
        mov eax, 0x7A7B58
        call sub_695F1D
        lea eax, [esp + 0xC0]
        jmp loc_565B1B

    end:
        mov ebx, -1
        jmp loc_56741F

    sub_66F410:
        push 0x66F410
        retn

    sub_696058:
        push 0x696058
        retn

    sub_677C00:
        push 0x677C00
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_695F1D:
        push 0x695F1D
        retn

    loc_565B1B:
        push 0x565B1B
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    loc_56741F:
        push 0x56741F
        retn
    }
}

void __declspec(naked) NoDamageSelect_MP3()
{
    __asm
    {
        mov ebx, -1
        mov edx, 0x6D63C1
        lea eax, [esp + 0x218]
        call sub_69586C
        mov edx, 0x7A7764
        mov ebx, eax
        lea eax, [esp + 0x108]
        call sub_677C00
        mov edx, dword ptr [nodamage_value]
        call sub_696058
        test eax, eax
        setne bl
        xor edx, edx
        lea eax, [esp + 0x108]
        call sub_6959C9
        lea eax, [esp + 0x218]
        xor edx, edx
        call sub_6959C9
        test bl, bl
        je end
        mov ebx, dword ptr [nodamage_key]
        mov edx, dword ptr [nodamage_section]
        mov eax, ds: [0x7E3110]
        call sub_66F410
        mov ebx, -1
        mov edx, eax
        lea eax, [esp + 0x258]
        call sub_69586C
        mov edx, eax
        mov eax, 0x7A7B58
        call sub_695F1D
        lea eax, [esp + 0x258]
        jmp loc_562BDE

    end:
        mov ebx, -1
        jmp loc_563B67

    loc_562BDE:
        push 0x562BDE
        retn

    sub_695F1D:
        push 0x695F1D
        retn

    sub_66F410:
        push 0x66F410
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    sub_696058:
        push 0x696058
        retn

    sub_677C00:
        push 0x677C00
        retn

    sub_69586C:
        push 0x69586C
        retn

    loc_563B67:
        push 0x563B67
        retn
    }
}

void VehicleBlastBomb()
{
    if ((GetGameMode() == (BYTE)CDGameMode::MiniGames) && (GetEventType() == (BYTE)CDEventType::minigame_vehicleblast))
    {
        injector::WriteMemory(CDRaceInfo() + 0xB0, injector::ReadMemory<float>(CDRaceInfo() + 0x68, true) - injector::ReadMemory<float>(CDRaceInfo() + 0x84, true), true);

        LOOP_PLAYERS
        {
            if (GetPlayerParam<float>(CDPlayer::CarHealth, player - 1) > 0.f)
            {
                SetPlayerParam<BYTE>(CDPlayer::BombState, 1, player - 1);
            }
            else
            {
                SetPlayerParam<BYTE>(CDPlayer::BombState, 0, player - 1);
            }
        }
    }
    injector::MakeJMP(0x508F9F, a_VehicleBlastBomb, true);
}

void PTBPlayerIdle()
{
    if ((GetGameMode() == (BYTE)CDGameMode::PassTheBomb) && (GetEventType() == (BYTE)CDEventType::ptb_default))
    {
        if (injector::ReadMemory<BYTE>(CDRaceInfo() + 0xAE, true) != 1)
        {
            LOOP_PLAYERS
            {
                SetPlayerParam<int>(CDPlayer::CarMsgControl, 0, player - 1);
                SetPlayerParam<int>((CDPlayer)((int)CDPlayer::CarMsgControl + 0x4), 0, player - 1);
                SetPlayerParam<int>((CDPlayer)((int)CDPlayer::CarMsgControl + 0x8), 0, player - 1);
                SetPlayerParam<int>((CDPlayer)((int)CDPlayer::CarMsgControl + 0xC), 0, player - 1);
            }
            injector::MakeNOP(0x448BF3, 6, true);
        }
        else
        {
            injector::WriteMemory(0x448BF3, 0x6E9AB088, true);
            injector::WriteMemory<short>(0x448BF7, 0, true);
        }
    }
    else
    {
        injector::WriteMemory(0x448BF3, 0x6E9AB088, true);
        injector::WriteMemory<short>(0x448BF7, 0, true);
    }
}

void DetachCarPartsPhysics()    // TODO: fix huge FPS drops
{
    injector::WriteMemory<short>(0x472FFB, 0x1B2, true);    // apply physics
    injector::WriteMemory<float>(0x44759C, 1000.f, true);   // increase detached parts lifetime
}

void __declspec(naked) a_CarSpeedLimiter()
{
    __asm
    {
        fstp dword ptr [esp + 0x1E0]
        fmul dword ptr [esp + 0x1E0]
        fld  dword ptr[ebx + 0x4964]
        fcomi st(0), st(1)
        fcmovnb st(0), st(1)
        fstp st(1)
        fst  dword ptr[ebx + 0x6EB8]

        push 0x465480
        retn
    }
}

void __declspec(naked) a_CarSpeedLimiter2()
{
    __asm
    {
        fld dword ptr [ecx + 0x14C] // top speed
        fld dword ptr [ecx + 0xDC] // current speed
        fcomi st, st(1)
        jbe truecond
        jmp loc_46F009

    truecond:
        fld1
        fsub dword ptr [ecx + 0x300]
        jmp loc_46F009

    loc_46F009:
        push 0x46F009
        retn
    }
}

void CarSpeedLimiter()
{
    /*if (CDRace())
    {
        LOOP_PLAYERS
        {
            float player_curspeed = GetPlayerParam<float>(CDPlayer::CarCurSpeed, player - 1);
            float player_maxspeed = GetPlayerParam<float>(CDPlayer::CarMaxSpeed, player - 1);

            if (fabs(player_curspeed) >= player_maxspeed)
            {
                SetPlayerParam(CDPlayer::CarCurSpeed, player_maxspeed, player - 1);
            }
        }
    }*/
    injector::MakeJMP(0x46546C, a_CarSpeedLimiter, true);
    //injector::MakeJMP(0x46F001, a_CarSpeedLimiter2, true);
}

void DisableCarSpeedHack()
{
    if (GetRaceState() >= (BYTE)CDRaceState::InProcess)
    {
        LOOP_PLAYERS
        {
            if (GetPlayerParam<BYTE>(CDPlayer::AutomaticShifting, player - 1) != 0)
            {
                if ((GetCarEngineParam<BYTE>(CDCarEngine::Gear1, player - 1) == 255) && GetPlayerParam<float>(CDPlayer::CarCurSpeed, player - 1) > 0.f)
                {
                    SetCarEngineParam(CDCarEngine::Gear1, 0, player - 1);
                    SetCarEngineParam(CDCarEngine::Gear2, 0, player - 1);
                }
            }
        }
    }
}

void __declspec(naked) a_PosFix()
{
    __asm
    {
        je truecond
        jmp loc_63E05D

    truecond:
        mov eax, ds: [0x78CEE0]
        mov ebx, ecx
        mov eax, [ebx + eax + 4]

        cmp byte ptr[eax + 0x96CC], 0    // has finished the race?
        je loc_63E148
        jmp loc_63E05D

    loc_63E148:
        push 0x63E148
        retn

    loc_63E05D:
        push 0x63E05D
        retn
    }
}

void FixAfterRaceFinishPos()
{
    injector::MakeNOP(0x63E5E7, 6, true);
    injector::MakeNOP(0x63E096, 6, true);

    injector::MakeJMP(0x63E057, a_PosFix, true);
    
    injector::WriteMemory<float>(0x6F31AD, 100000.f, true); // The solution for incorrect position after a long race (16 min. or above) is such a meme lmao. For the better scenario it must have a completely new logic for determining cars position on finish but it's too high for me tbh.
}


void AftBurParams()
{
    float aftbur_acceleration;
    float aftbur_heatrisespeed;
    float aftbur_heatcooldownspeed;

    if (AftBurParams_init == false)
    {
        if (*(BYTE*)0x7CF704 == 1)
        {
            aftbur_fullpath = (CDDir() + "\\trkdata\\cars\\aftbur.dbs");

            std::ifstream file(aftbur_fullpath);
            std::string line;
            int lineCounter = 0;
            int lineIndex;
            int foundNext = 0;

            if (file.is_open()) {
                while (std::getline(file, line)) {
                    lineCounter++;

                    if (line.find("Next:") != std::string::npos) {
                        foundNext++;
                        lineIndex = lineCounter;
                    }
                    if (foundNext == 1)
                    {
                        if (lineCounter == lineIndex + 5)
                        {
                            aftbur_acceleration = StringToFloat(line.substr(0, line.find("#")));
                            injector::WriteMemory(0x46AA36, aftbur_acceleration, true);
                        }
                        if (lineCounter == lineIndex + 6)
                        {
                            aftbur_heatrisespeed = StringToFloat(line.substr(0, line.find("#")));
                            injector::WriteMemory(0x46AA5E, aftbur_heatrisespeed, true);
                        }
                        if (lineCounter == lineIndex + 7)
                        {
                            aftbur_heatcooldownspeed = StringToFloat(line.substr(0, line.find("#")));
                            injector::WriteMemory(0x46AA88, aftbur_heatcooldownspeed, true);
                        }
                    }
                }
                file.close();

                AftBurParams_init = true;
            }
        }
    }
}

void DamageFromExplosion()
{
    injector::MakeJMP(0x5C05C0, a_DamageFromExplosion, true);
}

static bool __declspec(naked) WreckingBlastObjectIsClass(void*, const char*)
{
    __asm
    {
        mov eax, [esp + 4]
        mov edx, [esp + 8]
        push 0x5FBA90
        retn
    }
}

struct WreckingRocketDamageRecord
{
    void* victim;
    WORD victimId;
    bool hasVictimId;
    void* attacker;
    DWORD callbackArg;
    DWORD tick;
};

static WORD WreckingGetCarId(void* car)
{
    if (!car)
        return 0xFFFF;
    return *reinterpret_cast<volatile WORD*>(
        reinterpret_cast<uintptr_t>(car) + 0x68A0);
}

static bool WreckingSameVictim(const WreckingRocketDamageRecord& record, void* victim, WORD victimId)
{
    if (record.victim == victim)
        return true;
    return victimId != 0xFFFF && record.hasVictimId && record.victimId == victimId;
}

static WreckingRocketDamageRecord g_WreckingRocketDamageRecords[128] = {};
static constexpr DWORD WRECKING_ROCKET_CREDIT_WINDOW_MS = 10000;

static void WreckingClearRocketDamageRecord(void* victim)
{
    if (!victim)
        return;

    const WORD victimId = WreckingGetCarId(victim);
    for (auto& record : g_WreckingRocketDamageRecords)
    {
        if (WreckingSameVictim(record, victim, victimId))
        {
            record = {};
            return;
        }
    }
}

static void WreckingStoreRocketAttribution(void* victim, void* attacker, DWORD callbackArg)
{
    if (!victim || !attacker || attacker == victim)
        return;

    const DWORD now = GetTickCount();
    const WORD victimId = WreckingGetCarId(victim);
    WreckingRocketDamageRecord* slot = nullptr;
    WreckingRocketDamageRecord* oldest = &g_WreckingRocketDamageRecords[0];
    DWORD oldestAge = 0;

    for (auto& record : g_WreckingRocketDamageRecords)
    {
        if (WreckingSameVictim(record, victim, victimId))
        {
            slot = &record;
            break;
        }

        if (!record.victim || (now - record.tick) > WRECKING_ROCKET_CREDIT_WINDOW_MS)
        {
            if (!slot)
                slot = &record;
        }

        const DWORD age = now - record.tick;
        if (age >= oldestAge)
        {
            oldestAge = age;
            oldest = &record;
        }
    }

    if (!slot)
        slot = oldest;

    slot->victim = victim;
    slot->victimId = victimId;
    slot->hasVictimId = (victimId != 0xFFFF);
    slot->attacker = attacker;
    slot->callbackArg = callbackArg;
    slot->tick = now;
}

static void WreckingTrackNativeMissileHit(void* attacker, void* victim)
{
    if (!attacker || !victim || attacker == victim)
        return;

    const DWORD hitCallback = *reinterpret_cast<volatile DWORD*>(0x78A7E8);
    const DWORD killCallback = *reinterpret_cast<volatile DWORD*>(0x78A7EC);
    const DWORD mode = *reinterpret_cast<volatile DWORD*>(0x78D5F0);
    if (hitCallback != 0x417F20 || killCallback != 0x417D90 || !mode)
        return;

    if (!WreckingBlastObjectIsClass(
        victim, reinterpret_cast<const char*>(0x6C7FD7)))
        return;

    if (!WreckingBlastObjectIsClass(
        attacker, reinterpret_cast<const char*>(0x6C7FD7)))
        return;

    WreckingStoreRocketAttribution(victim, attacker, 0);
}

void __declspec(naked) a_WreckingMissileHitCountCallback()
{
    __asm
    {
        pushfd
        pushad

        mov eax, [esp + 0x1C]
        mov edx, [esp + 0x14]
        push edx
        push eax
        call WreckingTrackNativeMissileHit
        add esp, 8

        popad
        popfd

        push 0x417FC0
        push 0x508420
        retn
    }
}

static void WreckingTrackRocketDamage(void* victim, void* damageSource)
{
    if (!victim)
        return;

    const DWORD killCallback = *reinterpret_cast<volatile DWORD*>(0x78A7EC);
    const DWORD mode = *reinterpret_cast<volatile DWORD*>(0x78D5F0);
    if (killCallback != 0x417D90 || !mode)
    {
        WreckingClearRocketDamageRecord(victim);
        return;
    }

    if (!damageSource)
        return;

    const bool isMissile = WreckingBlastObjectIsClass(
        damageSource, reinterpret_cast<const char*>(0x6B58AA));
    if (!isMissile)
    {
        if (WreckingBlastObjectIsClass(
            damageSource, reinterpret_cast<const char*>(0x6C7FD7)))
        {
            WreckingClearRocketDamageRecord(victim);
        }
        return;
    }

    void* attacker = *reinterpret_cast<void**>(
        reinterpret_cast<uintptr_t>(damageSource) + 0x4824);

    if (!attacker || attacker == victim)
    {
        WreckingClearRocketDamageRecord(victim);
        return;
    }

    const DWORD callbackArg = *reinterpret_cast<DWORD*>(
        reinterpret_cast<uintptr_t>(damageSource) + 0x4828);
    WreckingStoreRocketAttribution(victim, attacker, callbackArg);
}

static void WreckingTrackRocketBlastDamage(void* victim, void* damageSource)
{
    if (!victim || !damageSource)
        return;

    const DWORD killCallback = *reinterpret_cast<volatile DWORD*>(0x78A7EC);
    const DWORD mode = *reinterpret_cast<volatile DWORD*>(0x78D5F0);
    if (killCallback != 0x417D90 || !mode ||
        *reinterpret_cast<volatile BYTE*>(mode + 0x80) != 3)
        return;

    if (!WreckingBlastObjectIsClass(
        damageSource, reinterpret_cast<const char*>(0x6B58AA)))
        return;

    void* attacker = *reinterpret_cast<void**>(
        reinterpret_cast<uintptr_t>(damageSource) + 0x4824);
    if (!attacker || attacker == victim)
        return;

    const DWORD callbackArg = *reinterpret_cast<DWORD*>(
        reinterpret_cast<uintptr_t>(damageSource) + 0x4828);
    WreckingStoreRocketAttribution(victim, attacker, callbackArg);
}

static void* WreckingConsumeRecentRocketAttacker(void* victim, DWORD* callbackArg)
{
    if (callbackArg)
        *callbackArg = 0;
    if (!victim)
        return nullptr;

    const DWORD now = GetTickCount();
    const WORD victimId = WreckingGetCarId(victim);
    for (auto& record : g_WreckingRocketDamageRecords)
    {
        if (!WreckingSameVictim(record, victim, victimId))
            continue;

        void* attacker = nullptr;
        if ((now - record.tick) <= WRECKING_ROCKET_CREDIT_WINDOW_MS)
        {
            attacker = record.attacker;
            if (callbackArg)
                *callbackArg = record.callbackArg;
        }

        record = {};
        return attacker;
    }

    return nullptr;
}

static void WreckingAwardRecentRocketKill(void* victim)
{
    if (!victim)
        return;

    const DWORD killCallback = *reinterpret_cast<volatile DWORD*>(0x78A7EC);
    const DWORD mode = *reinterpret_cast<volatile DWORD*>(0x78D5F0);
    if (killCallback != 0x417D90 || !mode)
        return;

    if (*reinterpret_cast<volatile BYTE*>(mode + 0x80) != 3)
        return;

    void* attacker = WreckingConsumeRecentRocketAttacker(victim, nullptr);
    if (!attacker || attacker == victim)
        return;

    if (!WreckingBlastObjectIsClass(
        victim, reinterpret_cast<const char*>(0x6C7FD7)))
        return;
    if (!WreckingBlastObjectIsClass(
        attacker, reinterpret_cast<const char*>(0x6C7FD7)))
        return;

    volatile BYTE* killEligible = reinterpret_cast<volatile BYTE*>(
        reinterpret_cast<uintptr_t>(victim) + 0x68A2);
    const BYTE previousEligible = *killEligible;
    *killEligible = 1;

    const DWORD callbackArg =
        (*reinterpret_cast<volatile BYTE*>(0x70DA98) == 1) ? 1 : 0;

    __asm
    {
        push ebx
        mov eax, attacker
        mov edx, victim
        mov ebx, callbackArg
        call dword ptr ds:[0x78A7EC]
        pop ebx
    }

    *killEligible = previousEligible;
}

void __declspec(naked) a_WreckingMissileLethalDamageFix()
{
    __asm
    {
        pushfd
        pushad
        mov eax, [esp + 0x1C] // original EAX = victim (MOV EAX,ECX already ran)
        mov ecx, [esp + 0x04] // original ESI = damage source
        push ecx
        push eax
        call WreckingTrackRocketDamage
        add esp, 8
        popad
        popfd

        push eax
        mov eax, dword ptr ds:[0x78D5F0]
        test eax, eax
        jz use_native_reason
        cmp byte ptr [eax], 0
        jne use_native_reason
        cmp byte ptr [esp + 0xF4], 1
        jne use_native_reason

        pop eax
        mov edx, 2
        jmp call_native_health_setter

    use_native_reason:
        pop eax
        xor edx, edx

    call_native_health_setter:
        push ebx
        mov ebx, 0x441310
        push dword ptr [esp + 0xC0]
        call ebx
        pop ebx
        push 0x4421DB
        retn
    }
}

void __declspec(naked) a_WreckingMissileKillerAttributionFix()
{
    __asm
    {
        cmp byte ptr [esp + 0x94], 1
        jne use_native_type_check
        mov eax, dword ptr ds:[0x78D5F0]
        test eax, eax
        jz use_native_type_check
        cmp byte ptr [eax], 0
        jne use_native_type_check
        test esi, esi
        jz use_native_type_check

        mov edx, 0x6B58AA
        mov eax, esi
        call sub_5FBA90
        test al, al
        jz use_native_type_check

        mov eax, dword ptr [esi + 0x4824]
        test eax, eax
        jz use_native_type_check
        call sub_451CC0
        mov word ptr [esp + 0x96], ax
        jmp continue_death_event

    use_native_type_check:
        mov edx, 0x6AF5B2
        mov eax, esi
        call sub_5FBA90
        test al, al
        jz skip
        mov eax, esi
        call sub_451CC0
        mov word ptr [esp + 0x96], ax

    continue_death_event:
        push 0x442211
        retn

    skip:
        push 0x442207
        retn

    sub_5FBA90:
        push 0x5FBA90
        retn

    sub_451CC0:
        push 0x451CC0
        retn
    }
}

void __declspec(naked) a_WreckingMissileBlastDamageCall()
{
    __asm
    {
        pushfd
        pushad

        mov eax, [esp + 0x1C] // original EAX = target car
        mov edx, [esp + 0x4A4] // original [ESP+0x480] = blast input object
        push edx
        push eax
        call WreckingTrackRocketBlastDamage
        add esp, 8

        popad
        popfd

        push 0x5C05D0
        push 0x441310
        retn
    }
}

void __declspec(naked) a_WreckingMissileBlastKillCredit()
{
    __asm
    {
        pushfd
        pushad

        mov eax, [esp + 0x1C]
        push eax
        call WreckingAwardRecentRocketKill
        add esp, 4

        popad
        popfd

        push ebx
        push ecx
        push edx
        push esi
        push edi
        push 0x444F35
        retn
    }
}

void WreckingMissileLethalDamageFix()
{
    injector::MakeJMP(0x4421CD, a_WreckingMissileLethalDamageFix, true);
    injector::MakeJMP(0x44234E, a_WreckingMissileKillerAttributionFix, true);
    injector::MakeJMP(0x5C05CB, a_WreckingMissileBlastDamageCall, true);
    injector::MakeJMP(0x417FBB, a_WreckingMissileHitCountCallback, true);
    injector::MakeJMP(0x444F30, a_WreckingMissileBlastKillCredit, true);
}

struct RandomNumPlatesLastChoice
{
    std::size_t index = 0;
    bool valid = false;
};

static std::mt19937& RandomNumPlates_Generator()
{
    static std::mt19937 generator([]()
    {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        const unsigned int low = static_cast<unsigned int>(counter.QuadPart);
        const unsigned int high = static_cast<unsigned int>(counter.QuadPart >> 32);
        std::seed_seq seed{
            low, high,
            static_cast<unsigned int>(GetTickCount()),
            static_cast<unsigned int>(GetCurrentProcessId()),
            static_cast<unsigned int>(GetCurrentThreadId()),
            static_cast<unsigned int>(reinterpret_cast<ULONG_PTR>(&counter))
        };
        return std::mt19937(seed);
    }());
    return generator;
}

static std::string RandomNumPlates_ToLower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

static void RandomNumPlates_AddUnique(
    std::vector<std::string>& files,
    const std::string& relativeTgaPath)
{
    const std::string key = RandomNumPlates_ToLower(relativeTgaPath);
    for (const std::string& current : files)
    {
        if (RandomNumPlates_ToLower(current) == key)
            return;
    }
    files.push_back(relativeTgaPath);
}

struct alignas(4) RandomNumPlatesGameFindState
{
    BYTE data[0x120]{};

    BYTE Attributes() const { return data[0x15]; }
    const char* FileName() const
    {
        return reinterpret_cast<const char*>(data + 0x1E);
    }
};

static DWORD RandomNumPlates_GameFindFirst(
    const char* pattern,
    RandomNumPlatesGameFindState* state,
    DWORD filterFlags)
{
    DWORD result = -1;
    __asm
    {
        push ebx
        mov eax, pattern
        mov ebx, state
        mov edx, filterFlags
        call randomNumPlates_call_find_first
        mov result, eax
        pop ebx
        jmp randomNumPlates_find_first_done

    randomNumPlates_call_find_first:
        push 0x696240
        ret

    randomNumPlates_find_first_done:
    }
    return result;
}

static DWORD RandomNumPlates_GameFindNext(RandomNumPlatesGameFindState* state)
{
    DWORD result = -1;
    __asm
    {
        mov eax, state
        call randomNumPlates_call_find_next
        mov result, eax
        jmp randomNumPlates_find_next_done

    randomNumPlates_call_find_next:
        push 0x6962C8
        ret

    randomNumPlates_find_next_done:
    }
    return result;
}

static void RandomNumPlates_GameFindClose(RandomNumPlatesGameFindState* state)
{
    __asm
    {
        mov eax, state
        call randomNumPlates_call_find_close
        jmp randomNumPlates_find_close_done

    randomNumPlates_call_find_close:
        push 0x696338
        ret

    randomNumPlates_find_close_done:
    }
}

static std::string RandomNumPlates_JoinGamePath(
    const std::string& directory,
    const std::string& child)
{
    if (directory.empty())
        return child;

    std::string result = directory;
    if (result.back() != '\\' && result.back() != '/')
        result.push_back('\\');

    std::size_t first = 0;
    while (first < child.size() &&
        (child[first] == '\\' || child[first] == '/'))
    {
        ++first;
    }
    result.append(child, first, std::string::npos);
    return result;
}

static std::string RandomNumPlates_ToGameRelativePath(
    const std::string& parent,
    const std::string& name)
{
    if (parent.empty())
        return name;
    return parent + "\\" + name;
}

static bool RandomNumPlates_ScanGameDirectory()
{
    const std::string gameDirectory = CDDir();
    if (gameDirectory.empty())
        return false;

    const std::string plateRoot = RandomNumPlates_JoinGamePath(
        RandomNumPlates_JoinGamePath(gameDirectory, "TEXTURES"), "numplate");

    struct DirectoryWork
    {
        std::string absolutePath;
        std::string relativePath;
        unsigned int depth = 0;
    };

    std::vector<DirectoryWork> pending;
    pending.push_back({ plateRoot, std::string(), 0 });

    constexpr DWORD kIncludeDirectoriesFilter = 0x36;
    constexpr unsigned int kMaxDepth = 24;
    constexpr std::size_t kMaxDirectories = 8192;
    constexpr std::size_t kMaxEntries = 100000;

    std::size_t scanned = 0;
    std::size_t accepted = 0;
    std::size_t directoriesOpened = 0;
    bool rootSearchSucceeded = false;

    for (std::size_t workIndex = 0;
        workIndex < pending.size() && workIndex < kMaxDirectories &&
        scanned <= kMaxEntries;
        ++workIndex)
    {
        const DirectoryWork directory = pending[workIndex];
        const std::string searchPattern = RandomNumPlates_JoinGamePath(
            directory.absolutePath, "*.*");

        RandomNumPlatesGameFindState state{};
        const DWORD findFirstResult = RandomNumPlates_GameFindFirst(
            searchPattern.c_str(), &state, kIncludeDirectoriesFilter);

        if (findFirstResult != 0)
        {
            if (directory.depth == 0 && findFirstResult == 3u)
                return false;
            if (directory.depth == 0 && findFirstResult == 2u)
                rootSearchSucceeded = true;
            continue;
        }

        if (directory.depth == 0)
            rootSearchSucceeded = true;
        ++directoriesOpened;

        struct FindCloseGuard
        {
            RandomNumPlatesGameFindState* state;
            ~FindCloseGuard()
            {
                if (state)
                    RandomNumPlates_GameFindClose(state);
            }
        } closeGuard{ &state };

        do
        {
            const char* rawName = state.FileName();
            if (!rawName || rawName[0] == '\0')
                continue;

            const std::string name(rawName);
            if (name == "." || name == "..")
                continue;

            ++scanned;
            if (scanned > kMaxEntries)
                break;

            const BYTE attributes = state.Attributes();
            const bool isDirectory = (attributes & 0x10u) != 0;
            const std::string absoluteChild = RandomNumPlates_JoinGamePath(
                directory.absolutePath, name);
            const std::string relativeChild = RandomNumPlates_ToGameRelativePath(
                directory.relativePath, name);

            if (isDirectory)
            {
                if (directory.depth < kMaxDepth &&
                    pending.size() < kMaxDirectories)
                {
                    pending.push_back({
                        absoluteChild,
                        relativeChild,
                        directory.depth + 1
                    });
                }
                continue;
            }

            const std::size_t dot = name.find_last_of('.');
            if (dot == std::string::npos)
                continue;

            const std::string extension = RandomNumPlates_ToLower(
                name.substr(dot));
            if (extension != ".tga" && extension != ".dds")
                continue;

            const std::string stem = RandomNumPlates_ToLower(
                name.substr(0, dot));
            std::vector<std::string>* target = nullptr;
            if (stem.rfind("l_", 0) == 0)
                target = &numplates_l;
            else if (stem.rfind("s_", 0) == 0)
                target = &numplates_s;
            else if (stem.rfind("u_", 0) == 0)
                target = &numplates_u;

            if (!target)
                continue;

            std::string relativeTgaPath = relativeChild;
            const std::size_t relativeDot = relativeTgaPath.find_last_of('.');
            if (relativeDot == std::string::npos)
                continue;
            relativeTgaPath.replace(relativeDot, std::string::npos, ".tga");
            RandomNumPlates_AddUnique(*target, relativeTgaPath);
            ++accepted;
        }
        while (scanned <= kMaxEntries &&
            RandomNumPlates_GameFindNext(&state) == 0);
    }

    if (!rootSearchSucceeded)
        return false;

    return true;
}

static std::size_t RandomNumPlates_SelectIndex(
    const std::vector<std::string>& files,
    int requestedIndex,
    RandomNumPlatesLastChoice& lastChoice)
{
    if (files.empty())
        return 0;

    if (requestedIndex >= 0)
    {
        lastChoice.valid = false;
        return (std::min)(static_cast<std::size_t>(requestedIndex), files.size() - 1);
    }

    if (files.size() <= 1)
    {
        lastChoice.valid = false;
        return 0;
    }

    std::mt19937& generator = RandomNumPlates_Generator();
    std::size_t selected = 0;
    if (!lastChoice.valid || lastChoice.index >= files.size())
    {
        std::uniform_int_distribution<std::size_t> distribution(0, files.size() - 1);
        selected = distribution(generator);
    }
    else
    {
        std::uniform_int_distribution<std::size_t> distribution(0, files.size() - 2);
        selected = distribution(generator);
        if (selected >= lastChoice.index)
            ++selected;
    }

    lastChoice.index = selected;
    lastChoice.valid = true;
    return selected;
}

static bool RandomNumPlates_WritePointer(
    const std::vector<std::string>& files,
    DWORD operandAddress,
    int requestedIndex,
    RandomNumPlatesLastChoice& lastChoice,
    std::size_t& selectedIndex,
    DWORD& previousPointer,
    DWORD& newPointer)
{
    if (files.empty())
        return false;

    selectedIndex = RandomNumPlates_SelectIndex(files, requestedIndex, lastChoice);
    const std::string& selectedPath = files[selectedIndex];
    const DWORD pointerValue = static_cast<DWORD>(
        reinterpret_cast<ULONG_PTR>(selectedPath.c_str()));
    if (!pointerValue)
        return false;

    previousPointer = injector::ReadMemory<DWORD>(operandAddress, true);
    newPointer = pointerValue;
    if (previousPointer == pointerValue)
        return true;

    injector::WriteMemory<DWORD>(operandAddress, pointerValue, true);
    return injector::ReadMemory<DWORD>(operandAddress, true) == pointerValue;
}

void RandomNumPlates()
{
    if (injector::ReadMemory<BYTE>(0x796330, true) != 4)
        return;

    if (!RandomNumPlates_init)
    {
        RandomNumPlates_ScanGameDirectory();
        RandomNumPlates_init = true;
    }

    const int selectionIndex = numplate_index;

    static RandomNumPlatesLastChoice lastL;
    static RandomNumPlatesLastChoice lastS;
    static RandomNumPlatesLastChoice lastU;

    std::size_t indexL = 0, indexS = 0, indexU = 0;
    DWORD oldL = 0, oldS = 0, oldU = 0;
    DWORD newL = 0, newS = 0, newU = 0;

    const bool okL = RandomNumPlates_WritePointer(
        numplates_l, 0x5D65A7, selectionIndex, lastL, indexL, oldL, newL);
    const bool okS = RandomNumPlates_WritePointer(
        numplates_s, 0x5D6584, selectionIndex, lastS, indexS, oldS, newS);
    const bool okU = RandomNumPlates_WritePointer(
        numplates_u, 0x5D65B3, selectionIndex, lastU, indexU, oldU, newU);

    const bool useDefaultFiles =
        CDNetwork() || (GetLoadingState() >= 110 && !CDRace());
    numplate_index = useDefaultFiles ? 0 : -1;
}

void OilEffect()
{
    if (GetRaceState() == (BYTE)CDRaceState::InProcess)
    {
        LOOP_PLAYERS
        {
            if ((GetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface01 + 0x1), player - 1) == 2) ||
                (GetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface02 + 0x1), player - 1) == 2) ||
                (GetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface03 + 0x1), player - 1) == 2) ||
                (GetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface04 + 0x1), player - 1) == 2))
            {
                oileffect_init[player - 1] = true;
                oileffect_latforce[player - 1] = 1000.f;
                oileffect_tractionat90[player - 1] = 100.f;

                if (player == 1)
                {
                    ShowHUDUpperMessage(LocStr("gametext/hud.txt", "OILWARNING"), 3);
                }
            }

            if (oileffect_init[player - 1] == true)
            {
                oileffect_latforce[player - 1] -= oileffect_latforce_subtract * abs(oileffect_subtract_multiplier) * GetGameSpeed();
                oileffect_tractionat90[player - 1] -= oileffect_tractionat90_subtract * abs(oileffect_subtract_multiplier) * GetGameSpeed();

                if (oileffect_latforce[player - 1] >= old_latforce[player - 1])
                {
                    for (int wheel = 0; wheel <= 3; wheel++)
                    {
                        SetWheelParam<float>(CDWheel::LatForce, oileffect_latforce[player - 1], player - 1, wheel);
                    }
                }
                else
                {
                    for (int wheel = 0; wheel <= 3; wheel++)
                    {
                        SetWheelParam<float>(CDWheel::LatForce, old_latforce[player - 1], player - 1, wheel);
                    }
                }
                if (oileffect_tractionat90[player - 1] >= old_tractionat90[player - 1])
                {
                    for (int wheel = 0; wheel <= 3; wheel++)
                    {
                        SetWheelParam<float>(CDWheel::TractionAt90, oileffect_tractionat90[player - 1], player - 1, wheel);
                    }
                }
                else
                {
                    for (int wheel = 0; wheel <= 3; wheel++)
                    {
                        SetWheelParam<float>(CDWheel::TractionAt90, old_tractionat90[player - 1], player - 1, wheel);
                    }
                }
                if ((oileffect_tractionat90[player - 1] <= old_tractionat90[player - 1]) && (oileffect_latforce[player - 1] <= old_latforce[player - 1]))
                {
                    oileffect_init[player - 1] = false;
                }
            }
            else
            {
                old_latforce[player - 1] = GetWheelParam<float>(CDWheel::LatForce, player - 1, 0);
                old_tractionat90[player - 1] = GetWheelParam<float>(CDWheel::TractionAt90, player - 1, 0);
            }
        }
    }
    else if (GetRaceState() == (BYTE)CDRaceState::Countdown)
    {
        LOOP_PLAYERS
        {
            SetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface01 + 0x1), 0, player - 1);
            SetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface02 + 0x1), 0, player - 1);
            SetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface03 + 0x1), 0, player - 1);
            SetPlayerParam<BYTE>((CDPlayer)((int)CDPlayer::Surface04 + 0x1), 0, player - 1);

            oileffect_init[player - 1] = false;
        }
    }
}

void AirTimeLogic()
{
    injector::MakeJMP(0x5AAE7A, AirTimeList, true);
    injector::MakeJMP(0x63E187, AirTimeListRanking, true);
}

void NoDamage()
{
    if (NoDamage_init == false)
    {
        injector::MakeJMP(0x5835F4, NoDamageSelect, true);
        injector::MakeNOP(0x5DAFBC, 6, true);
        injector::MakeNOP(0x5DAFCC, 6, true);

        injector::MakeJMP(0x561F42, NoDamageSelect_MP, true);
        injector::MakeJMP(0x56741A, NoDamageSelect_MP2, true);
        injector::MakeJMP(0x563B62, NoDamageSelect_MP3, true);

        NoDamage_init = true;
    }

    LOOP_PLAYERS
    {
        if (GetPlayerParam<float>(CDPlayer::DeformFactor, player - 1) < 0.f)
        {
            SetPlayerParam(CDPlayer::EnergyLoss, 0.f, player - 1);
            SetPlayerParam(CDPlayer::DeformFactor, 0.f, player - 1);
        }
    }
}

void DisableHeightDependentCarRespawn()
{
    //injector::MakeNOP(0x4D7848, 2, true); // disable height limit
    injector::WriteMemory(0x6C246E, -100.f, true);
}

void FixDriverModels()
{
    injector::WriteMemory<BYTE>(0x5D62C9, 0xEB, true);
}

const char* swtTimeOfDay_Name = "swtTimeOfDay";
uintptr_t swtTimeOfDay_Ptr;

const char* forcetimeofday_var = "forcetimeofday";

int ambload_ptr;

void __declspec(naked) a_SwtTimeOfDayDeclr()
{
    __asm
	{
		call sub_6959C9
		
		// declaring the UI elements
	
		mov ebx, -1
		mov edx, dword ptr [swtTimeOfDay_Name]
		lea eax, [esp + 0x4B0]
		call sub_69586C
		mov edx, eax
		mov eax, ecx
		call sub_49B170
		mov ds: [swtTimeOfDay_Ptr], eax
		xor edx, edx
		lea eax, [esp + 0x4B0]
		call sub_6959C9
	
		// assigning the functions to the UI elements

		mov ebx, -1
		mov edx, dword ptr [swtTimeOfDay_Name]
		lea eax, [esp + 0x4F0]
		call sub_69586C
		mov ebx, 0
		mov edx, eax
		mov eax, ecx
		call sub_4A0410
		mov ds: [swtTimeOfDay_Ptr], eax
		xor edx, edx
		lea eax, [esp + 0x4F0]
		call sub_6959C9

		jmp loc_588AEE

    sub_677C00:
        push 0x677C00
        retn

    sub_4B37B0:
        push 0x4B37B0
        retn

	sub_695AA9:
		push 0x695AA9
		retn

	sub_695DB9:
		push 0x695DB9
		retn

	sub_69586C:
		push 0x69586C
		retn

	sub_6959C9:
		push 0x6959C9
		retn

	sub_49B170:
		push 0x49B170
		retn

	loc_588AEE:
		push 0x588AEE
		retn

	sub_4A0410:
		push 0x4A0410
		retn

	sub_52CE50:
		push 0x52CE50
		retn

	sub_539A0F:
		push 0x539A0F
		retn

	sub_4AF990:
		push 0x4AF990
		retn

	sub_672700:
		push 0x672700
		retn

	sub_5E4D20:
		push 0x5E4D20
		retn
	}
}

const char* Seltrack_Section = "CrashPatch.seltrack";
const char* DefaultAmb_Key = "DefaultAmbience";
const char* DefaultAmb_ID = "default";

const char* Settings_Section = "gametext/settings.txt";
const char* RandomAmb_Key = "RANDOM";
const char* RandomAmb_ID = "random";

int ambsys_ptr;

extern "C" __declspec(naked) void CrashPatch_EditorCategorySwitchCapacityHook()
{
    __asm
    {
        push ebx
        push edi
        push ebp

        mov eax, dword ptr [esp+70h]
        mov eax, dword ptr [eax+4]
        movsx edx, byte ptr [esp+74h] 
        mov ecx, 004DCA30h 
        call ecx

        movsx edx, ax
        cmp edx, 1
        jge category_capacity_ready
        mov edx, 1

    category_capacity_ready:
        mov ebx, edx

        mov edx, ebx
        mov eax, dword ptr ds:[007A9184h]
        mov ecx, 004B2790h 
        call ecx

        xor esi, esi
        pop ebp
        pop edi
        pop ebx
        ret
    }
}

extern "C" __declspec(naked) void CrashPatch_EditorAmbienceSwitchCapacityHook()
{
    __asm
    {
        pushfd
        pushad
        mov eax, dword ptr [esp+1Ch]
        mov ecx, 0042F4F0h         
        call ecx
        mov dword ptr [esp+1Ch], eax

        mov ecx, 00431600h 
        call ecx
        movsx edi, ax
        mov edx, edi
        cmp edx, 1
        jge editor_ambience_capacity_ready
        mov edx, 1   

    editor_ambience_capacity_ready:
        mov ebx, edx
        mov edx, ebx
        mov eax, dword ptr ds:[007A934Ch]
        mov ecx, 004B2790h   
        call ecx

        popad    
        popfd
        ret
    }
}

void CrashPatch_InstallEditorSwitchCapacityFixes()
{
    static bool installed = false;
    if (installed)
        return;

    injector::MakeCALL(0x4E56C6, CrashPatch_EditorCategorySwitchCapacityHook, true);
    injector::MakeCALL(0x5996AD, CrashPatch_EditorAmbienceSwitchCapacityHook, true);
    installed = true;

}

extern "C" void __cdecl CrashPatch_ResizeTimeOfDaySwitch_C()
{
    const DWORD ambienceSystem = static_cast<DWORD>(ambsys_ptr);
    const DWORD switchControl = static_cast<DWORD>(swtTimeOfDay_Ptr);
    if (!ambienceSystem || !switchControl)
        return;

    WORD loadedAmbiences = 0;
    __asm
    {
        mov eax, ambienceSystem
        mov ecx, 431600h 
        call ecx
        mov loadedAmbiences, ax
    }

    DWORD capacity = static_cast<DWORD>(loadedAmbiences) + 2; // Default + Random
    if (capacity < 2)
        capacity = 2;
    if (capacity > 0xFFFF)
        capacity = 0xFFFF;

    __asm
    {
        mov eax, switchControl
        mov edx, capacity
        mov ebx, 0FFFFFFFFh
        mov ecx, 4B2790h   
        call ecx
    }
}

std::string GetAmbDisplayName(int index)
{
    DWORD addr = injector::ReadMemory<DWORD>(injector::ReadMemory<DWORD>(ambsys_ptr + 0x4) + (0x310 * index));
    return GetString((void*)addr);
}

std::string GetAmbFileName(int index)
{
    DWORD addr = injector::ReadMemory<DWORD>(injector::ReadMemory<DWORD>(ambsys_ptr + 0x4) + (0x310 * index + 0x10));
    return GetString((void*)addr);
}

int g_AmbNameBuffer;
int g_AmbFileBuffer;

extern "C" const char* __cdecl GetAmbDisplayName_C(int index)
{
    static std::string tmp;
    tmp = GetAmbDisplayName(index);
    return tmp.c_str();
}

extern "C" const char* __cdecl GetAmbFileName_C(int index)
{
    static std::string tmp;
    tmp = GetAmbFileName(index).data();
    return tmp.c_str();
}

void __declspec(naked) SetupEventTimeSettings_MainFunc()
{
    __asm
    {
        call sub_4AF1B0

        mov eax, 0x18
        mov edx, -1
        call sub_6958F9

        mov [esp+0x288], dx
        call sub_42F4F0
        mov ambsys_ptr, eax

        pushfd
        pushad
        call CrashPatch_ResizeTimeOfDaySwitch_C
        popad
        popfd

        mov ebx, -1
		mov edx, 0x6D00D6
		lea eax, [esp + 0x6F0]
		call sub_69586C
		mov ebx, dword ptr [DefaultAmb_Key]
		mov edx, dword ptr [Seltrack_Section]
		mov ecx, eax
		mov eax, ds: [0x7E3110]
		call sub_66F410
		mov ebx, -1
		mov edx, eax
		lea eax, [esp + 0x6B0]
		call sub_69586C
		mov ebx, -1
		mov edx, dword ptr [DefaultAmb_ID]
		mov esi, eax
		lea eax, [esp + 0x690]
		call sub_69586C
		mov	edi, ds: [swtTimeOfDay_Ptr]
		mov ebx, esi
		mov edx, eax
		mov eax, edi
		call sub_4B3460
		lea eax, [esp + 0x690]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6B0]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6F0]
		xor edx, edx
		call sub_6959C9

        mov ebx, -1
		mov edx, 0x6D00D6
		lea eax, [esp + 0x6F0]
		call sub_69586C
		mov ebx, dword ptr [RandomAmb_Key]
		mov edx, dword ptr [Settings_Section]
		mov ecx, eax
		mov eax, ds: [0x7E3110]
		call sub_66F410
		mov ebx, -1
		mov edx, eax
		lea eax, [esp + 0x6B0]
		call sub_69586C
		mov ebx, -1
		mov edx, dword ptr [RandomAmb_ID]
		mov esi, eax
		lea eax, [esp + 0x690]
		call sub_69586C
		mov	edi, ds: [swtTimeOfDay_Ptr]
		mov ebx, esi
		mov edx, eax
		mov eax, edi
		call sub_4B3460
		lea eax, [esp + 0x690]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6B0]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6F0]
		xor edx, edx
		call sub_6959C9

        mov eax, dword ptr [ambsys_ptr]
        xor ecx, ecx
        mov esi, eax
        mov [esp + 0x284], ecx

        mov [esp + 0x300], eax
        movzx ecx, word ptr [eax]
        xor ebx, ebx

        mov [esp + 0x520], ebx
        
    start_loop:
        cmp ebx, ecx
        jge end_loop
        mov [esp + 0x530], ecx


        // Display name
        push [esp + 0x520]
        call GetAmbDisplayName_C
        add esp, 4

        mov [g_AmbNameBuffer], eax

        // ID
        push [esp + 0x520]
        call GetAmbFileName_C
        add esp, 4

        mov [g_AmbFileBuffer], eax

        mov ebx, -1
		mov edx, 0x6D00D6
		lea eax, [esp + 0x6F0]
		call sub_69586C
		mov ecx, eax
		mov ebx, -1
		mov edx, [g_AmbNameBuffer]
		lea eax, [esp + 0x6B0]
		call sub_69586C
		mov ebx, -1
		mov edx, [g_AmbFileBuffer]
		mov esi, eax
		lea eax, [esp + 0x690]
		call sub_69586C
		mov	edi, ds: [swtTimeOfDay_Ptr]
		mov ebx, esi
		mov edx, eax
		mov eax, edi
		call sub_4B3460
		lea eax, [esp + 0x690]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6B0]
		xor edx, edx
		call sub_6959C9
		lea eax, [esp + 0x6F0]
		xor edx, edx
		call sub_6959C9

        mov ecx, [esp + 0x530]
		inc [esp + 0x520]
        mov ebx, [esp + 0x520]
        jmp start_loop

    end_loop:
        mov ebx, -1
		mov edx, dword ptr [DefaultAmb_ID]
		lea eax, [esp+0x530]
		call sub_69586C
		mov ecx, ds: [swtTimeOfDay_Ptr]
		mov edx,eax
		mov eax,ecx
		call sub_4B37B0
		lea eax, [esp+0x530]
        jmp loc_588F0D

    sub_4B37B0:
        push 0x4B37B0
        retn

    sub_66F410:
        push 0x66F410
        retn

    sub_431260:
        push 0x431260
        retn

    sub_5FA780:
        push 0x5FA780
        retn

    sub_6872D0:
        push 0x6872D0
        retn

    sub_4B38B0:
        push 0x4B38B0
        retn

    sub_431600:
        push 0x431600
        retn

    sub_431680:
        push 0x431680
        retn

    sub_4B3460:
        push 0x4B3460
        retn

    sub_687050:
        push 0x687050
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    sub_696097:
        push 0x696097
        retn

    sub_696365:
        push 0x696365
        retn

    sub_42F4F0:
        push 0x42F4F0
        retn

    sub_6958F9:
        push 0x6958F9
        retn

    sub_4B26F0:
        push 0x4B26F0
        retn

    sub_4B2790:
        push 0x4B2790
        retn

    sub_4AF1B0:
        push 0x4AF1B0
        retn

    loc_588F0D:
        push 0x588F0D
        retn
    }
}

std::string amb_option = "DEFAULT";

void SetupEventTimeSettings_Apply()
{
    int amb_switch_sel = injector::ReadMemory<short>(swtTimeOfDay_Ptr + 0x170);

    if (!CDRace())
    {
        if (amb_switch_sel == 0)
        {
            amb_option = "DEFAULT";
        }
        else if (amb_switch_sel == 1)
        {
            amb_option = "RANDOM";
        }
        else
        {
            amb_option = GetAmbFileName(amb_switch_sel - 2).data();
        }
    }
}

void __declspec(naked) a_SetupEventTimeSettings_Apply()
{
    __asm
    {
        call SetupEventTimeSettings_Apply

        mov ebx, esp
        mov edx, ds: [0x7A87F9]

        jmp loc_58A079

    loc_58A079:
        push 0x58A079
        retn
    }
}

void SetupEventTimeSettings_ApplyForCareer()
{
    auto event_info = ParseEventInfo(GetString(injector::ReadMemory<void*>(0x7A8800)));
    amb_option = GetStringEventParam(event_info, forcetimeofday_var);
    if (amb_option.empty())
    {
        amb_option = "DEFAULT";
    }
}

void SetupEventTimeSettings_ApplyForRace()
{
    if (!IsServer())
    {
        SetupEventTimeSettings_ApplyForCareer();
    }

    if (amb_option != "DEFAULT")
    {
        AllocString(ambload_ptr + 0x50, amb_option);
    }
}

int save_this_boy;

void __declspec(naked) a_SetupEventTimeSettings_ApplyForRace()
{
    __asm
    {
        mov save_this_boy, eax
        mov ambload_ptr, esp
        call SetupEventTimeSettings_ApplyForRace
        mov eax, save_this_boy

        mov ecx, -1
        jmp loc_63BCDF

    loc_63BCDF:
        push 0x63BCDF
        retn
    }
}

void __declspec(naked) a_SetupEventTimeSettings_ApplyForCareer()
{
    __asm
    {
        call sub_6959C9
        call SetupEventTimeSettings_ApplyForCareer
        jmp loc_51710E

    sub_6959C9:
        push 0x6959C9
        retn

    loc_51710E:
        push 0x51710E
        retn
    }
}

void __declspec(naked) a_SetupEventTimeSettings_ApplyForMiniGames()
{
    __asm
    {
        call sub_59D340
        call SetupEventTimeSettings_ApplyForCareer
        jmp loc_5495DA

    sub_59D340:
        push 0x59D340
        retn

    loc_5495DA:
        push 0x5495DA
        retn
    }
}

void SetupEventTimeSettings_SetForMP()
{
    std::string event_info = GetString(injector::ReadMemory<void*>(0x7A8800));
    event_info += " " + (std::string)forcetimeofday_var + "=" + amb_option;
    AllocString(0x7A8800, event_info);
}

void __declspec(naked) a_SetupEventTimeSettings_SetForMP()
{
    __asm
    {
        call sub_57D6C0

        call SetupEventTimeSettings_Apply
        call SetupEventTimeSettings_SetForMP

        jmp loc_589949

    sub_57D6C0:
        push 0x57D6C0
        retn

    loc_589949:
        push 0x589949
        retn
    }
}

void SetupEventTimeSettings()
{
    amb_option.reserve(8192);

    const char* seltrack_page = "seltrack2.cgf";

    injector::WriteMemory(0x529617, seltrack_page, true);
    injector::WriteMemory(0x539512, seltrack_page, true);
    injector::WriteMemory(0x547D2F, seltrack_page, true);
    injector::WriteMemory(0x564793, seltrack_page, true);
    injector::WriteMemory(0x564B7C, seltrack_page, true);
    injector::WriteMemory(0x567AE5, seltrack_page, true);
    injector::WriteMemory(0x56F4B1, seltrack_page, true);
    injector::WriteMemory(0x56F4B1, seltrack_page, true);

    injector::MakeJMP(0x588AE9, a_SwtTimeOfDayDeclr);
    injector::MakeJMP(0x588F08, SetupEventTimeSettings_MainFunc);
    injector::MakeJMP(0x58A071, a_SetupEventTimeSettings_Apply);
    injector::MakeJMP(0x63BCDA, a_SetupEventTimeSettings_ApplyForRace);
    injector::MakeJMP(0x517109, a_SetupEventTimeSettings_ApplyForCareer);
    injector::MakeJMP(0x5495D5, a_SetupEventTimeSettings_ApplyForMiniGames);
    injector::MakeJMP(0x589944, a_SetupEventTimeSettings_SetForMP);

    CrashPatch_InstallEditorSwitchCapacityFixes();

    injector::MakeNOP(0x679C2A, 2); // we need to NOP this instruction to force vertex shadow file always updating (because every ambience has different sun position)
    injector::WriteMemory<BYTE>(0x4F66A0, 0xC3, true);
}

namespace MultiplayerLobbyAmbienceInfo
{
    constexpr DWORD kLobbyEventInfoObject = 0x7A7764;
    constexpr DWORD kNativeTextDrawAddress = 0x482930;
    constexpr DWORD kSub562790DamageValueReturn = 0x56348B;
    constexpr DWORD kSub5650F0DamageValueReturn = 0x5663D1;
    constexpr int kNativeRowSpacing = 0x0F;
    constexpr float kColumnDelta = 255.0f - 17.0f;

    std::string ReadLobbyEventInfo()
    {
        return StuntShowAirTimePatch::ReadNativeStringObject(
            reinterpret_cast<const void*>(kLobbyEventInfoObject));
    }

    bool EqualsNoCase(const std::string& left, const std::string& right)
    {
        if (left.size() != right.size())
            return false;

        return std::equal(left.begin(), left.end(), right.begin(),
            [](unsigned char a, unsigned char b)
            {
                return std::tolower(a) == std::tolower(b);
            });
    }

    std::string GetAmbienceFileKey(const std::string& value)
    {
        const std::string::size_type first = value.find_first_not_of(" \t\r\n\"'");
        if (first == std::string::npos)
            return std::string();

        const std::string::size_type last = value.find_last_not_of(" \t\r\n\"'");
        std::string key = value.substr(first, last - first + 1);
        const std::string::size_type slash = key.find_last_of("/\\");
        if (slash != std::string::npos)
            key.erase(0, slash + 1);
        return key;
    }

    bool HasLocalizedAmbienceKey(const std::string& key)
    {
        if (key.empty())
            return false;

        const char* section = Settings_Section;
        const char* keyText = key.c_str();
        BYTE found = 0;

        __asm
        {
            push ebx
            mov eax, ds:[0x7E3110]
            mov edx, section
            mov ebx, keyText
            mov ecx, 0x66F360
            call ecx
            mov found, al
            pop ebx
        }

        return found != 0;
    }

    std::string TryLocalizedAmbienceName(const std::string& key)
    {
        if (!HasLocalizedAmbienceKey(key))
            return std::string();

        const char* localized = LocStr(Settings_Section, key.c_str());
        if (!localized || !*localized)
            return std::string();
        return std::string(localized);
    }

    bool HasAmbienceExtension(const std::string& key)
    {
        return key.size() >= 4 &&
            EqualsNoCase(key.substr(key.size() - 4), ".amb");
    }

    bool SameAmbienceFileKey(const std::string& left, const std::string& right)
    {
        const std::string leftKey = GetAmbienceFileKey(left);
        const std::string rightKey = GetAmbienceFileKey(right);
        if (EqualsNoCase(leftKey, rightKey))
            return true;

        const std::string leftStem = HasAmbienceExtension(leftKey)
            ? leftKey.substr(0, leftKey.size() - 4) : leftKey;
        const std::string rightStem = HasAmbienceExtension(rightKey)
            ? rightKey.substr(0, rightKey.size() - 4) : rightKey;
        return EqualsNoCase(leftStem, rightStem);
    }

    void AddAmbienceLookupKey(std::vector<std::string>& keys, const std::string& key)
    {
        if (key.empty())
            return;

        for (const std::string& existing : keys)
        {
            if (EqualsNoCase(existing, key))
                return;
        }
        keys.push_back(key);
    }

    std::string ResolveDisplayName(const std::string& ambienceId)
    {
        if (ambienceId.empty() || EqualsNoCase(ambienceId, "DEFAULT"))
            return LocStr(Seltrack_Section, DefaultAmb_Key);

        if (EqualsNoCase(ambienceId, "RANDOM"))
            return LocStr(Settings_Section, RandomAmb_Key);

        const std::string fileKey = GetAmbienceFileKey(ambienceId);
        std::vector<std::string> lookupKeys;
        AddAmbienceLookupKey(lookupKeys, ambienceId);
        AddAmbienceLookupKey(lookupKeys, fileKey);

        if (HasAmbienceExtension(fileKey))
            AddAmbienceLookupKey(lookupKeys, fileKey.substr(0, fileKey.size() - 4));
        else
            AddAmbienceLookupKey(lookupKeys, fileKey + ".amb");

        if (ambsys_ptr >= 0x10000 && ambsys_ptr <= 0x7FFF0000 &&
            StuntShowAirTimePatch::IsReadableRange(
                reinterpret_cast<const void*>(ambsys_ptr), 8))
        {
            const WORD count = injector::ReadMemory<WORD>(ambsys_ptr);
            const DWORD table = injector::ReadMemory<DWORD>(ambsys_ptr + 4);
            if (table >= 0x10000 && table <= 0x7FFF0000 && count <= 64)
            {
                for (WORD i = 0; i < count; ++i)
                {
                    const uintptr_t entry = static_cast<uintptr_t>(table) +
                        static_cast<uintptr_t>(i) * 0x310;
                    if (!StuntShowAirTimePatch::IsReadableRange(
                        reinterpret_cast<const void*>(entry), 0x20))
                        break;

                    const std::string tableFileKey = GetAmbienceFileKey(GetAmbFileName(i));
                    bool matches = false;
                    for (const std::string& candidate : lookupKeys)
                    {
                        if (SameAmbienceFileKey(tableFileKey, candidate))
                        {
                            matches = true;
                            break;
                        }
                    }

                    if (matches)
                    {
                        const std::string name = GetAmbDisplayName(i);
                        if (!name.empty() && !EqualsNoCase(name, tableFileKey))
                            return name;
                        break;
                    }
                }
            }
        }

        for (const std::string& candidate : lookupKeys)
        {
            const std::string localized = TryLocalizedAmbienceName(candidate);
            if (!localized.empty())
                return localized;
        }

        return fileKey.empty() ? ambienceId : fileKey;
    }

    std::string GetSelectedAmbienceDisplayName()
    {
        const std::string eventInfo = ReadLobbyEventInfo();
        const auto params = ParseEventInfo(eventInfo);
        std::string ambienceId = GetStringEventParam(params, "forcetimeofday");

        if (ambienceId.empty() && IsServer())
            ambienceId = amb_option;
        if (ambienceId.empty())
            ambienceId = "DEFAULT";

        return ResolveDisplayName(ambienceId);
    }

    bool IsNativeDamageValueDraw(DWORD returnAddress)
    {
        return returnAddress == kSub562790DamageValueReturn ||
            returnAddress == kSub5650F0DamageValueReturn;
    }

    void DrawNativeText(int alignment, float x, float y,
        const char* text, DWORD color, float fade)
    {
        if (!text)
            return;

        DWORD xBits = 0;
        DWORD yBits = 0;
        DWORD fadeBits = 0;
        std::memcpy(&xBits, &x, sizeof(xBits));
        std::memcpy(&yBits, &y, sizeof(yBits));
        std::memcpy(&fadeBits, &fade, sizeof(fadeBits));

        const DWORD drawTarget = kNativeTextDrawAddress;
        __asm
        {
            push ebx
            push 0x3F800000           // finalFlags = 1.0f
            push 0x461C4000           // duration = 10000.0f
            mov eax, fadeBits
            push eax                  // fade copied from the stock Damage draw
            push 0x3F800000           // opacity = 1.0f
            mov eax, color
            push eax
            mov eax, text
            push eax
            mov eax, yBits
            push eax
            mov eax, xBits
            push eax
            push 0x40C00000           // fontHeight = 6.0f

            mov eax, 0x40             // native flags
            mov edx, alignment        // 0 = left key, 2 = right value
            mov ecx, 3                // native text style
            mov ebx, 1                // native auxiliary flag
            call dword ptr [drawTarget]
            // sub_482930 performs RET 0x24; only our saved EBX remains.
            pop ebx
        }
    }

    void DrawRowFromNativeDamageCall(const DWORD* originalStack)
    {
        if (!originalStack || !CDNetwork())
            return;

        const DWORD returnAddress = originalStack[0];
        if (!IsNativeDamageValueDraw(returnAddress))
            return;

        // With the renderer's four register arguments (EAX/EDX/EBX/ECX),
        // the entry stack is: [0]=return, [1]=fontHeight, [2]=X, [3]=Y,
        // [4]=text, [5]=color, [6]=opacity, [7]=fade, [8]=duration,
        // [9]=finalFlags. sub_5F2160 confirms the first float is horizontal
        // (X, scaled by viewport width) and the second is vertical (Y).
        float valueX = 0.0f;
        float damageY = 0.0f;
        float fade = 0.0f;
        std::memcpy(&valueX, &originalStack[2], sizeof(valueX));
        std::memcpy(&damageY, &originalStack[3], sizeof(damageY));
        std::memcpy(&fade, &originalStack[7], sizeof(fade));
        if (!std::isfinite(valueX) || !std::isfinite(damageY) ||
            !std::isfinite(fade) || valueX < -4096.0f ||
            valueX > 4096.0f || damageY < -4096.0f || damageY > 4096.0f)
            return;

        const char* kAmbienceLabel = LocStr("intrface/trkmodes.cgf", "swtTimeOfDay.Caption");
        const std::string ambienceName = GetSelectedAmbienceDisplayName();
        if (ambienceName.empty())
            return;

        const float leftX = valueX - kColumnDelta;
        const float ambienceY = damageY + static_cast<float>(kNativeRowSpacing);

        DrawNativeText(0, leftX, ambienceY, kAmbienceLabel, 0xFFFFFF, fade);
        DrawNativeText(2, valueX, ambienceY, ambienceName.c_str(), 0xC7C7C7, fade);
    }
}

extern "C" void __cdecl MPDrawLobbyAmbienceRow_C(const DWORD* originalStack)
{
    MultiplayerLobbyAmbienceInfo::DrawRowFromNativeDamageCall(originalStack);
}

void __declspec(naked) a_MissileCapacity()
{
    __asm
    {
        lea eax, [esp + 0x530]
        call sub_695B53
        call sub_6960F0
        mov [ebp + 0x6600], eax

        jmp loc_45FE67

    loc_45FE67:
        push 0x45FE67
        retn

    sub_695B53:
        push 0x695B53
        retn

    sub_6960F0:
        push 0x6960F0
        retn
    }
}

void __declspec(naked) a_MissileCapacity2()
{
    __asm
    {
        mov[esi + 0x6838], ebp
        mov[esi + 0x7310], ebp

        jmp loc_46493B

    loc_46493B:
        push 0x46493B
        retn
    }
}

void MissileCapacity()
{
    injector::MakeJMP(0x45FE5D, a_MissileCapacity);
    injector::MakeJMP(0x464935, a_MissileCapacity2);
}

void __declspec(naked) a_MissileFlightThrustActivationGuard()
{
    __asm
    {
        cmp byte ptr [eax + 0x75], 0
        jne missile_flight_call_native_thrust

        cmp byte ptr [eax + 0x95B], 0
        jne missile_flight_call_native_thrust

        mov byte ptr [eax + 0x95B], 1

    missile_flight_call_native_thrust:
        push 0x4D9940
        retn
    }
}

void MissileFlightStabilityFix()
{
    injector::MakeCALL(0x479FBE, a_MissileFlightThrustActivationGuard, true);
}

void FixCrash_MissileAmmo()
{
    injector::WriteMemory<short>(0x4497F8, 0x0AEB, true);
    injector::MakeNOP(0x449827, 6, true);
    injector::MakeNOP(0x44A909, 6, true);
}

float spec_arrow_size = 8.f;
float spec_arrow_posy = 452.f;
float spec_arrow_l_rot = -64.f;
float spec_arrow_r_rot = 64.f;
float spec_arrow_l_posx;
float spec_arrow_r_posx;
float spec_arrow_xoffset = 100.f;

void __declspec(naked) a_SpectatorArrowBtns()
{
    __asm
    {
        mov eax, ds: [0x78D5F0]
        mov eax, [esp + 0x110]
        cmp byte ptr [eax + 0x734], 0
        je truecond_first
        jmp loc_5A4016

    truecond_first:
        mov eax, ds: [0x78D5F0]
        cmp byte ptr [eax + 0x15], 0
        je truecond

        mov eax, ds: [0x7CF700]
        call sub_5EA350
        fld dword ptr [eax + 0x1C]
        fmul ds: [0x6E3336]

        fld st(0)
        fsub dword ptr [spec_arrow_xoffset]
        fstp dword ptr[spec_arrow_l_posx]

        fadd dword ptr [spec_arrow_xoffset]
        fstp dword ptr [spec_arrow_r_posx]

        push 0
        push 0x3F800000
        push spec_arrow_size
        push spec_arrow_l_rot
        push spec_arrow_posy
        push spec_arrow_l_posx
        mov al, 1
        call sub_4A7E10

        push 0
        push 0x3F800000
        push spec_arrow_size
        push spec_arrow_r_rot
        push spec_arrow_posy
        push spec_arrow_r_posx
        mov al, 1
        call sub_4A7E10

    truecond:
        mov eax, [esp + 0x110]

        jmp loc_5A4016

    sub_5EA350:
        push 0x5EA350
        retn

    sub_4A7E10:
        push 0x4A7E10
        retn

    loc_5A4016:
        push 0x5A4016
        retn
    }
}

float spec_playername_posy_1 = 445.f;
float spec_playername_posy_2 = 460.f;

float spec_playername_posy;


void __declspec(naked) a_SpectatorPlayerName()
{
    __asm
    {
        mov edx, ds: [0x78D5F0]
        cmp byte ptr [edx + 0xAE], 1
        je truecond
        push spec_playername_posy_1
        jmp loc_5A478B

    truecond:
        push spec_playername_posy_2
        jmp loc_5A478B

    loc_5A478B:
        push 0x5A478B
        retn
    }
}

void __declspec(naked) a_SpectatorRace()
{
    __asm
    {
        mov eax, ds: [0x78D5F0]
        mov al, [eax]
        cmp al, 3   // Race
        je loc_64F336

        mov eax, ds: [0x78CEE0]
        jmp loc_64F2E8

    loc_64F2E8:
        push 0x64F2E8
        retn

    loc_64F336:
        push 0x64F336
        retn
    }
}

void __declspec(naked) a_SpectatorControls()
{
    __asm
    {
        mov edx, 0xCD   // ARROW RIGHT
        mov eax, ds: [0x78D5F4]
        call sub_490D70
        test al, al
        je check_left
        mov edx, 0xCD   // ARROW RIGHT
        jmp loc_64F36E

    check_left:
        mov edx, 0xCB   // ARROW LEFT
        mov eax, ds: [0x78D5F4]
        call sub_490D70
        test al, al
        je loc_64ED99
        mov edx, 0xCB   // ARROW LEFT
        mov eax, ds: [0x78D5F4]
        call sub_491010
        mov eax, [esi + 0x10]
        call sub_63CB30
        call sub_5A6130
        movsx edx, al
        mov eax, ds: [0x78CED9]
        sar eax, 0x18
        dec eax
        cmp edx, 0
        je falsecond
        mov eax, [esi + 0x10]
        call sub_63CB30
        call sub_5A6130
        dec al
        movsx edx, al
        mov eax, [esi + 0x10]
        call sub_63CB30
        call sub_5A5DA0
        mov eax, [esi + 0x10]
        call sub_63CB30
        call sub_5A6130
        movsx eax, al
        lea edx, [eax * 8 + 00000000]
        mov eax, ds: [0x78CEE0]
        mov edx, [edx + eax + 0x4]
        mov eax, [esi + 0x10]
        call sub_63CB50
        call sub_431E30
        add esp, 0x1A4
        pop ebp
        pop edi
        pop esi
        pop edx
        pop ecx
        pop ebx
        ret

    falsecond:
        mov eax,[esi+0x10]
        mov edx, ds: [0x78CED9]
        sar edx, 0x18
        dec edx
        call sub_63CB30
        call sub_5A5DA0
        mov edx, ds: [0x78CEE0]
        mov eax,[esi+0x10]
        mov ebx, ds: [0x78CED9]
        sar ebx, 0x18
        dec ebx
        mov edx,[edx + 0x08 * ebx + 0x04]
        call sub_63CB50
        call sub_431E30
        add esp,0x1A4
        pop ebp
        pop edi
        pop esi
        pop edx
        pop ecx
        pop ebx
        ret 

    sub_431E30:
        push 0x431E30
        retn

    sub_63CB50:
        push 0x63CB50
        retn

    sub_5A5DA0:
        push 0x5A5DA0
        retn

    sub_5A6130:
        push 0x5A6130
        retn

    sub_63CB30:
        push 0x63CB30
        retn

    sub_491010:
        push 0x491010
        retn

    loc_64F36E:
        push 0x64F36E
        retn

    loc_64ED99:
        push 0x64ED99
        retn

    sub_490D70:
        push 0x490D70
        retn

    loc_64F373:
        push 0x64F373
        retn
    }
}

void __declspec(naked) a_SpectatorCheck1()
{
    __asm
    {
        cmp byte ptr ds: [0x78CEDC], 1
        je loc_64F2CF
        jmp loc_64FC9B

    loc_64FC9B:
        push 0x64FC9B
        retn

    loc_64F2CF:
        push 0x64F2CF
        retn
    }
}

void __declspec(naked) a_SpectatorCheck2()
{
    __asm
    {
        cmp byte ptr ds: [0x78CEDC], 1
        je loc_64FD3B
        jmp loc_64FD00

    loc_64FD00:
        push 0x64FD00
        retn

    loc_64FD3B:
        push 0x64FD3B
        retn
    }
}

void SwitchToSpectator()
{
    //injector::MakeNOP(0x64FC95, 6, true);
    //injector::MakeNOP(0x64FCFE, 2, true);
    injector::MakeJMP(0x64FC92, a_SpectatorCheck1, true);
    injector::MakeJMP(0x64FCE9, a_SpectatorCheck2, true);
    injector::MakeJMP(0x64F2E3, a_SpectatorRace, true);
    injector::MakeJMP(0x5A4786, a_SpectatorPlayerName, true);

    injector::MakeJMP(0x5A400F, a_SpectatorArrowBtns, true);
    injector::MakeJMP(0x64F352, a_SpectatorControls, true);
}

void __declspec(naked) a_DisableCarHorn()
{
    __asm
    {
        cmp dword ptr [eax + 0x6EBC], 0
        jne falsecond
        retn

    falsecond:
        push ebx
        push ecx
        push edx
        push 0
        jmp loc_43E1B5

    loc_43E1B5:
        push 0x43E1B5
        retn
    }
}

void DisableCarHorn()
{
    injector::MakeJMP(0x43E1B0, a_DisableCarHorn, true);
}

void __declspec(naked) a_FixCamReset()
{
    __asm
    {
        cmp edx, 6   // 6 - intro cam
        je loc_431BB3
        mov [ecx + 0x10], 0
        jmp loc_431BB3

    loc_431BB3:
        push 0x431BB3
        retn
    }
}

void FixCamReset()
{
    injector::MakeJMP(0x431BAC, a_FixCamReset, true);
}

void __declspec(naked) a_LookBackCamFix()
{
    __asm
    {
        cmp byte ptr ds: [0x78E4D8], 0
        je skip
        mov byte ptr [eax + 0x15], 0
        mov byte ptr [eax + 0x16], 0
    skip:
        mov [esp+0xFEC],eax

        jmp loc_431FD8

    loc_431FD8:
        push 0x431FD8
        retn
    }
}

void LookBackCamFix()
{
    injector::MakeJMP(0x431FD1, a_LookBackCamFix, true);
}

const char* ironhorze_fb1 = "ironhorze.fb1";

void __declspec(naked) a_IronhorzeBumperFix()
{
    __asm
    {
        call sub_6959C9

        mov ebx, -1
        call sub_6959C9
        mov edx, ironhorze_fb1
        lea eax, [esp + 0x1F0]
        call sub_69586C
        mov ebx, eax
        mov edx, esi
        lea eax, [esp + 0x200]
        call sub_676540
        mov edx, eax
        mov eax, esi
        call sub_695F1D
        lea eax, [esp + 0x200]
        xor edx, edx
        call sub_6959C9
        lea eax, [esp + 0x1F0]
        xor edx, edx
        mov ebx, -1
        call sub_6959C9

        jmp loc_5DE33F

    loc_5DE33F:
        push 0x5DE33F
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    sub_695F1D:
        push 0x695F1D
        retn

    sub_676540:
        push 0x676540
        retn

    sub_69586C:
        push 0x69586C
        retn
    }
}

void IronhorzeBumperFix()
{
    injector::MakeJMP(0x5DE33A, a_IronhorzeBumperFix, true);
}

void __declspec(naked) a_StuntScoreFix()
{
    __asm
    {
        cmp byte ptr ds: [0x7CBFD0], 1
        jne skip

        push ecx
        mov ecx, [eax + 0x95DC]
        add [eax + 0x7990], ecx
        pop ecx

    skip:
        mov ds: [0x7BC9EC], dl

        jmp loc_575691

    loc_575691:
        push 0x575691
        retn
    }
}

void StuntScoreFix()
{
    injector::MakeJMP(0x57568B, a_StuntScoreFix, true);
}

float g_MinigunTargetDamageFactor;

void __cdecl ApplyMinigunGameDBSValues(DWORD minigunObject)
{
    if (!minigunObject)
        return;

    *reinterpret_cast<float*>(minigunObject + static_cast<DWORD>(CDMinigun::Ammo)) = GetDBSValue("Minigun.Ammo");
    *reinterpret_cast<float*>(minigunObject + static_cast<DWORD>(CDMinigun::ShotsPerSec)) = GetDBSValue("Minigun.ShotsPerSec");
    g_MinigunTargetDamageFactor = GetDBSValue("Minigun.TargetDamageFactor");
}

void __declspec(naked) a_MinigunPreLoadValues()
{
    __asm
    {
        pushfd
        pushad
        push ebp
        call ApplyMinigunGameDBSValues
        add esp, 4
        popad
        popfd
        push 0x4748B2
        retn
    }
}

void __declspec(naked) a_MinigunTargetDamageFactor()
{
    __asm
    {
        fld dword ptr [ebx]
        fmul dword ptr [g_MinigunTargetDamageFactor]
        fstp dword ptr [ebx]

        fld dword ptr [ebx + 4]
        fmul dword ptr [g_MinigunTargetDamageFactor]
        fstp dword ptr [ebx + 4]

        fld dword ptr [ebx + 8]
        fmul dword ptr [g_MinigunTargetDamageFactor]
        fstp dword ptr [ebx + 8]

        call sub_441BF0
        push 0x477E30
        retn

    sub_441BF0:
        push 0x441BF0
        retn
    }
}

void MinigunGameDBSValues()
{
    injector::MakeJMP(0x4748A8, a_MinigunPreLoadValues, true);
    injector::MakeJMP(0x477E2B, a_MinigunTargetDamageFactor, true);
}