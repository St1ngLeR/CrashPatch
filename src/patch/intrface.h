/* Interface patches */

float finishscreen_posy_start = -0.5f;

float intro;

bool intro_anim;

bool skip_intro;

bool ui_menus;

int garage_state;

BYTE seltrack_anim;

bool FixSelTrackPreview_init;

void __declspec(naked) a_NoOppsBombRun()
{
    __asm
    {
        cmp dl, 01
        je loc_581F1E

        cmp dl, 02
        jne loc_5822DA

        jmp loc_581F1E

        loc_5822DA:
            push 0x5822DA
            retn

        loc_581F1E:
            push 0x581F1E
            retn
    }
}

void __declspec(naked) a_FinishScreenBlinds()
{
    __asm
    {
        mov edx, 0x6E22E8
        push finishscreen_posy_start
        jmp sub_59FB67

        sub_59FB67 :
        push 0x59FB67
            retn
    }
}

void __declspec(naked) a_ReplayShowHUD()
{
    __asm
    {
        cmp bh, 6
        je loc_5B9FB7
        cmp bh, 7
        je loc_5B9FB7
        jmp loc_5BA02E

        loc_5B9FB7:
            push 0x5B9FB7
            retn

        loc_5BA02E:
            push 0x5BA02E
            retn
    }
}

void __declspec(naked) a_CarColorSlider()
{
    __asm
    {
        mov ds: 0x795D1C, ah
        mov ds: 0x79620A, ah
        mov ds: 0x796209, ah
        jmp loc_52CE96

    loc_52CE96:
        push 0x52CE96
        retn
    }
}

void __declspec(naked) a_BombRunHUD()
{
    __asm
    {
        mov eax, ds: 0x78D5F0
        call sub_687050
        mov ecx, [eax + 0x70]
        push ecx
        mov eax, ds: 0x78CEE0
        mov eax, [eax + 4]
        mov edx, eax
        mov edx, [edx + 0x97B0]
        jmp loc_5B2696

    sub_687050:
        push 0x687050
        retn

    loc_5B2696:
        push 0x5B2696
        retn
    }
}

extern "C" void __cdecl MPDrawLobbyAmbienceRow_C(const DWORD* originalStack);

static const float CareerSpecsShopOffsetX = -180.0f;
static volatile BYTE CareerSpecsShopLayout = 0;

void __declspec(naked) a_CareerSpecsTextDraw()
{
    __asm
    {
        pushfd
        push eax
        mov eax, [esp + 8]

        cmp eax, 0x56348B
        je append_lobby_ambience_row
        cmp eax, 0x5663D1  
        jne restore_textdraw_context

    append_lobby_ambience_row:
        pushad
        lea eax, [esp + 0x28]
        push eax
        call MPDrawLobbyAmbienceRow_C
        add esp, 4
        popad

    restore_textdraw_context:
        pop eax
        popfd

        push eax
        cmp byte ptr [CareerSpecsShopLayout], 1
        jne no_specs_text_shift

        mov eax, [esp + 4]
        cmp eax, 0x53B90A
        je no_specs_text_shift
        cmp eax, 0x53B5EA
        jb no_specs_text_shift
        cmp eax, 0x53BD3D
        jae no_specs_text_shift

        fld dword ptr [esp + 0x0C]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x0C]

    no_specs_text_shift:
        pop eax
        push esi
        push edi
        push ebp
        mov ebp, esp
        push 0x482935
        retn
    }
}

