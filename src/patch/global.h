/* Global patches */

int layout;

float view_range = 10000000.f;

char* save_content = static_cast<char*>(malloc(4194304));   // 4 MB

bool SaveContentUnlimit_init;

DWORD sound_slots = 512;

std::string ambsound;

int is_ambsound_playing = 0;
int is_ambsound_looped = 0;

int p_ambsound;

void __declspec(naked) a_EnvSoundHandler()
{
    __asm
    {
        mov dl, [eax + 0x734]
        cmp dl, 0
        jne loop_zero
        mov byte ptr[is_ambsound_looped], 1
        jmp loc_5B5589

    loop_zero:
        mov byte ptr[is_ambsound_looped], 0
        jmp loc_5B5589

    loc_5B5589:
        push 0x5B5589
        retn
    }
}

void __declspec(naked) a_EnvSound()
{
    __asm
    {
        call sub_603DE0

        mov ebx, -1
        mov edx, ds: ambsound
        mov eax, esp
        call sub_69586C
        mov ecx, ds : 0x7DF0AC
        mov edx, eax
        mov eax, ecx
        call sub_6560D0
        mov eax, esp
        xor edx, edx
        call sub_6959C9

        cmp byte ptr [is_ambsound_looped], 1
        jne stop_sound

    main_sound:
        cmp byte ptr [is_ambsound_playing], 1
        je skip_sound

        push 0
        mov ecx, -1
        mov ebx, ds: ambsound
        push 1
        mov eax, ds: 0x7DF0AC
        xor edx, edx
        call sub_657BC0

        mov byte ptr [is_ambsound_playing], 1

    skip_sound:
        jmp loc_5A3F7A

    stop_sound:
        mov byte ptr[is_ambsound_playing], 0
        jmp loc_5A3F7A

    sub_657BC0:
        push 0x657BC0
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_6560D0:
        push 0x6560D0
        retn

    sub_6959C9:
        push 0x6959C9
        retn

    sub_603DE0:
        push 0x603DE0
        retn

    loc_5A3F7A:
        push 0x5A3F7A
        retn
    }
}

void __declspec(naked) a_GetEnvSound()
{
    __asm
    {
        xor ebx, ebx

        mov eax, [eax + 0x300]
        mov p_ambsound, eax

        lea eax, [esp + 0x54]
        jmp loc_43147C

    loc_43147C:
        push 0x43147C
        retn
    }
}

void __declspec(naked) a_EnvSoundResetInMPVote()
{
    __asm
    {
        mov byte ptr [is_ambsound_playing], 0
        lea eax, [esp + 0x4]
        call sub_69598E

        jmp loc_6474F3

    loc_6474F3:
        push 0x6474F3
        retn

    sub_69598E:
        push 0x69598E
        retn
    }
}

void __declspec(naked) a_SkipEventLoading()
{
    __asm
    {
        jmp loc_5454B6

    loc_5454B6:
        push 0x5454B6
        retn
    }
}

void __declspec(naked) a_VignetteDuringGameplay()
{
    __asm
    {
        push 0xFFFFFF
        push 1
        push 0x3F800000
        mov eax, ds: [0x7CF700]
        push 0x43F10000
        call sub_5EA350
        fld1
        sub esp, 4
        fadd dword ptr[eax + 0x1C]
        mov ebx, 1
        fstp dword ptr[esp]
        mov edx, 0x6E3301   // gfx/camera.tga
        push 0x0C0000000
        mov eax, ds: [0x7CF700]
        push 0x0C0000000
        call sub_60F0A0

        mov eax, [esp + 0x110]

        jmp loc_5A4528

    sub_5A9880:
        push 0x5A9880
        retn

    sub_5EA350:
        push 0x5EA350
        retn

    sub_60F0A0:
        push 0x60F0A0
        retn

    loc_5A4528:
        push 0x5A4528
        retn
    }
}

void ChangeKeyboardLayout()
{
    if (CDControl())
    {
        layout = LOWORD(GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL)));
        injector::WriteMemory<short>(CDControl() + 0x10, layout, true);
        injector::WriteMemory<short>(CDControl() + 0x12, layout, true);
    }
}

