#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

// The diagnostic log is stored next to CrashPatch.asi when possible.
extern HMODULE g_hModule;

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
static DWORD g_RandomNumPlatesApplyCount = 0;
static DWORD g_RandomNumPlatesLastScanLogTick = 0;
static DWORD g_RandomNumPlatesLastApplyLogTick = 0;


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

void __declspec(naked) a_WreckingMissileLethalDamageFix()
{
    __asm
    {
        push eax
        mov eax, dword ptr ds: [0x78D5F0]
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
        mov eax, dword ptr ds: [0x78D5F0]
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

void WreckingMissileLethalDamageFix()
{
    injector::MakeJMP(0x4421CD, a_WreckingMissileLethalDamageFix, true);
    injector::MakeJMP(0x44234E, a_WreckingMissileKillerAttributionFix, true);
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

        mov edx, 18
        mov eax, ds: [swtTimeOfDay_Ptr]
        call sub_4B2790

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

        mov eax, 0x18
        mov edx, -1
        call sub_6958F9

        mov [esp+0x288], dx
        call sub_42F4F0
        mov ambsys_ptr, eax

        xor ecx, ecx
        mov esi, eax
        mov [esp + 0x284], ecx

        mov [esp + 0x300], eax
        mov cl, byte ptr [eax]
        movzx ecx, cl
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

    injector::MakeNOP(0x679C2A, 2); // we need to NOP this instruction to force vertex shadow file always updating (because every ambience has different sun position)
    injector::WriteMemory<BYTE>(0x4F66A0, 0xC3, true);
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

//const char* mg_ammo = "Minigun.Ammo";
//const char* mg_sps = "Minigun.ShotsPerSec";
//
//void __declspec(naked) a_MinigunPreLoadValues()
//{
//    __asm
//    {
//        mov edx, mg_ammo
//        mov eax, ds: [0x7E30FC]
//        call sub_666CA0
//
//        mov dword ptr[ebp + 0x4874], eax
//
//        mov edx, mg_sps
//        mov eax, ds: [0x7E30FC]
//        call sub_666CA0
//
//        mov dword ptr [ebp + 0x4878], eax
//
//        jmp loc_4748B2
//
//    loc_4748B2:
//        push 0x4748B2
//        retn
//
//    sub_666CA0:
//        push 0x666CA0
//        retn
//    }
//}
//
//void MinigunPreLoadValues()
//{
//    injector::MakeJMP(0x4748A8, a_MinigunPreLoadValues, true);
//}