void __declspec(naked) a_CareerSpecsQuadDraw()
{
    __asm
    {
        cmp byte ptr [CareerSpecsShopLayout], 1
        jne run_specs_quad_normally
        cmp dword ptr [esp], 0x53B661
        je skip_duplicate_specs_background

    run_specs_quad_normally:
        push ecx
        push esi
        push edi
        push ebp
        sub esp, 0x68

        push eax
        cmp byte ptr [CareerSpecsShopLayout], 1
        jne no_specs_quad_shift

        mov eax, [esp + 0x7C]
        cmp eax, 0x53B84C
        jb no_specs_quad_shift
        cmp eax, 0x53BD3D
        jae no_specs_quad_shift

        fld dword ptr [esp + 0x80]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x80]
        fld dword ptr [esp + 0x88]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x88]

    no_specs_quad_shift:
        pop eax
        push 0x60F0A7
        retn

    skip_duplicate_specs_background:
        ret 0x1C
    }
}

void __declspec(naked) a_CareerSpecsImageDraw()
{
    __asm
    {
        push ecx
        push esi
        push edi
        push ebp
        sub esp, 0x68

        push eax
        cmp byte ptr [CareerSpecsShopLayout], 1
        jne no_specs_image_shift

        mov eax, [esp + 0x7C]
        cmp eax, 0x53B84C
        jb no_specs_image_shift
        cmp eax, 0x53BD3D
        jae no_specs_image_shift

        fld dword ptr [esp + 0x80]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x80]
        fld dword ptr [esp + 0x88]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x88]

    no_specs_image_shift:
        pop eax
        push 0x60F957
        retn
    }
}

void __declspec(naked) a_CareerSpecsBarDraw()
{
    __asm
    {
        push eax
        cmp byte ptr [CareerSpecsShopLayout], 1
        jne no_specs_bar_shift

        mov eax, [esp + 4]
        cmp eax, 0x53B1A0
        jb no_specs_bar_shift
        cmp eax, 0x53B4A5
        jae no_specs_bar_shift

        fld dword ptr [esp + 8]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 8]
        fld dword ptr [esp + 0x10]
        fadd dword ptr [CareerSpecsShopOffsetX]
        fstp dword ptr [esp + 0x10]

    no_specs_bar_shift:
        pop eax
        push ebx
        push ecx
        push esi
        push edi
        push ebp
        push 0x60E525
        retn
    }
}

void __declspec(naked) a_CareerSpecsEntry()
{
    __asm
    {
        mov byte ptr [CareerSpecsShopLayout], 0
        cmp dl, byte ptr ds:[0x78ED10]
        jne render_specs_in_place

        mov byte ptr [CareerSpecsShopLayout], 1
        push 0x5387C2
        retn

    render_specs_in_place:
        call sub_53B4B0
        push 0x5387C2
        retn

    sub_53B4B0:
        push 0x53B4B0
        retn
    }
}

void __declspec(naked) a_CareerSpecsAfterPanels()
{
    __asm
    {
        call sub_511400

        cmp byte ptr [CareerSpecsShopLayout], 1
        jne career_specs_done

        call sub_53B4B0
        mov byte ptr [CareerSpecsShopLayout], 0

    career_specs_done:
        push 0x5387F8
        retn

    sub_511400:
        push 0x511400
        retn

    sub_53B4B0:
        push 0x53B4B0
        retn
    }
}

void __declspec(naked) a_ColoredCarsOnRadar()
{
    __asm
    {
        mov eax, ds: 0x78CEE0
        mov eax, [ecx + eax + 4]
        mov eax, [eax + 0x68A8]

        mov edi, eax

        jmp loc_5B75A8

    loc_5B75A8:
        push 0x5B75A8
        retn
    }
}

void __declspec(naked) a_GarageState()
{
    __asm
    {
        mov dl, byte ptr [eax + 0x84]
        mov byte ptr [garage_state], dl
        cmp dl, 04
        jmp loc_535C6E

    loc_535C6E:
        push 0x535C6E
        retn
    }
}

void __declspec(naked) a_HideUnusedElemsTrkLoad()
{
    __asm
    {
        call sub_6959C9

        mov eax, ds: 0x7A92F0   // lblTrackName
        mov dl, 0
        call sub_4970E0

        mov eax, ds : 0x7A92F4  // lblAuthor
        mov dl, 0
        call sub_4970E0

        jmp loc_596250

    loc_596250:
        push 0x596250
        retn

    sub_4970E0:
        push 0x4970E0
        retn

    sub_6959C9:
        push 0x6959C9
        retn
    }
}