void NoPauseOnWindowNotFocused()
{
    injector::WriteMemory<short>(0x5F6465, 0x1B2, true);
}

void ExtendedViewRange()
{
    injector::WriteMemory(0x53F4B5, view_range, true);
    injector::WriteMemory(0x549E08, view_range, true);
    injector::WriteMemory(0x6D00B8, view_range, true);
    injector::WriteMemory(0x632E1D, view_range, true);
}

void CarCulling()
{
    injector::MakeJMP(0x462FB7, 0x4632E2, true);
    injector::MakeNOP(0x462FBC, 1, true);
}

void LODImprovements()
{
    //injector::WriteMemory<double>(0x6F23D6, 0, true);
    injector::WriteMemory<double>(0x6F23DE, -100, true);
    injector::MakeNOP(0x5E05EF, 2, true);
    injector::WriteMemory<double>(0x6EA530, 100, true);
}

void SaveContentUnlimit()
{
    injector::WriteMemory(0x6607C2, save_content, true);
    injector::WriteMemory(0x660826, save_content, true);
    injector::WriteMemory(0x660981, save_content, true);
    injector::WriteMemory(0x6609F5, save_content, true);
    injector::WriteMemory(0x660A20, save_content, true);
    injector::WriteMemory(0x660AA1, save_content, true);
    injector::WriteMemory(0x660B11, save_content, true);
    injector::WriteMemory(0x660B2F, save_content, true);
    injector::WriteMemory(0x660BB3, save_content, true);
    injector::WriteMemory(0x660BC9, save_content, true);
    injector::WriteMemory(0x660C6F, save_content, true);
    injector::WriteMemory(0x660D70, save_content, true);
    injector::WriteMemory(0x660E5C, save_content, true);
    injector::WriteMemory(0x660F27, save_content, true);
    injector::WriteMemory(0x660F62, save_content, true);
    injector::WriteMemory(0x660FF5, save_content, true);
    injector::WriteMemory(0x661022, save_content, true);
    injector::WriteMemory(0x6610AB, save_content, true);
    injector::WriteMemory(0x6610D1, save_content, true);
    injector::WriteMemory(0x661140, save_content, true);
    injector::WriteMemory(0x661161, save_content, true);
    injector::WriteMemory(0x661173, save_content, true);
    injector::WriteMemory(0x661191, save_content, true);
    injector::WriteMemory(0x661211, save_content, true);
    injector::WriteMemory(0x661291, save_content, true);
    injector::WriteMemory(0x661311, save_content, true);
    injector::WriteMemory(0x66188C, save_content, true);
    injector::WriteMemory(0x661962, save_content, true);
    injector::WriteMemory(0x661BFF, save_content, true);
    injector::WriteMemory(0x661C1D, save_content, true);
    injector::WriteMemory(0x661C37, save_content, true);

    injector::WriteMemory(0x66109C, save_content + 3, true);
    injector::WriteMemory(0x6617CB, save_content + 3, true);

    injector::WriteMemory(0x660BD4, save_content + 4, true);
    injector::WriteMemory(0x660C32, save_content + 4, true);
    injector::WriteMemory(0x66100D, save_content + 4, true);
    injector::WriteMemory(0x66102A, save_content + 4, true);
    injector::WriteMemory(0x661132, save_content + 4, true);
    injector::WriteMemory(0x661138, save_content + 4, true);
    injector::WriteMemory(0x6616A4, save_content + 4, true);
    injector::WriteMemory(0x661703, save_content + 4, true);
    injector::WriteMemory(0x661741, save_content + 4, true);
    injector::WriteMemory(0x661756, save_content + 4, true);
    injector::WriteMemory(0x6617DA, save_content + 4, true);
    injector::WriteMemory(0x66180E, save_content + 4, true);
    injector::WriteMemory(0x661815, save_content + 4, true);

    injector::WriteMemory(0x661146, save_content + 5, true);
    injector::WriteMemory(0x66181B, save_content + 5, true);
}

void EnvSound()
{
    ambsound.reserve(8192);

    injector::MakeJMP(0x5B5583, a_EnvSoundHandler, true);
    injector::MakeJMP(0x431476, a_GetEnvSound, true);
    injector::MakeJMP(0x6474EA, a_EnvSoundResetInMPVote, true);

    ambsound = GetString((void*)p_ambsound).data();
    std::transform(ambsound.begin(), ambsound.end(), ambsound.begin(), ::tolower);
    if (ambsound == "none")
    {
        injector::WriteMemory(0x5A3F75, 0x05FE66E8, true);
        injector::WriteMemory<BYTE>(0x5A3F79, 0, true);
    }
    else
    {
        injector::MakeJMP(0x5A3F75, a_EnvSound, true);
    }
}

void __declspec(naked) a_SoundSlots_FindFreeVoice()
{
    __asm
    {
        push ebx
        push ecx
        mov ecx, eax
        mov edx, ecx
        xor eax, eax

    SoundSlots_FindFreeVoiceLoop:
        cmp byte ptr [edx + 0x4CA], 0
        je SoundSlots_FindFreeVoiceDone
        inc eax
        add edx, 0x40
        cmp ah, 2
        jl SoundSlots_FindFreeVoiceLoop
        mov eax, -1

    SoundSlots_FindFreeVoiceDone:
        pop ecx
        pop ebx
        ret
    }
}

void __declspec(naked) a_SoundSlots_NoFreeSlot658B()
{
    __asm
    {
        mov edx, -1
        push 0x658BF4
        ret
    }
}

void __declspec(naked) a_SoundSlots_NoFreeSlot658E()
{
    __asm
    {
        mov edx, -1
        push 0x658E1A
        ret
    }
}

void __declspec(naked) a_SoundSlots_FindFreePlaybackSlot()
{
    __asm
    {
        mov edx, edi
        xor eax, eax

    SoundSlots_PlaybackFindLoop:
        cmp byte ptr [edx + 0x4CA], 0
        je SoundSlots_PlaybackSlotFound
        inc eax
        add edx, 0x40
        cmp ah, 2
        jl SoundSlots_PlaybackFindLoop

        mov eax, -1
        mov dword ptr [esp + 0x144], eax
        push 0x6597CF
        ret

    SoundSlots_PlaybackSlotFound:
        mov dword ptr [esp + 0x144], eax
        mov edx, eax
        shl eax, 6
        cmp byte ptr [edi + eax + 0x4CA], 1
        je SoundSlots_PlaybackSlotAlreadyActive
        push 0x6593A4
        ret

    SoundSlots_PlaybackSlotAlreadyActive:
        push 0x6597E0
        ret
    }
}

void __declspec(naked) a_SoundSlots_StopVoiceBegin()
{
    __asm
    {
        mov dword ptr [esp + 0x40], edx
        mov eax, edx
        cmp eax, 0x200
        jae SoundSlots_StopVoiceInvalid
        shl eax, 6
        cmp byte ptr [edi + eax + 0x4CA], 1
        je SoundSlots_StopVoiceActive
        push 0x659E4F
        ret

    SoundSlots_StopVoiceActive:
        push 0x659E99
        ret

    SoundSlots_StopVoiceInvalid:
        push 0x659EDD
        ret
    }
}

void __declspec(naked) a_SoundSlots_StopVoiceRetry()
{
    __asm
    {
        mov eax, dword ptr [esp + 0x40]
        cmp eax, 0x200
        jae SoundSlots_StopVoiceRetryInvalid
        shl eax, 6
        push 0x659E45
        ret

    SoundSlots_StopVoiceRetryInvalid:
        add esp, 0x50
        pop edi
        pop esi
        pop ecx
        pop ebx
        ret
    }
}

void __declspec(naked) a_SoundSlots_StopVoiceActive()
{
    __asm
    {
        mov eax, dword ptr [esp + 0x40]
        shl eax, 6
        push 0x659E9F
        ret
    }
}