void NoOppsBombRun()
{
    injector::MakeJMP(0x581F15, a_NoOppsBombRun, true);
}

void FixNotAvailablePTP()
{
    injector::MakeNOP(0x58ACF1, 6, true);
}

void FixCrash_GarageCurrLine()
{
    injector::MakeNOP(0x533BA8, 6, true);
}

void FixGarageBackFromEmptyTuningList()
{
    injector::MakeNOP(0x538F33, 2, true);
}

void FinishScreenBlinds()
{
    injector::MakeJMP(0x59FB60, a_FinishScreenBlinds, true);
}

void CarColorSlider()
{
    injector::MakeJMP(0x52CE90, a_CarColorSlider, true);
}

void TrackEditorSlopeLimit()
{
    injector::WriteMemory<short>(0x5943CB, 0x1B2, true);
}

void ReplayShowHUD()
{
    injector::MakeNOP(0x5B88E1, 6, true);
    injector::MakeNOP(0x5A4128, 6, true);
    injector::WriteMemory<BYTE>(0x5B8345, 1, true);
    injector::WriteMemory(0x5B84C9, 50.f, true);
    injector::MakeJMP(0x5BA029, a_ReplayShowHUD, true);
}

void IntroMenu()
{
    injector::WriteMemory<BYTE>(0x542493, 3, true);
    injector::WriteMemory<BYTE>(0x5424C0, 3, true);

    if (skip_intro == false)
    {
        if (injector::ReadMemory<BYTE>(0x796330, true) == 3)
        {
            intro = injector::ReadMemory<float>(injector::ReadMemory<DWORD>(0x78D65C) + 0x284);

            if (KeyPress(0x1C) || KeyPress(0xDF))
            {
                injector::WriteMemory(injector::ReadMemory<DWORD>(0x78D65C, true) + 0x284, -0.5f, true);
                intro_anim = true;
            }
        }

        if (injector::ReadMemory<BYTE>(0x796330, true))
        {
            intro = injector::ReadMemory<float>(injector::ReadMemory<DWORD>(0x78D65C) + 0x284);
        }

        if (intro >= 0.f)
        {
            if (intro_anim == true)
            {
                injector::WriteMemory(0x796330, 4, true);
            }
        }
    }
    else
    {
        injector::MakeJMP(0x54265E, 0x54272E, true);

        if (injector::ReadMemory<BYTE>(0x796330, true) == 3)
        {
            intro = injector::ReadMemory<float>(injector::ReadMemory<DWORD>(0x78D65C) + 0x284);

            if (intro_anim == false)
            {
                injector::WriteMemory(injector::ReadMemory<DWORD>(0x78D65C, true) + 0x284, -0.5f, true);
                intro_anim = true;
            }
        }

        if (injector::ReadMemory<BYTE>(0x796330, true))
        {
            intro = injector::ReadMemory<float>(injector::ReadMemory<DWORD>(0x78D65C) + 0x284);
        }

        if (intro >= 0.f)
        {
            if (intro_anim == true)
            {
                injector::WriteMemory(0x796330, 4, true);
            }
        }
    }
}

void HideUIInMenus()
{
    if (*(BYTE*)0x7CF704 == 1)
    {
        if (!CDRace())
        {
            if (KeyHold(0x1D))
            {
                if (KeyHold(0x2A))
                {
                    if (KeyPress(0x23))
                    {
                        ui_menus = !ui_menus;
                    }
                }
            }
        }
        else
        {
            if (ui_menus == true)
            {
                ui_menus = false;
            }
        }

        if (ui_menus == true)
        {
            injector::WriteMemory(0x6ED588, 0.f, true);
        }
        else
        {
            injector::WriteMemory(0x6ED588, 0.002083333442f, true);
        }
    }
}