void __declspec(naked) a_SoundSlots_FindActiveVoiceBySound()
{
    __asm
    {
        push ecx
        mov ecx, edx
        xor edx, edx

    SoundSlots_FindActiveBySoundLoop:
        cmp byte ptr [eax + 0x4CA], 1
        jne SoundSlots_FindActiveBySoundNext
        cmp ecx, dword ptr [eax + 0x4CC]
        je SoundSlots_FindActiveBySoundFound

    SoundSlots_FindActiveBySoundNext:
        inc edx
        add eax, 0x40
        cmp dh, 2
        jl SoundSlots_FindActiveBySoundLoop
        mov eax, -1
        pop ecx
        ret

    SoundSlots_FindActiveBySoundFound:
        mov eax, edx
        pop ecx
        ret
    }
}

void SoundSlotsFix()
{
    const DWORD slotArrayBytes = sound_slots * 0x40;
    const DWORD soundManagerSize = 0x4C8 + slotArrayBytes;

    injector::WriteMemory<DWORD>(0x499F92, soundManagerSize, true);
    injector::WriteMemory<DWORD>(0x49ACC3, soundManagerSize, true);

    injector::WriteMemory<DWORD>(0x654814, sound_slots, true);
    injector::WriteMemory<DWORD>(0x6548F7, slotArrayBytes, true);
    injector::WriteMemory<DWORD>(0x65759A, slotArrayBytes, true);
    injector::WriteMemory<DWORD>(0x659101, slotArrayBytes, true);
    injector::WriteMemory<DWORD>(0x659265, slotArrayBytes, true);
    injector::WriteMemory<DWORD>(0x6593CB, slotArrayBytes, true);

    const BYTE loadEaxB4[] = { 0x8B, 0x84, 0x24, 0xB4, 0x00, 0x00, 0x00 };
    const BYTE loadEbxB4[] = { 0x8B, 0x9C, 0x24, 0xB4, 0x00, 0x00, 0x00 };
    const BYTE loadEdxB4[] = { 0x8B, 0x94, 0x24, 0xB4, 0x00, 0x00, 0x00 };
    const BYTE cmpAh2[] = { 0x80, 0xFC, 0x02 };
    const BYTE cmpCh2[] = { 0x80, 0xFD, 0x02 };
    const BYTE cmpDh2[] = { 0x80, 0xFE, 0x02 };
    const BYTE nop3[] = { 0x90, 0x90, 0x90 };
    const BYTE nop1[] = { 0x90 };

    WriteBytes(0x657734, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x65773B, nop3, sizeof(nop3));
    WriteBytes(0x657746, cmpAh2, sizeof(cmpAh2));

    WriteBytes(0x65774F, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x657756, nop3, sizeof(nop3));
    WriteBytes(0x65776A, loadEbxB4, sizeof(loadEbxB4));
    WriteBytes(0x657771, nop3, sizeof(nop3));
    WriteBytes(0x6577B0, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x6577B7, nop3, sizeof(nop3));
    WriteBytes(0x6577D2, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x6577D9, nop3, sizeof(nop3));
    WriteBytes(0x6577F0, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x6577F7, nop3, sizeof(nop3));
    WriteBytes(0x657863, loadEaxB4, sizeof(loadEaxB4));
    WriteBytes(0x65786A, nop3, sizeof(nop3));
    WriteBytes(0x6578CD, cmpCh2, sizeof(cmpCh2));
    WriteBytes(0x657AA0, loadEdxB4, sizeof(loadEdxB4));
    WriteBytes(0x657AAE, nop3, sizeof(nop3));

    const BYTE storeEdx48[] = { 0x89, 0x54, 0x24, 0x48 };
    const BYTE storeEdx68[] = { 0x89, 0x54, 0x24, 0x68 };
    const BYTE loadEax48[] = { 0x8B, 0x44, 0x24, 0x48 };
    const BYTE loadEcx48[] = { 0x8B, 0x4C, 0x24, 0x48 };
    const BYTE loadEbx68[] = { 0x8B, 0x5C, 0x24, 0x68 };
    const BYTE loadEax68[] = { 0x8B, 0x44, 0x24, 0x68 };
    const BYTE movEaxEdxNop[] = { 0x89, 0xD0, 0x90 };
    const BYTE cmpEdxMinusOne[] = { 0x83, 0xFA, 0xFF };

    WriteBytes(0x658BF4, storeEdx48, sizeof(storeEdx48));
    WriteBytes(0x658BF8, cmpEdxMinusOne, sizeof(cmpEdxMinusOne));
    WriteBytes(0x658C01, movEaxEdxNop, sizeof(movEaxEdxNop));
    WriteBytes(0x658C15, loadEax48, sizeof(loadEax48));
    WriteBytes(0x658C19, nop3, sizeof(nop3));
    WriteBytes(0x658C2F, loadEax48, sizeof(loadEax48));
    WriteBytes(0x658C33, nop3, sizeof(nop3));
    WriteBytes(0x658C58, loadEcx48, sizeof(loadEcx48));
    WriteBytes(0x658C5C, nop3, sizeof(nop3));
    WriteBytes(0x658CBE, loadEax48, sizeof(loadEax48));
    WriteBytes(0x658CC2, nop3, sizeof(nop3));
    WriteBytes(0x658CDB, cmpDh2, sizeof(cmpDh2));
    injector::MakeJMP(0x658CE4, a_SoundSlots_NoFreeSlot658B, true);
    injector::MakeNOP(0x658CE9, 2, true);

    WriteBytes(0x658E1A, storeEdx68, sizeof(storeEdx68));
    WriteBytes(0x658E1E, cmpEdxMinusOne, sizeof(cmpEdxMinusOne));
    WriteBytes(0x658E27, movEaxEdxNop, sizeof(movEaxEdxNop));
    WriteBytes(0x658E3B, loadEax68, sizeof(loadEax68));
    WriteBytes(0x658E3F, nop3, sizeof(nop3));
    WriteBytes(0x658E62, loadEbx68, sizeof(loadEbx68));
    WriteBytes(0x658E6B, nop3, sizeof(nop3));
    WriteBytes(0x658F66, loadEax68, sizeof(loadEax68));
    WriteBytes(0x658F6A, nop3, sizeof(nop3));
    WriteBytes(0x658F85, loadEax68, sizeof(loadEax68));
    WriteBytes(0x658F89, nop3, sizeof(nop3));
    WriteBytes(0x659000, loadEax68, sizeof(loadEax68));
    WriteBytes(0x659004, nop3, sizeof(nop3));
    WriteBytes(0x65901F, cmpDh2, sizeof(cmpDh2));
    injector::MakeJMP(0x659028, a_SoundSlots_NoFreeSlot658E, true);
    injector::MakeNOP(0x65902D, 2, true);

    injector::MakeJMP(0x659361, a_SoundSlots_FindFreePlaybackSlot, true);
    injector::MakeNOP(0x659366, 0x36, true);

    const BYTE loadEax144[] = { 0x8B, 0x84, 0x24, 0x44, 0x01, 0x00, 0x00 };
    const BYTE loadEbx144[] = { 0x8B, 0x9C, 0x24, 0x44, 0x01, 0x00, 0x00 };
    const BYTE loadEdx144[] = { 0x8B, 0x94, 0x24, 0x44, 0x01, 0x00, 0x00 };
    const BYTE loadEsi144[] = { 0x8B, 0xB4, 0x24, 0x44, 0x01, 0x00, 0x00 };

    WriteBytes(0x659425, loadEax144, sizeof(loadEax144));
    WriteBytes(0x65942C, nop3, sizeof(nop3));
    WriteBytes(0x65976C, loadEsi144, sizeof(loadEsi144));
    WriteBytes(0x659773, nop3, sizeof(nop3));
    WriteBytes(0x65993F, loadEax144, sizeof(loadEax144));
    WriteBytes(0x659946, nop3, sizeof(nop3));
    WriteBytes(0x6599EF, loadEbx144, sizeof(loadEbx144));
    WriteBytes(0x6599F6, nop3, sizeof(nop3));
    WriteBytes(0x659A8A, loadEax144, sizeof(loadEax144));
    WriteBytes(0x659A91, nop3, sizeof(nop3));
    WriteBytes(0x659AF4, loadEdx144, sizeof(loadEdx144));
    WriteBytes(0x659B01, nop3, sizeof(nop3));
    WriteBytes(0x659B3C, loadEax144, sizeof(loadEax144));
    WriteBytes(0x659B45, nop3, sizeof(nop3));
    WriteBytes(0x659BE7, loadEax144, sizeof(loadEax144));

    const BYTE storeEdx44[] = { 0x89, 0x54, 0x24, 0x44 };
    const BYTE loadEax44[] = { 0x8B, 0x44, 0x24, 0x44 };
    const BYTE loadEbx44[] = { 0x8B, 0x5C, 0x24, 0x44 };

    WriteBytes(0x659C09, storeEdx44, sizeof(storeEdx44));
    WriteBytes(0x659C0D, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659C11, nop3, sizeof(nop3));
    WriteBytes(0x659C1C, cmpAh2, sizeof(cmpAh2));
    WriteBytes(0x659C25, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659C29, nop3, sizeof(nop3));
    WriteBytes(0x659C3D, loadEbx44, sizeof(loadEbx44));
    WriteBytes(0x659C41, nop3, sizeof(nop3));
    WriteBytes(0x659C80, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659C84, nop3, sizeof(nop3));
    WriteBytes(0x659C9F, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659CA3, nop3, sizeof(nop3));
    WriteBytes(0x659CBA, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659CBE, nop3, sizeof(nop3));
    WriteBytes(0x659D1E, loadEax44, sizeof(loadEax44));
    WriteBytes(0x659D22, nop3, sizeof(nop3));

    const BYTE frameSize50[] = { 0x50 };
    WriteBytes(0x659E26, frameSize50, sizeof(frameSize50));
    WriteBytes(0x659ED7, frameSize50, sizeof(frameSize50));
    WriteBytes(0x659F3A, frameSize50, sizeof(frameSize50));

    injector::MakeJMP(0x659E29, a_SoundSlots_StopVoiceBegin, true);
    injector::MakeNOP(0x659E2E, 0x17, true);
    injector::MakeJMP(0x659E3F, a_SoundSlots_StopVoiceRetry, true);
    injector::MakeNOP(0x659E44, 1, true);
    injector::MakeJMP(0x659E99, a_SoundSlots_StopVoiceActive, true);
    injector::MakeNOP(0x659E9E, 1, true);

    WriteBytes(0x659F5E, cmpEdxMinusOne, sizeof(cmpEdxMinusOne));
    WriteBytes(0x659F6A, cmpDh2, sizeof(cmpDh2));
    WriteBytes(0x659F72, nop3, sizeof(nop3));
    WriteBytes(0x659F97, cmpCh2, sizeof(cmpCh2));
    const BYTE movEdxEcxNop[] = { 0x89, 0xCA, 0x90 };
    WriteBytes(0x659FA1, movEdxEcxNop, sizeof(movEdxEcxNop));
    WriteBytes(0x659FAF, cmpCh2, sizeof(cmpCh2));
    WriteBytes(0x659FEE, movEdxEcxNop, sizeof(movEdxEcxNop));
    WriteBytes(0x659FFC, cmpCh2, sizeof(cmpCh2));
    WriteBytes(0x65B942, cmpDh2, sizeof(cmpDh2));

    injector::MakeJMP(0x659210, a_SoundSlots_FindFreeVoice, true);
    injector::MakeNOP(0x659215, 0x27, true);
    injector::MakeJMP(0x65B960, a_SoundSlots_FindActiveVoiceBySound, true);
    injector::MakeNOP(0x65B965, 0x22, true);
}

void NewRandomSeed()
{
    if (!CDNetwork())
    {
        unsigned int rd_seed = rd();

        auto time_seed = static_cast<unsigned int>(
            std::chrono::system_clock::now().time_since_epoch().count());

        std::seed_seq seed_seq{ rd_seed, time_seed };
        std::mt19937 generator(seed_seq);
        std::uniform_int_distribution<int> dist;

        injector::WriteMemory(/*0x695BD8*/ 0x695BDE, dist(generator), true);
    }
    else
    {
        injector::WriteMemory(0x695BDE, 0x3039, true);
    }
}

std::string crshpath;

void GetCrashdayDirectory()
{
    char buffer[MAX_PATH];
    DWORD result = GetModuleFileName(NULL, buffer, MAX_PATH);
    std::string::size_type pos = std::string(buffer).find_last_of("\\/");
    crshpath = "Path=" + std::string(buffer).substr(0, pos);
}

void __declspec(naked) a_CrshPath()
{
    __asm
    {
        call GetCrashdayDirectory

        mov eax, dword ptr ds: [crshpath]

        jmp end

    end:
        push 0x67214B
        retn
            
    }
}

void CrshPath()
{
    injector::WriteMemory(0x6FF90E, '\0', true);
    injector::MakeJMP(0x672141, a_CrshPath, true);
    injector::MakeNOP(0x672119, 7, true);
    injector::MakeNOP(0x67221F, 5, true);
    injector::MakeNOP(0x672146, 5, true);
    injector::MakeJMP(0x672234, 0x672303, true);
    injector::MakeJMP(0x6723C3, 0x6720EB, true);
}