void MasterServerIP()
{
    injector::WriteMemory<short>(0x5688B6, 0x1B2, true);
}

void HideTrackEditorHelp()
{
    injector::WriteMemory(0x591909, 0, true);
}

void ShowUserName()
{
    injector::WriteMemory<short>(0x5475EF, 0x1B2, true);
}

void BombRunHUD()
{
    injector::MakeJMP(0x5B266C, a_BombRunHUD, true);
}

void FixObjectiveTextNewLineAppend()
{
    injector::MakeNOP(0x646E1C, 5, true);
}

void MultiplayerLobbyAmbienceTextDrawHook()
{
    injector::MakeJMP(0x482930, a_CareerSpecsTextDraw, true);
}

void CareerBar()
{
    injector::MakeJMP(0x5387BD, a_CareerSpecsEntry, true);
    injector::MakeJMP(0x5387F3, a_CareerSpecsAfterPanels, true);

    injector::MakeNOP(0x53B5E4, 6, true);

    injector::MakeNOP(0x5387F1, 2, true);

    injector::MakeJMP(0x482930, a_CareerSpecsTextDraw, true);
    injector::MakeJMP(0x60F0A0, a_CareerSpecsQuadDraw, true);
    injector::MakeJMP(0x60F950, a_CareerSpecsImageDraw, true);
    injector::MakeJMP(0x60E520, a_CareerSpecsBarDraw, true);
}

void ColoredCarsOnRadar()
{
    injector::MakeNOP(0x5B75A1, 2, true);
    injector::MakeJMP(0x5B75A3, a_ColoredCarsOnRadar, true);
}

void FixSelTrackPreview()
{
    if (*(BYTE*)0x7CF704 == 1)
    {
        seltrack_anim = injector::ReadMemory<BYTE>(0x7A8AFE, true);

        if (seltrack_anim == 0)
        {
            if (*(DWORD*)0x7CF704 && *(DWORD*)0x7A8D68)
            {
                if (FixSelTrackPreview_init == false)
                {
                    injector::WriteMemory(injector::ReadMemory<DWORD>(0x7A8D64) + 0x184, 1.f, true);
                    injector::WriteMemory(injector::ReadMemory<DWORD>(0x7A8D68) + 0x184, 0.f, true);

                    FixSelTrackPreview_init = true;
                }
            }
        }
        else
        {
            FixSelTrackPreview_init = false;
        }
    }
}

void HideUnusedElemsTrkLoad()
{
    injector::MakeJMP(0x59624B, a_HideUnusedElemsTrkLoad, true);
}

void FixCrash_TrackEditorHiddenTileSelect()
{
    injector::WriteMemory(0x4DD25D, 0x86E9, true);
    injector::WriteMemory<BYTE>(0x4DD261, 0, true);
}

void DisableRpmtexDependency()
{
    injector::WriteMemory<int>(0x5A5E16, 0x024BE9, true);
    injector::WriteMemory<short>(0x5A5E19, 0, true);
    injector::WriteMemory<short>(0x5A5BF1, 0x73EB, true);
    injector::WriteMemory<short>(0x5A5F0B, 0x7DEB, true);
    injector::MakeNOP(0x5A6061, 5, true);
    injector::MakeNOP(0x5A5D3E, 5, true);
    injector::MakeNOP(0x5A606A, 5, true);
}

void TypoFix_WreckPerfectWin()
{
    injector::WriteMemory(0x486B92, 0x6B72CD, true);
}

const char* career_section = "CrashPatch.career";
const char* dlgreqclassa_key = "DIALOG_EVENTREQUIRESCLASSA";
const char* dlgreqclassb_key = "DIALOG_EVENTREQUIRESCLASSB";
const char* dlgreqclassc_key = "DIALOG_EVENTREQUIRESCLASSC";
const char* dlgreqclassd_key = "DIALOG_EVENTREQUIRESCLASSD";
const char* dlgreqclasse_key = "DIALOG_EVENTREQUIRESCLASSE";