void VignetteDuringGameplay()
{
    injector::MakeJMP(0x5A4521, a_VignetteDuringGameplay, true);

    /*injector::WriteMemory(0x5A3F81, 0xAEE9, true);
    injector::WriteMemory<short>(0x5A3F85, 0x9000, true);

    injector::WriteMemory(0x5A4078, 0xFFFF0AE9, true);
    injector::WriteMemory<BYTE>(0x5A407C, 0xFF, true);*/
}

void FixLaunchParameters()
{
    injector::WriteMemory(0x6955EC, 0x7E30F9, true);
    injector::MakeNOP(0x695612, 6, true);
}

void SkipEventLoading()
{
    injector::MakeJMP(0x54586F, a_SkipEventLoading, true);
}

void DynamicSkyBox()
{
    if (CDRace())
    {
        Matrix4x4 skybox = rotationToMatrix4x4(0.f, -0.005f * (float)GetRaceTimer(), 0.f);
        WriteMemoryMatrix4x4(CDRender() + 0xFC4, skybox, true);
    }
}

void ExtendAISetupsLimit()
{
    int ai_setup_limit = 65536; // 256 - old value

    injector::WriteMemory(0x5D5C4E, ai_setup_limit, true);
    injector::WriteMemory(0x5D5C6E, ai_setup_limit, true);

    injector::WriteMemory(0x5D5C44, (ai_setup_limit * 16) + 4, true);
    injector::WriteMemory(0x5D5C69, (ai_setup_limit * 16) + 4, true);
}