void __declspec(naked) a_EventParticipationCond()
{
    __asm
    {
        mov eax, ds: [0x7EA2CC]
        mov esi, ds: [0x78E7BC]
        mov dl, ds: [0x78E778]
        mov eax, ds: [eax+0xC]
        call sub_68D7E0 // eax - current career event

        cmp byte ptr [eax + 0x20], 0    // event participation condition
        jne eventcond
        jmp skip

    eventcond:
        cmp byte ptr [eax + 0x20], 1    // requiresclass
        je eventcond_requiresclass
        jmp skip

    eventcond_requiresclass:
        lea ecx, [eax + 0x24]

        mov edx, 0x702B7A   // a
        mov eax, ecx
        call sub_696058
        test eax, eax
        jne dlg_requiresclass_a

        mov edx, 0x702B7C   // b
        mov eax, ecx
        call sub_696058
        test eax, eax
        jne dlg_requiresclass_b

        mov edx, 0x702B7E   // c
        mov eax, ecx
        call sub_696058
        test eax, eax
        jne dlg_requiresclass_c

        mov edx, 0x702B80   // d
        mov eax, ecx
        call sub_696058
        test eax, eax
        jne dlg_requiresclass_d

        mov edx, 0x702B82   // e
        mov eax, ecx
        call sub_696058
        test eax, eax
        jne dlg_requiresclass_e

        jmp skip

    dlg_requiresclass_a:
        mov eax, ds: [0x7DE710]
        mov eax, ds: [eax + 0x8]
        cmp byte ptr [eax + 0x4908], 0x8
        je skip
        jmp dlg_requiresclass_a_fin

    dlg_requiresclass_a_fin:
        push 00
        mov ebx,0x6D6E5C
        mov edx,0x6D6E5F
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x64]
        call sub_69586C
        mov ebx, dlgreqclassa_key
        mov edx, career_section
        mov ecx,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x54]
        call sub_69586C
        mov ebx,0x6D6E90
        mov edx, 0x6D6E96
        mov esi,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x44]
        call sub_69586C
        mov edi,ds: [0x78D65C]
        mov ebx,esi
        mov edx,eax
        mov eax,edi
        call sub_4A4A70
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x50]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x60]
        xor edx,edx
        call sub_6959C9

        jmp end

    dlg_requiresclass_b:
        mov eax, ds: [0x7DE710]
        mov eax, ds: [eax + 0x8]
        cmp byte ptr [eax + 0x4908], 0x6
        je skip
        jmp dlg_requiresclass_b_fin

    dlg_requiresclass_b_fin:
        push 00
        mov ebx,0x6D6E5C
        mov edx,0x6D6E5F
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x64]
        call sub_69586C
        mov ebx, dlgreqclassb_key
        mov edx, career_section
        mov ecx,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x54]
        call sub_69586C
        mov ebx,0x6D6E90
        mov edx, 0x6D6E96
        mov esi,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x44]
        call sub_69586C
        mov edi,ds: [0x78D65C]
        mov ebx,esi
        mov edx,eax
        mov eax,edi
        call sub_4A4A70
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x50]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x60]
        xor edx,edx
        call sub_6959C9

        jmp end
            
    dlg_requiresclass_c:
        mov eax, ds: [0x7DE710]
        mov eax, ds: [eax + 0x8]
        cmp byte ptr [eax + 0x4908], 0x4
        je skip
        jmp dlg_requiresclass_c_fin

    dlg_requiresclass_c_fin:
        push 00
        mov ebx,0x6D6E5C
        mov edx,0x6D6E5F
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x64]
        call sub_69586C
        mov ebx, dlgreqclassc_key
        mov edx, career_section
        mov ecx,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x54]
        call sub_69586C
        mov ebx,0x6D6E90
        mov edx, 0x6D6E96
        mov esi,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x44]
        call sub_69586C
        mov edi,ds: [0x78D65C]
        mov ebx,esi
        mov edx,eax
        mov eax,edi
        call sub_4A4A70
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x50]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x60]
        xor edx,edx
        call sub_6959C9

        jmp end
            
    dlg_requiresclass_d:
        mov eax, ds: [0x7DE710]
        mov eax, ds: [eax + 0x8]
        cmp byte ptr [eax + 0x4908], 0x2
        je skip
        jmp dlg_requiresclass_d_fin

    dlg_requiresclass_d_fin:
        push 00
        mov ebx,0x6D6E5C
        mov edx,0x6D6E5F
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x64]
        call sub_69586C
        mov ebx, dlgreqclassd_key
        mov edx, career_section
        mov ecx,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x54]
        call sub_69586C
        mov ebx,0x6D6E90
        mov edx, 0x6D6E96
        mov esi,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x44]
        call sub_69586C
        mov edi,ds: [0x78D65C]
        mov ebx,esi
        mov edx,eax
        mov eax,edi
        call sub_4A4A70
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x50]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x60]
        xor edx,edx
        call sub_6959C9

        jmp end

    dlg_requiresclass_e:
        mov eax, ds: [0x7DE710]
        mov eax, ds: [eax + 0x8]
        cmp byte ptr [eax + 0x4908], 0x0
        je skip
        jmp dlg_requiresclass_e_fin

    dlg_requiresclass_e_fin:
        push 00
        mov ebx,0x6D6E5C
        mov edx,0x6D6E5F
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x64]
        call sub_69586C
        mov ebx, dlgreqclasse_key
        mov edx, career_section
        mov ecx,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x54]
        call sub_69586C
        mov ebx,0x6D6E90
        mov edx, 0x6D6E96
        mov esi,eax
        mov eax,ds: [0x7E3110]
        call sub_66F410
        mov ebx,-1
        mov edx,eax
        lea eax,[esp+0x44]
        call sub_69586C
        mov edi,ds: [0x78D65C]
        mov ebx,esi
        mov edx,eax
        mov eax,edi
        call sub_4A4A70
        lea eax,[esp+0x40]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x50]
        xor edx,edx
        call sub_6959C9
        lea eax,[esp+0x60]
        xor edx,edx
        call sub_6959C9

        jmp end

    end:
        push 0x5154D6
        retn

    skip:
        mov ebx, -1
        push 0x514FF0
        retn

    sub_68D7E0:
        push 0x68D7E0
        retn

    sub_696058:
        push 0x696058
        retn

    sub_66F410:
        push 0x66F410
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_4A4A70:
        push 0x4A4A70
        retn

    sub_6959C9:
        push 0x6959C9
        retn
    }
}