void ExtendTexturesLimit()
{
    injector::WriteMemory<BYTE>(0x5E583E, 0xEB, true);
    //injector::MakeNOP(0x5E582D, 2, true);   
}

void FixMenuAmb()
{
    injector::WriteMemory<BYTE>(0x50E492, 0x9E, true);
    injector::WriteMemory<BYTE>(0x50E497, 0xA2, true);
    injector::WriteMemory<BYTE>(0x50E49C, 0xA6, true);
}

const char* garage_amb = "garage.amb.special";

void __declspec(naked) a_CustomizableGarageAmb()
{
    __asm
    {
        mov eax, [ebp + 0xBA]
        cmp byte ptr [eax + 0x14], 1
        jz loc_50E436
        mov ebx, -1
        mov edx, garage_amb
        lea eax, [ebp + 0x9E]
        call sub_69586C
        lea edx, [ebp - 0x342]
        call sub_42DEC0
        lea eax, [ebp + 0x9E]
        xor edx, edx
        call sub_6959C9

        jmp loc_50E436

    loc_50E436:
        push 0x50E436
        retn

    sub_42DEC0:
        push 0x42DEC0
        retn

    sub_69586C:
        push 0x69586C
        retn

    sub_6959C9:
        push 0x6959C9
        retn
    }
}