void EventParticipationCond()
{
    injector::MakeJMP(0x514FEB, a_EventParticipationCond, true);
}

void InputBoxCursorFix()
{
    injector::WriteMemory<int>(0x5F5502, 0x87E9, true);
    injector::WriteMemory<BYTE>(0x5F5506, 0, true);
}

void SmoothedLoadingBar()
{
    injector::WriteMemory<int>(0x542EF4, 1, true);
}

void __declspec(naked) a_CareerProgressPercentFix()
{
    __asm
    {
        mov edx, [esp + 0x22C]

        cmp edx, 100
        jb loc_5121B7

        mov edx, 100

        jmp loc_5121B7

    loc_5121B7:
        push 0x5121B7
        retn
    }
}

void CareerProgressPercentFix()
{
    injector::MakeJMP(0x5121B0, a_CareerProgressPercentFix, true);
    injector::WriteMemory<BYTE>(0x512208, 0x72, true);
}

static void __cdecl TrackEditorCheckpointResetStartRowAfterClear(DWORD callSite)
{
    DWORD holder = 0;
    DWORD object = 0;
    BYTE before = 0;
    BYTE after = 0;
    DWORD fault = 0;

    holder = *reinterpret_cast<volatile DWORD*>(0x0078D68C);
    if (holder)
    {
        object = *reinterpret_cast<volatile DWORD*>(holder);
        if (object)
        {
            volatile BYTE* startCheckpointFlag =
                reinterpret_cast<volatile BYTE*>(static_cast<ULONG_PTR>(object) + 0x141);
            before = *startCheckpointFlag;

            __asm
            {
                mov eax, object
                xor edx, edx
                mov ecx, 0x4F55F0
                call ecx
            }

            after = *startCheckpointFlag;
        }
    }
}