void CustomizableGarageAmb()
{
    injector::MakeJMP(0x50E379, a_CustomizableGarageAmb, true);
}

void __declspec(naked) a_SecretBonusCash()
{
    __asm
    {
        cmp byte ptr [esp + 0x80], 1
        jne skip
        cmp byte ptr [edi + 0xE2], 0
        jne skip
        add ecx, dword ptr [edi + 0x4C]

    skip:
        cmp byte ptr [esp + 0x84], 0
        jmp loc_57178C

    loc_57178C:
        push 0x57178C
        retn
    }
}

void SecretBonusCash()
{
    injector::MakeJMP(0x571784, a_SecretBonusCash, true);
}

HWND g_hWnd = nullptr;

void FixTaskbar()
{
    if (!g_hWnd)
        g_hWnd = GetForegroundWindow();

    DWORD pid = 0;
    GetWindowThreadProcessId(g_hWnd, &pid);

    if (pid != GetCurrentProcessId())
    {
        g_hWnd = nullptr;
    }

    LONG_PTR exStyle = GetWindowLongPtr(g_hWnd, GWL_EXSTYLE);

    bool changed = false;

    if (exStyle & WS_EX_TOOLWINDOW)
    {
        exStyle &= ~WS_EX_TOOLWINDOW;
        changed = true;
    }

    if (!(exStyle & WS_EX_APPWINDOW))
    {
        exStyle |= WS_EX_APPWINDOW;
        changed = true;
    }

    if (changed)
    {
        SetWindowLongPtr(g_hWnd, GWL_EXSTYLE, exStyle);

        SetWindowPos(
            g_hWnd,
            nullptr,
            0, 0, 0, 0,
            SWP_NOMOVE |
            SWP_NOSIZE |
            SWP_NOZORDER |
            SWP_FRAMECHANGED);
    }

    if (!IsWindowVisible(g_hWnd))
    {
        ShowWindow(g_hWnd, SW_SHOW);
    }
}

void SkyboxBottomFaceFix()
{
    injector::WriteMemory<int>(0x610D4A, 0x360, true);
    injector::WriteMemory<BYTE>(0x610E58, 0x24, true);
}

float hide_skybox = 0.7f;

void __declspec(naked) a_RenderSkyBoxInMenus()
{
    __asm
    {
        call sub_62F580

        cmp byte ptr ds: [0x7BC99C], 0
        je skybox
        jmp skybox2

    skybox:
        cmp byte ptr ds: [0x70EB5C], 0x6E
        jae skybox3
        jmp loc_4A1695

    skybox2:
        mov eax, ds: [0x78D65C]
        fld dword ptr [eax + 0x28C]
        fcomp dword ptr [hide_skybox]
        fstsw ax
        sahf    
        jnb loc_4A1695

    skybox3:
        mov eax, ds: [0x7CF700]
        call sub_610B10

        jmp loc_4A1695

    loc_4A1695:
        push 0x4A1695
        retn

    sub_610B10:
        push 0x610B10
        retn

    sub_62F580 :
        push 0x62F580
        retn
    }
}

void RenderSkyBoxInMenus()
{
    injector::MakeJMP(0x4A1690, a_RenderSkyBoxInMenus, true);
}

void ScreenshotHUD()
{
    injector::WriteMemory(0x5A40C1, 0xFFFED5E9, true);
    injector::WriteMemory<BYTE>(0x5A40C5, 0xFF, true);
}

void ScreenshotAlphaFix()   // by Fixik
{
    injector::WriteMemory<uint8_t>(0x631460, 0x0D, true);
    injector::WriteMemory<uint8_t>(0x631460 + 1, 0x00, true);
    injector::WriteMemory<uint8_t>(0x631460 + 2, 0x00, true);
    injector::WriteMemory<uint8_t>(0x631460 + 3, 0x00, true);
    injector::WriteMemory<uint8_t>(0x631460 + 4, 0xFF, true);
}