static void __cdecl TrackEditorCheckpointResetAddOrdinalOnClear(DWORD callSite)
{
    DWORD listWidget = 0;
    WORD before = 0xFFFF;
    WORD after = 0xFFFF;
    DWORD fault = 0;

    listWidget = *reinterpret_cast<volatile DWORD*>(0x0078D68C);
    if (listWidget)
    {
        volatile WORD* ordinal = reinterpret_cast<volatile WORD*>(
            static_cast<ULONG_PTR>(listWidget) + 0xAA);
        before = *ordinal;
        *ordinal = 0xFFFF;
        after = *ordinal;
    }
}

static void __cdecl TrackEditorCheckpointRebuildListAfterClear(DWORD callSite)
{
    DWORD listWidget = 0;
    DWORD checkpointInfo = 0;
    BYTE startFlagBefore = 0xFF;
    BYTE startFlagAfter = 0xFF;
    BYTE dirtyBefore = 0xFF;
    BYTE dirtyAfter = 0xFF;
    DWORD fault = 0;
    DWORD builderCalled = 0;
    DWORD dataRefreshCalled = 0;

    listWidget = *reinterpret_cast<volatile DWORD*>(0x0078D68C);
    if (listWidget)
    {
        checkpointInfo = *reinterpret_cast<volatile DWORD*>(
            static_cast<ULONG_PTR>(listWidget));
        if (checkpointInfo)
        {
            startFlagBefore = *reinterpret_cast<volatile BYTE*>(
                static_cast<ULONG_PTR>(checkpointInfo) + 0x141);
            dirtyBefore = *reinterpret_cast<volatile BYTE*>(
                static_cast<ULONG_PTR>(listWidget) + 0x48);
        }
    }

    __asm
    {
        mov eax, listWidget
        mov edx, 2
        mov ecx, 0x4E5000
        call ecx
        mov builderCalled, 1

        mov eax, listWidget
        mov eax, dword ptr[eax]
        test eax, eax
        jz trackeditor_v20_skip_data_refresh
        mov ecx, 0x4EBCC0
        call ecx
        mov dataRefreshCalled, 1

        mov eax, listWidget
        mov byte ptr[eax + 0x48], 1

        trackeditor_v20_skip_data_refresh:
    }

    if (checkpointInfo)
        startFlagAfter = *reinterpret_cast<volatile BYTE*>(
            static_cast<ULONG_PTR>(checkpointInfo) + 0x141);
    if (listWidget)
        dirtyAfter = *reinterpret_cast<volatile BYTE*>(
            static_cast<ULONG_PTR>(listWidget) + 0x48);
}

void __declspec(naked) a_TrackEditorCheckpointIndexFix()
{
    __asm
    {
        mov ecx, 0x58D8E0
        call ecx

        pushfd
        pushad
        push 0x58CDEB
        call TrackEditorCheckpointResetStartRowAfterClear
        add esp, 4

        push 0x58CDEB
        call TrackEditorCheckpointResetAddOrdinalOnClear
        add esp, 4

        push 0x58CDEB
        call TrackEditorCheckpointRebuildListAfterClear
        add esp, 4
        popad
        popfd

        push 0x58CDF0
        ret
    }
}

void TrackEditorCheckpointIndexFix()
{
    injector::MakeJMP(0x58CDEB, a_TrackEditorCheckpointIndexFix, true);
}
