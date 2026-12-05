constexpr uintptr_t kInputBoxHandler = 0x4AA5C0;
constexpr uintptr_t kInputBoxTextDrawCall = 0x4AA29A;
constexpr DWORD kNativeTextDraw = 0x5F0F30;

constexpr size_t kGameTextCapacity = 255;
constexpr size_t kClipboardCapacity = 1024;

struct SelectionState
{
    void* box = nullptr;
    WORD anchor = 0;
    WORD lastCaret = 0;
    DWORD lastLength = 0;
    bool active = false;
};

constexpr size_t kSelectionSlots = 128;
struct SelectionSlot
{
    SelectionState state;
    DWORD stamp = 0;
};
static SelectionSlot g_selectionSlots[kSelectionSlots] = {};
static volatile LONG g_selectionClock = 0;
static volatile LONG g_selectionDrawHookCallCount = 0;

static DWORD KeyboardManager()
{
    return *reinterpret_cast<volatile DWORD*>(0x0078D5F4);
}

static WORD CurrentKey(DWORD manager)
{
    WORD key = 0;
    if (!manager)
        return 0;
    __asm
    {
        mov eax, manager
        mov ecx, 0x490E60
        call ecx
        mov key, ax
    }
    return key;
}

static WORD CurrentAscii(DWORD manager)
{
    WORD value = 0xFFFF;
    if (!manager)
        return value;
    __asm
    {
        mov eax, manager
        mov ecx, 0x490E70
        call ecx
        mov value, ax
    }
    return value;
}

static bool IsDown(DWORD manager, WORD key)
{
    BYTE down = 0;
    if (!manager)
        return false;
    __asm
    {
        mov eax, manager
        movzx edx, key
        mov ecx, 0x490D70
        call ecx
        mov down, al
    }
    return down != 0;
}

static void Consume(DWORD manager, WORD key)
{
    if (!manager || !key || key == 0xFFFF)
        return;
    __asm
    {
        mov eax, manager
        movzx edx, key
        mov ecx, 0x491010
        call ecx
    }
}

static bool WinKeyDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

static bool CtrlDown(DWORD manager)
{
    return IsDown(manager, DIK_LCONTROL) || IsDown(manager, DIK_RCONTROL) ||
        WinKeyDown(VK_LCONTROL) || WinKeyDown(VK_RCONTROL) || WinKeyDown(VK_CONTROL);
}

static bool ShiftDown(DWORD manager)
{
    return IsDown(manager, DIK_LSHIFT) || IsDown(manager, DIK_RSHIFT) ||
        WinKeyDown(VK_LSHIFT) || WinKeyDown(VK_RSHIFT) || WinKeyDown(VK_SHIFT);
}

static bool AltDown(DWORD manager)
{
    return IsDown(manager, DIK_LALT) || IsDown(manager, DIK_RALT);
}

static WORD FindPressedEditKey(DWORD manager)
{
    static const WORD keys[] = {
        DIK_A, DIK_C, DIK_X, DIK_V, DIK_INSERT, DIK_DELETE,
        DIK_LEFT, DIK_RIGHT, DIK_NUMPAD4, DIK_NUMPAD5,
        DIK_HOME, DIK_END, DIK_BACKSPACE
    };
    for (WORD key : keys)
    {
        if (IsDown(manager, key))
            return key;
    }

    if (WinKeyDown('A')) return DIK_A;
    if (WinKeyDown('C')) return DIK_C;
    if (WinKeyDown('X')) return DIK_X;
    if (WinKeyDown('V')) return DIK_V;
    if (WinKeyDown(VK_LEFT)) return DIK_LEFT;
    if (WinKeyDown(VK_RIGHT)) return DIK_RIGHT;
    if (WinKeyDown(VK_HOME)) return DIK_HOME;
    if (WinKeyDown(VK_END)) return DIK_END;
    if (WinKeyDown(VK_DELETE)) return DIK_DELETE;
    if (WinKeyDown(VK_INSERT)) return DIK_INSERT;
    if (WinKeyDown(VK_BACK)) return DIK_BACKSPACE;
    return 0;
}

static int ScanCodeToVirtualKey(WORD key)
{
    switch (key)
    {
    case DIK_A: return 'A';
    case DIK_C: return 'C';
    case DIK_X: return 'X';
    case DIK_V: return 'V';
    case DIK_INSERT: return VK_INSERT;
    case DIK_DELETE: return VK_DELETE;
    case DIK_LEFT: case DIK_NUMPAD4: return VK_LEFT;
    case DIK_RIGHT: case DIK_NUMPAD5: return VK_RIGHT;
    case DIK_HOME: return VK_HOME;
    case DIK_END: return VK_END;
    case DIK_BACKSPACE: return VK_BACK;
    default:
        return static_cast<int>(MapVirtualKeyA(key, MAPVK_VSC_TO_VK));
    }
}

static volatile LONG g_keyClaimed[256] = {};

static void ReleaseShortcutLatches()
{
    for (WORD key = 1; key < 256; ++key)
    {
        if (InterlockedCompareExchange(&g_keyClaimed[key], 0, 0) == 0)
            continue;

        const int vk = ScanCodeToVirtualKey(key);
        if (vk > 0 && (GetAsyncKeyState(vk) & 0x8000) == 0)
            InterlockedExchange(&g_keyClaimed[key], 0);
    }
}

static bool ClaimShortcutKey(WORD key)
{
    if (!key || key >= 256)
        return false;
    return InterlockedCompareExchange(&g_keyClaimed[key], 1, 0) == 0;
}

struct SelectionNavigationRepeatState
{
    void* box = nullptr;
    WORD key = 0;
    DWORD nextRepeatTick = 0;
    bool active = false;
};
static SelectionNavigationRepeatState g_selectionNavigationRepeat{};

constexpr DWORD kSelectionRepeatInitialDelayMs = 180;
constexpr DWORD kSelectionRepeatIntervalMs = 28;

static bool NavigationKeyPhysicallyDown(DWORD manager, WORD key)
{
    const int vk = ScanCodeToVirtualKey(key);
    return IsDown(manager, key) || (vk > 0 && WinKeyDown(vk));
}

static void RefreshSelectionNavigationRepeat(DWORD manager)
{
    if (!g_selectionNavigationRepeat.active)
        return;
    if (!NavigationKeyPhysicallyDown(manager, g_selectionNavigationRepeat.key))
        g_selectionNavigationRepeat = {};
}

static bool ClaimSelectionNavigationRepeat(void* box, DWORD manager, WORD key)
{
    if (!box || !key)
        return false;

    const DWORD now = GetTickCount();
    if (!NavigationKeyPhysicallyDown(manager, key))
    {
        if (g_selectionNavigationRepeat.box == box &&
            g_selectionNavigationRepeat.key == key)
            g_selectionNavigationRepeat = {};
        return false;
    }

    if (!g_selectionNavigationRepeat.active ||
        g_selectionNavigationRepeat.box != box ||
        g_selectionNavigationRepeat.key != key)
    {
        g_selectionNavigationRepeat.box = box;
        g_selectionNavigationRepeat.key = key;
        g_selectionNavigationRepeat.nextRepeatTick = now + kSelectionRepeatInitialDelayMs;
        g_selectionNavigationRepeat.active = true;
        return true;
    }

    if (static_cast<LONG>(now - g_selectionNavigationRepeat.nextRepeatTick) >= 0)
    {
        g_selectionNavigationRepeat.nextRepeatTick = now + kSelectionRepeatIntervalMs;
        return true;
    }
    return false;
}

static bool IsActiveEditBox(void* box)
{
    if (!box)
        return false;
    const BYTE* bytes = reinterpret_cast<const BYTE*>(box);
    const BYTE flags21 = bytes[0x21];
    const BYTE editMode = bytes[0x56];
    return (flags21 & 0x01) != 0 && editMode != 0;
}

static char GameStringChar(void* stringObject, DWORD index)
{
    DWORD address = 0;
    if (!stringObject)
        return 0;
    __asm
    {
        mov eax, stringObject
        mov edx, index
        mov ecx, 0696141h
        call ecx
        mov address, eax
    }
    return address ? *reinterpret_cast<const char*>(address) : 0;
}

static bool ReadText(void* box, char (&buffer)[kGameTextCapacity + 1], DWORD& length)
{
    if (!box)
        return false;

    void* stringObject = reinterpret_cast<BYTE*>(box) + 0x16C;
    DWORD actualLength = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(stringObject) + 8);
    if (actualLength > kGameTextCapacity)
        return false;

    length = actualLength;
    for (DWORD i = 0; i < length; ++i)
        buffer[i] = GameStringChar(stringObject, i);
    buffer[length] = '\0';
    return true;
}

static void AssignGameString(void* stringObject, const char* text)
{
    __asm
    {
        push ebx
        push esi
        push edi
        mov eax, stringObject
        mov edx, text
        mov ecx, 0x695A15
        call ecx
        pop edi
        pop esi
        pop ebx
    }
}

static WORD MaxTextLength(void* box)
{
    DWORD packed = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(box) + 0x19A);
    WORD configured = static_cast<WORD>(packed >> 16);
    if (configured == 0 || configured > kGameTextCapacity)
        return static_cast<WORD>(kGameTextCapacity);
    return configured;
}

static SelectionState* GetSelectionState(void* box)
{
    if (!box)
        return nullptr;

    const DWORD stamp = static_cast<DWORD>(InterlockedIncrement(&g_selectionClock));
    SelectionSlot* freeSlot = nullptr;
    SelectionSlot* oldestSlot = &g_selectionSlots[0];

    for (size_t i = 0; i < kSelectionSlots; ++i)
    {
        SelectionSlot* slot = &g_selectionSlots[i];
        if (slot->state.box == box)
        {
            slot->stamp = stamp;
            return &slot->state;
        }
        if (!slot->state.box && !freeSlot)
            freeSlot = slot;
        if (slot->stamp < oldestSlot->stamp)
            oldestSlot = slot;
    }

    SelectionSlot* slot = freeSlot ? freeSlot : oldestSlot;
    slot->state = {};
    slot->state.box = box;
    slot->stamp = stamp;
    return &slot->state;
}

static SelectionState* FindSelectionState(void* box)
{
    if (!box)
        return nullptr;
    for (size_t i = 0; i < kSelectionSlots; ++i)
    {
        if (g_selectionSlots[i].state.box == box)
            return &g_selectionSlots[i].state;
    }
    return nullptr;
}

static void ResetSelection(SelectionState* selection, void* box, WORD caret, DWORD length)
{
    if (!selection)
        return;
    selection->box = box;
    selection->anchor = static_cast<WORD>((std::min<DWORD>)(caret, length));
    selection->lastCaret = selection->anchor;
    selection->lastLength = length;
    selection->active = false;
}

static bool IsAllowedChar(BYTE inputType, unsigned char ch)
{
    if (ch == 0x20)
        return inputType == 1 || inputType == 5 || inputType == 6;
    if (ch < 0x21 || ch == 0x7C || ch == 0x7F)
        return false;

    if (inputType == 0)
        return (ch >= '0' && ch <= '9') || ch == '-';
    if (inputType == 2 || inputType == 3)
        return ch >= '0' && ch <= '9';
    if (inputType == 4)
        return (ch >= '0' && ch <= '9') || ch == '.';

    return true;
}

static bool SetTextAndCaret(void* box, const char* text, DWORD length, WORD caret)
{
    if (!box || length > kGameTextCapacity)
        return false;

    char terminated[kGameTextCapacity + 1] = {};
    if (length)
        memcpy(terminated, text, length);
    terminated[length] = '\0';

    AssignGameString(reinterpret_cast<BYTE*>(box) + 0x16C, terminated);
    *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E) =
        static_cast<WORD>(std::min<DWORD>(caret, length));

    SelectionState* selection = GetSelectionState(box);
    ResetSelection(selection, box, caret, length);
    return true;
}

static void SelectionBounds(void* box, SelectionState* selection, DWORD length, WORD& first, WORD& last)
{
    WORD caret = *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E);
    caret = static_cast<WORD>((std::min<DWORD>)(caret, length));
    if (!selection || !selection->active)
    {
        first = last = caret;
        return;
    }
    WORD anchor = static_cast<WORD>((std::min<DWORD>)(selection->anchor, length));
    first = (std::min)(anchor, caret);
    last = (std::max)(anchor, caret);
}

static DWORD NativeRenderer()
{
    return *reinterpret_cast<volatile DWORD*>(0x7CF700);
}

static BYTE NativeRendererFlag(DWORD renderer)
{
    if (!renderer || IsBadReadPtr(reinterpret_cast<const void*>(renderer + 0xD394), 1))
        return 0xFF;
    return *reinterpret_cast<volatile BYTE*>(renderer + 0xD394);
}

static float MeasureNativeTextWidth(const char* text)
{
    if (!text || !text[0])
        return 0.0f;

    const DWORD renderer = NativeRenderer();
    if (!renderer || NativeRendererFlag(renderer) == 0xFF)
        return 0.0f;

    DWORD gameString[4] = {};
    float width = 0.0f;
    __asm
    {
        push ebx
        lea eax, gameString
        mov edx, text
        mov ebx, -1
        mov ecx, 0x69586C
        call ecx

        mov eax, renderer 
        lea edx, gameString
        xor ebx, ebx    
        push 0   
        mov ecx, 0x5F5490
        call ecx
        fstp width

        lea eax, gameString
        xor edx, edx
        mov ecx, 0x6959C9
        call ecx
        pop ebx
    }
    return width;
}

static float NativeInputFontHeight()
{
    const DWORD renderer = NativeRenderer();
    if (!renderer || NativeRendererFlag(renderer) == 0xFF)
        return 0.0f;

    float height = 0.0f;
    __asm
    {
        push ebx
        mov eax, renderer
        xor edx, edx      
        mov ecx, 0x5F5750
        call ecx
        fstp height
        pop ebx
    }
    return height;
}

static void DrawSelectionQuad(float x1, float y1, float x2, float y2)
{
    const char* textureName = reinterpret_cast<const char*>(0x006BFA8F);
    const DWORD tint = 0x005A91E8;
    const float alpha = 0.65f;
    const DWORD renderer = NativeRenderer();
    if (!renderer || NativeRendererFlag(renderer) != 1)
        return;

    __asm
    {
        push ebx
        push ecx
        push edx
        push esi
        push edi

        push tint  
        push 1  
        push alpha 
        push y2
        push x2 
        push y1  
        push x1           
        mov eax, renderer
        mov edx, textureName
        mov ebx, 1
        mov ecx, 0x60F0A0
        call ecx

        pop edi
        pop esi
        pop edx
        pop ecx
        pop ebx
    }
}

static DWORD BoundedTextLength(const char* text, DWORD limit)
{
    if (!text || IsBadReadPtr(text, 1))
        return 0;
    for (DWORD i = 0; i < limit; ++i)
    {
        if (IsBadReadPtr(text + i, 1))
            return 0;
        if (text[i] == '\0')
            return i;
    }
    return limit;
}

static void DrawSelectionBackground(void* box, const DWORD* drawArgs)
{
    const LONG drawCall = InterlockedIncrement(&g_selectionDrawHookCallCount);
    const bool activeBox = IsActiveEditBox(box);
    SelectionState* selection = FindSelectionState(box);

    const BYTE* boxBytes = reinterpret_cast<const BYTE*>(box);
    const BYTE flags21 = (box && !IsBadReadPtr(boxBytes + 0x21, 1)) ? boxBytes[0x21] : 0;
    const BYTE editMode = (box && !IsBadReadPtr(boxBytes + 0x56, 1)) ? boxBytes[0x56] : 0;
    WORD widgetCaret = 0;
    if (box && !IsBadReadPtr(boxBytes + 0x19E, sizeof(WORD)))
        widgetCaret = *reinterpret_cast<const WORD*>(boxBytes + 0x19E);

    if (!box)
    {
        return;
    }
    if (!drawArgs)
    {
        return;
    }
    if (!activeBox)
    {
        return;
    }
    if (!selection)
    {
        return;
    }
    if (!selection->active)
    {
        return;
    }

    char fullText[kGameTextCapacity + 1] = {};
    DWORD fullLength = 0;
    if (!ReadText(box, fullText, fullLength))
    {
        return;
    }
    if (fullLength == 0)
    {
        return;
    }

    WORD selectedFirst = 0;
    WORD selectedLast = 0;
    SelectionBounds(box, selection, fullLength, selectedFirst, selectedLast);
    if (selectedFirst >= selectedLast)
    {
        return;
    }

    const char* renderedText = reinterpret_cast<const char*>(drawArgs[2]);
    const DWORD renderedLength = BoundedTextLength(renderedText, kGameTextCapacity + 1);
    if (!renderedText || renderedLength == 0 || renderedLength > kGameTextCapacity)
    {
        return;
    }

    const char* visibleInFull = strstr(fullText, renderedText);
    if (!visibleInFull)
    {
        return;
    }

    const DWORD visibleStart = static_cast<DWORD>(visibleInFull - fullText);
    const DWORD visibleEnd = visibleStart + renderedLength;
    const DWORD intersectFirst = (std::max<DWORD>)(selectedFirst, visibleStart);
    const DWORD intersectLast = (std::min<DWORD>)(selectedLast, visibleEnd);
    if (intersectFirst >= intersectLast)
    {
        return;
    }

    const DWORD prefixLength = intersectFirst - visibleStart;
    const DWORD selectedLength = intersectLast - intersectFirst;
    if (prefixLength > kGameTextCapacity || selectedLength > kGameTextCapacity)
    {
        return;
    }

    char prefix[kGameTextCapacity + 1] = {};
    char selected[kGameTextCapacity + 1] = {};
    if (prefixLength)
        memcpy(prefix, renderedText, prefixLength);
    memcpy(selected, renderedText + prefixLength, selectedLength);
    prefix[prefixLength] = '\0';
    selected[selectedLength] = '\0';

    const float textX = *reinterpret_cast<const float*>(&drawArgs[0]);
    const float textY = *reinterpret_cast<const float*>(&drawArgs[1]);
    if (!(textX > -100000.0f && textX < 100000.0f &&
            textY > -100000.0f && textY < 100000.0f))
    {
        return;
    }

    const DWORD renderer = NativeRenderer();
    const BYTE rendererFlag = NativeRendererFlag(renderer);
    if (!renderer || rendererFlag != 1)
    {
        return;
    }

    const float prefixWidth = MeasureNativeTextWidth(prefix);
    const float selectedWidth = MeasureNativeTextWidth(selected);
    const float rawFontHeight = NativeInputFontHeight();
    const float fontHeight = rawFontHeight;
    if (!(fontHeight > 0.0f && fontHeight < 1000.0f) ||
        !(selectedWidth > 0.0f && selectedWidth < 100000.0f))
    {
        return;
    }

    const float nativeTextScale = *reinterpret_cast<const float*>(&drawArgs[4]);
    const float widthScale = (nativeTextScale > 0.01f && nativeTextScale < 100.0f)
        ? nativeTextScale : 1.0f;
    float x1 = textX + prefixWidth * widthScale;
    float x2 = x1 + selectedWidth * widthScale;
    float y1 = textY - 2.f;
    float y2 = textY + 2.f + fontHeight * widthScale;

    const float boxX = *reinterpret_cast<const float*>(boxBytes + 0x58);
    const float boxY = *reinterpret_cast<const float*>(boxBytes + 0x5C);
    const float boxWidth = *reinterpret_cast<const float*>(boxBytes + 0x60);
    const float boxHeight = *reinterpret_cast<const float*>(boxBytes + 0x64);
    if (!(boxWidth > 0.0f && boxWidth < 100000.0f &&
            boxHeight > 0.0f && boxHeight < 100000.0f))
    {
        return;
    }

    const float clipLeft = boxX;
    const float clipTop = boxY;
    const float clipRight = boxX + boxWidth;
    const float clipBottom = boxY + boxHeight;
    x1 = (std::max)(x1, clipLeft);
    x2 = (std::min)(x2, clipRight);
    y1 = (std::max)(y1, clipTop);
    y2 = (std::min)(y2, clipBottom);
    if (!(x2 > x1 && y2 > y1))
    {
        return;
    }

    DrawSelectionQuad(x1, y1, x2, y2);
}

static bool SetClipboardAnsi(const char* text, DWORD length)
{
    if (!OpenClipboard(nullptr))
        return false;

    bool success = false;
    const int wideLength = length
        ? MultiByteToWideChar(CP_ACP, 0, text, static_cast<int>(length), nullptr, 0)
        : 0;
    if (wideLength >= 0)
    {
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (static_cast<SIZE_T>(wideLength) + 1) * sizeof(wchar_t));
        if (memory)
        {
            wchar_t* wide = static_cast<wchar_t*>(GlobalLock(memory));
            if (wide)
            {
                if (wideLength)
                    MultiByteToWideChar(CP_ACP, 0, text, static_cast<int>(length), wide, wideLength);
                wide[wideLength] = L'\0';
                GlobalUnlock(memory);
                EmptyClipboard();
                if (SetClipboardData(CF_UNICODETEXT, memory))
                {
                    memory = nullptr; // ownership passed to the clipboard
                    success = true;
                }
            }
            if (memory)
                GlobalFree(memory);
        }
    }

    CloseClipboard();
    return success;
}

static int ReadClipboardAnsi(char* output, size_t capacity)
{
    if (!output || capacity < 2 || !OpenClipboard(nullptr))
        return -1;

    int result = -1;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data)
    {
        const wchar_t* wide = static_cast<const wchar_t*>(GlobalLock(data));
        if (wide)
        {
            size_t wideLength = 0;
            while (wideLength < kClipboardCapacity && wide[wideLength] != L'\0')
                ++wideLength;
            const int converted = WideCharToMultiByte(
                CP_ACP, 0, wide, static_cast<int>(wideLength), output,
                static_cast<int>(capacity - 1), nullptr, nullptr);
            if (converted >= 0)
            {
                output[converted] = '\0';
                result = converted;
            }
            GlobalUnlock(data);
        }
    }

    if (result < 0)
    {
        data = GetClipboardData(CF_TEXT);
        if (data)
        {
            const char* ansi = static_cast<const char*>(GlobalLock(data));
            if (ansi)
            {
                size_t n = 0;
                while (n < capacity - 1 && ansi[n] != '\0')
                    ++n;
                memcpy(output, ansi, n);
                output[n] = '\0';
                result = static_cast<int>(n);
                GlobalUnlock(data);
            }
        }
    }

    CloseClipboard();
    return result;
}

static BYTE ClipboardInputType(void* box, BYTE callInputType)
{
    if (box)
    {
        const BYTE configuredType = *reinterpret_cast<const BYTE*>(
            reinterpret_cast<const BYTE*>(box) + 0x168);
        if (configuredType <= 6)
            return configuredType;
    }
    return callInputType;
}

static DWORD FilterClipboardText(BYTE inputType, char* text, DWORD length)
{
    DWORD outputLength = 0;
    for (DWORD i = 0; i < length && outputLength < kGameTextCapacity; ++i)
    {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if (IsAllowedChar(inputType, ch))
            text[outputLength++] = static_cast<char>(ch);
    }
    text[outputLength] = '\0';
    return outputLength;
}

static bool ReplaceSelection(void* box, const char* insertion, DWORD insertionLength)
{
    char oldText[kGameTextCapacity + 1] = {};
    DWORD oldLength = 0;
    if (!ReadText(box, oldText, oldLength))
        return false;

    WORD first = 0, last = 0;
    SelectionState* selection = GetSelectionState(box);
    SelectionBounds(box, selection, oldLength, first, last);
    const DWORD maxLength = MaxTextLength(box);
    const DWORD prefixLength = first;
    const DWORD suffixLength = oldLength - last;
    DWORD allowedInsertion = insertionLength;

    const DWORD available = maxLength > prefixLength + suffixLength
        ? maxLength - prefixLength - suffixLength
        : 0;
    allowedInsertion = (std::min)(allowedInsertion, available);

    char newText[kGameTextCapacity + 1] = {};
    DWORD out = 0;
    if (prefixLength)
    {
        memcpy(newText, oldText, prefixLength);
        out += prefixLength;
    }
    if (allowedInsertion)
    {
        memcpy(newText + out, insertion, allowedInsertion);
        out += allowedInsertion;
    }
    if (suffixLength && out < maxLength)
    {
        DWORD copySuffix = (std::min)(suffixLength, maxLength - out);
        memcpy(newText + out, oldText + last, copySuffix);
        out += copySuffix;
    }
    newText[out] = '\0';
    return SetTextAndCaret(box, newText, out, static_cast<WORD>(prefixLength + allowedInsertion));
}

static void BeginOrUpdateSelection(void* box, SelectionState* selection, DWORD length, WORD newCaret, bool begin)
{
    if (!selection)
        return;
    WORD current = *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E);
    current = static_cast<WORD>((std::min<DWORD>)(current, length));
    if (begin || !selection->active)
        selection->anchor = current;

    newCaret = static_cast<WORD>((std::min<DWORD>)(newCaret, length));
    *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E) = newCaret;
    selection->active = (selection->anchor != newCaret);
    selection->lastCaret = newCaret;
    selection->lastLength = length;
    selection->box = box;
}

static WORD PreviousWord(const char* text, WORD caret)
{
    while (caret > 0 && std::isspace(static_cast<unsigned char>(text[caret - 1])))
        --caret;
    while (caret > 0 && !std::isspace(static_cast<unsigned char>(text[caret - 1])))
        --caret;
    return caret;
}

static WORD NextWord(const char* text, DWORD length, WORD caret)
{
    while (caret < length && !std::isspace(static_cast<unsigned char>(text[caret])))
        ++caret;
    while (caret < length && std::isspace(static_cast<unsigned char>(text[caret])))
        ++caret;
    return caret;
}

static bool HandleInputBox(void* box, BYTE inputType)
{
    if (!box)
        return false;

    char text[kGameTextCapacity + 1] = {};
    DWORD length = 0;
    if (!ReadText(box, text, length))
    {
        return false;
    }

    WORD caret = *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E);
    caret = static_cast<WORD>((std::min<DWORD>)(caret, length));

    SelectionState* selection = GetSelectionState(box);
    if (!selection)
        return false;

    DWORD manager = KeyboardManager();
    if (!manager)
    {
        return false;
    }

    ReleaseShortcutLatches();
    RefreshSelectionNavigationRepeat(manager);

    const bool ctrl = CtrlDown(manager);
    const bool shiftLeftDI = IsDown(manager, DIK_LSHIFT);
    const bool shiftRightDI = IsDown(manager, DIK_RSHIFT);
    const bool shiftLeftWin = WinKeyDown(VK_LSHIFT);
    const bool shiftRightWin = WinKeyDown(VK_RSHIFT);
    const bool shift = shiftLeftDI || shiftRightDI || shiftLeftWin || shiftRightWin || WinKeyDown(VK_SHIFT);
    const bool alt = AltDown(manager);

    if (selection->lastLength != length)
    {
        const DWORD oldLength = selection->lastLength;
        ResetSelection(selection, box, caret, length);
    }
    else if (selection->lastCaret != caret)
    {
        if (selection->active && shift)
        {
            const WORD oldCaret = selection->lastCaret;
            const WORD anchor = selection->anchor;
            selection->lastCaret = caret;
            selection->lastLength = length;
            selection->active = (anchor != caret);
            selection->box = box;
        }
        else
        {
            const WORD oldCaret = selection->lastCaret;
            const bool hadSelection = selection->active;
            ResetSelection(selection, box, caret, length);
        }
    }
    const bool leftDI = IsDown(manager, DIK_LEFT) || IsDown(manager, DIK_NUMPAD4);
    const bool rightDI = IsDown(manager, DIK_RIGHT) || IsDown(manager, DIK_NUMPAD5);
    const bool leftWin = WinKeyDown(VK_LEFT);
    const bool rightWin = WinKeyDown(VK_RIGHT);
    const WORD currentKey = CurrentKey(manager);
    WORD key = FindPressedEditKey(manager);

    if (!key && currentKey != 0 && currentKey != 0xFFFF && currentKey <= 0x00F6 &&
        IsDown(manager, currentKey))
        key = currentKey;

    const BYTE flags21 = *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(box) + 0x21);
    const BYTE flags54 = *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(box) + 0x54);
    const BYTE flags56 = *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(box) + 0x56);
    const bool editActive = IsActiveEditBox(box);

    if (!key || !editActive)
        return false;

    if (inputType > 6)
        inputType = *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(box) + 0x168);

    WORD selFirst = 0, selLast = 0;
    SelectionBounds(box, selection, length, selFirst, selLast);
    const bool hasSelection = selection->active && selFirst != selLast;

    if (ctrl && !alt && key == DIK_A)
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        selection->box = box;
        selection->anchor = 0;
        selection->active = length != 0;
        selection->lastCaret = static_cast<WORD>(length);
        selection->lastLength = length;
        *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E) = static_cast<WORD>(length);
        Consume(manager, key);
        return true;
    }

    if (!alt && ((ctrl && key == DIK_C) || (ctrl && key == DIK_INSERT)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        bool copied = false;
        if (hasSelection)
            copied = SetClipboardAnsi(text + selFirst, selLast - selFirst);
        Consume(manager, key);
        return true;
    }

    if (!alt && ((ctrl && key == DIK_X) || (shift && key == DIK_DELETE)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        bool cut = false;
        if (hasSelection && SetClipboardAnsi(text + selFirst, selLast - selFirst))
            cut = ReplaceSelection(box, "", 0);
        Consume(manager, key);
        return true;
    }

    if (!alt && ((ctrl && key == DIK_V) || (shift && key == DIK_INSERT)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        char clipboard[kClipboardCapacity + 1] = {};
        int clipboardLength = ReadClipboardAnsi(clipboard, sizeof(clipboard));
        DWORD filteredLength = 0;
        bool pasted = false;
        const BYTE clipboardInputType = ClipboardInputType(box, inputType);
        if (clipboardLength > 0)
        {
            filteredLength = FilterClipboardText(clipboardInputType, clipboard, static_cast<DWORD>(clipboardLength));
            pasted = ReplaceSelection(box, clipboard, filteredLength);
        }
        Consume(manager, key);
        return true;
    }

    const bool isLeft = key == DIK_LEFT || key == DIK_NUMPAD4;
    const bool isRight = key == DIK_RIGHT || key == DIK_NUMPAD5;
    if (shift && (isLeft || isRight || key == DIK_HOME || key == DIK_END))
    {
        if (!ClaimSelectionNavigationRepeat(box, manager, key))
        {
            Consume(manager, key);
            return true;
        }

        WORD next = caret;
        if (key == DIK_HOME)
            next = 0;
        else if (key == DIK_END)
            next = static_cast<WORD>(length);
        else if (isLeft)
            next = ctrl ? PreviousWord(text, caret) : (caret > 0 ? static_cast<WORD>(caret - 1) : 0);
        else
            next = ctrl ? NextWord(text, length, caret) : static_cast<WORD>((std::min<DWORD>)(length, caret + 1));

        const bool beginSelection = !selection->active;
        BeginOrUpdateSelection(box, selection, length, next, beginSelection);
        WORD rangeFirst = 0, rangeLast = 0;
        SelectionBounds(box, selection, length, rangeFirst, rangeLast);
        Consume(manager, key);
        return true;
    }

    if (hasSelection && (isLeft || isRight || key == DIK_HOME || key == DIK_END))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        WORD next = selFirst;
        if (isRight || key == DIK_END)
            next = selLast;
        if (key == DIK_HOME)
            next = 0;
        *reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(box) + 0x19E) = next;
        selection->anchor = next;
        selection->lastCaret = next;
        selection->lastLength = length;
        selection->active = false;
        Consume(manager, key);
        return true;
    }

    if (key == DIK_BACKSPACE || key == DIK_DELETE)
    {
        if (hasSelection)
        {
            if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
            bool deleted = ReplaceSelection(box, "", 0);
            Consume(manager, key);
            return true;
        }
        if (ctrl && !alt)
        {
            WORD first = caret;
            WORD last = caret;
            if (key == DIK_BACKSPACE)
                first = PreviousWord(text, caret);
            else
                last = NextWord(text, length, caret);
            if (first != last)
            {
                if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
                selection->anchor = first;
                selection->active = true;
                selection->lastCaret = caret;
                selection->lastLength = length;
                bool deleted = ReplaceSelection(box, "", 0);
                Consume(manager, key);
                return true;
            }
        }
        return false;
    }

    if (hasSelection && !ctrl && !alt)
    {
        WORD ascii = CurrentAscii(manager);
        if (ascii != 0xFFFF && ascii <= 0xFF && IsAllowedChar(inputType, static_cast<unsigned char>(ascii)))
        {
            if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
            char ch = static_cast<char>(ascii);
            bool replaced = ReplaceSelection(box, &ch, 1);
            Consume(manager, key);
            return true;
        }
    }

    return false;
}

constexpr DWORD kChatTextCapacity = 64;

static SelectionNavigationRepeatState g_chatNavigationRepeat{};

static bool ClaimChatNavigationRepeat(void* overlay, DWORD manager, WORD key)
{
    if (!overlay || !key)
        return false;

    const DWORD now = GetTickCount();
    if (!NavigationKeyPhysicallyDown(manager, key))
    {
        if (g_chatNavigationRepeat.box == overlay &&
            g_chatNavigationRepeat.key == key)
            g_chatNavigationRepeat = {};
        return false;
    }

    if (!g_chatNavigationRepeat.active ||
        g_chatNavigationRepeat.box != overlay ||
        g_chatNavigationRepeat.key != key)
    {
        g_chatNavigationRepeat.box = overlay;
        g_chatNavigationRepeat.key = key;
        g_chatNavigationRepeat.nextRepeatTick = now + kSelectionRepeatInitialDelayMs;
        g_chatNavigationRepeat.active = true;
        return true;
    }

    if (static_cast<LONG>(now - g_chatNavigationRepeat.nextRepeatTick) >= 0)
    {
        g_chatNavigationRepeat.nextRepeatTick = now + kSelectionRepeatIntervalMs;
        return true;
    }
    return false;
}

static void ChatSelectionBounds(void* overlay, SelectionState* selection,
    DWORD length, WORD& first, WORD& last)
{
    DWORD rawCaret = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748);
    WORD caret = static_cast<WORD>((std::min<DWORD>)(rawCaret, length));
    if (!selection || !selection->active)
    {
        first = last = caret;
        return;
    }
    WORD anchor = static_cast<WORD>((std::min<DWORD>)(selection->anchor, length));
    first = (std::min)(anchor, caret);
    last = (std::max)(anchor, caret);
}

static void ResetChatSelection(SelectionState* selection, void* overlay,
    DWORD caret, DWORD length)
{
    if (!selection)
        return;
    caret = (std::min<DWORD>)(caret, length);
    selection->box = overlay;
    selection->anchor = static_cast<WORD>(caret);
    selection->lastCaret = static_cast<WORD>(caret);
    selection->lastLength = length;
    selection->active = false;
}

static void BeginOrUpdateChatSelection(void* overlay, SelectionState* selection,
    DWORD length, DWORD newCaret, bool begin)
{
    if (!selection)
        return;
    DWORD current = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748);
    current = (std::min<DWORD>)(current, length);
    if (begin || !selection->active)
        selection->anchor = static_cast<WORD>(current);
    newCaret = (std::min<DWORD>)(newCaret, length);
    *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) = newCaret;
    selection->active = (selection->anchor != newCaret);
    selection->lastCaret = static_cast<WORD>(newCaret);
    selection->lastLength = length;
    selection->box = overlay;
}

static bool ReplaceChatSelection(void* overlay, char* buffer, DWORD& length,
    const char* insertion, DWORD insertionLength)
{
    if (!overlay || !buffer || length > kChatTextCapacity)
        return false;

    SelectionState* selection = GetSelectionState(overlay);
    if (!selection)
        return false;

    WORD first = 0, last = 0;
    ChatSelectionBounds(overlay, selection, length, first, last);
    const DWORD prefixLength = first;
    const DWORD suffixLength = length - last;
    const DWORD available = kChatTextCapacity > prefixLength + suffixLength
        ? kChatTextCapacity - prefixLength - suffixLength : 0;
    const DWORD copyInsertion = (std::min)(insertionLength, available);

    char replacement[kChatTextCapacity + 1] = {};
    DWORD out = 0;
    if (prefixLength)
    {
        memcpy(replacement, buffer, prefixLength);
        out += prefixLength;
    }
    if (copyInsertion)
    {
        memcpy(replacement + out, insertion, copyInsertion);
        out += copyInsertion;
    }
    if (suffixLength && out < kChatTextCapacity)
    {
        const DWORD copySuffix = (std::min)(suffixLength, kChatTextCapacity - out);
        memcpy(replacement + out, buffer + last, copySuffix);
        out += copySuffix;
    }
    replacement[out] = '\0';
    memcpy(buffer, replacement, out + 1);
    length = out;

    const DWORD newCaret = prefixLength + copyInsertion;
    *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) = newCaret;
    ResetChatSelection(selection, overlay, newCaret, out);
    return true;
}

static DWORD FilterChatClipboardText(char* text, DWORD length)
{
    DWORD outputLength = 0;
    for (DWORD i = 0; i < length && outputLength < kChatTextCapacity; ++i)
    {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (IsAllowedChar(6, ch))
            text[outputLength++] = static_cast<char>(ch);
    }
    text[outputLength] = '\0';
    return outputLength;
}

static bool HandleChatInput(void* overlay, char* buffer, DWORD length)
{
    const BYTE mode = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x734, 1))
        ? *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(overlay) + 0x734) : 0xFF;
    const DWORD nativeLength = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x754, sizeof(DWORD)))
        ? *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x754) : 0xFFFFFFFFu;
    const DWORD nativeCaret = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x748, sizeof(DWORD)))
        ? *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) : 0xFFFFFFFFu;

    if (!overlay || !buffer)
        return false;
    if (mode != 6)
    {
        return false;
    }
    if (length > kChatTextCapacity)
    {
        return false;
    }
    buffer[length] = '\0';

    DWORD caret = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748);
    caret = (std::min<DWORD>)(caret, length);
    *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) = caret;

    SelectionState* selection = GetSelectionState(overlay);
    if (!selection)
        return false;
    if (selection->lastCaret != caret || selection->lastLength != length)
        ResetChatSelection(selection, overlay, caret, length);

    const DWORD manager = KeyboardManager();
    if (!manager)
        return false;

    ReleaseShortcutLatches();

    if (g_chatNavigationRepeat.active &&
        !NavigationKeyPhysicallyDown(manager, g_chatNavigationRepeat.key))
        g_chatNavigationRepeat = {};

    const bool ctrl = CtrlDown(manager);
    const bool shift = ShiftDown(manager);
    const bool alt = AltDown(manager);
    const WORD currentKey = CurrentKey(manager);
    WORD key = FindPressedEditKey(manager);
    if (!key && currentKey != 0 && currentKey != 0xFFFF &&
        currentKey <= 0x00F6 && IsDown(manager, currentKey))
        key = currentKey;

    WORD selFirst = 0, selLast = 0;
    ChatSelectionBounds(overlay, selection, length, selFirst, selLast);
    const bool hasSelection = selection->active && selFirst != selLast;
    if (!key)
        return false;

    if (key == 0x1C || key == 0x01)
    {
        ResetChatSelection(selection, overlay, caret, length);
        return false;
    }

    if (key == DIK_SPACE && !ctrl && !alt)
    {
        if (!ClaimShortcutKey(DIK_SPACE))
        {
            Consume(manager, DIK_SPACE);
            return true;
        }
        const char space = ' ';
        const bool inserted = ReplaceChatSelection(overlay, buffer, length, &space, 1);
        Consume(manager, DIK_SPACE);
        return true;
    }

    if (ctrl && !alt && key == DIK_A)
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        selection->box = overlay;
        selection->anchor = 0;
        selection->active = length != 0;
        selection->lastCaret = static_cast<WORD>(length);
        selection->lastLength = length;
        *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) = length;
        Consume(manager, key);

        return true;
    }

    if (!alt && ((ctrl && key == DIK_C) || (ctrl && key == DIK_INSERT)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        const bool copied = hasSelection && SetClipboardAnsi(buffer + selFirst, selLast - selFirst);
        Consume(manager, key);

        return true;
    }

    if (!alt && ((ctrl && key == DIK_X) || (shift && key == DIK_DELETE)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        bool cut = false;
        if (hasSelection && SetClipboardAnsi(buffer + selFirst, selLast - selFirst))
            cut = ReplaceChatSelection(overlay, buffer, length, "", 0);
        Consume(manager, key);

        return true;
    }

    if (!alt && ((ctrl && key == DIK_V) || (shift && key == DIK_INSERT)))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        char clipboard[kClipboardCapacity + 1] = {};
        const int clipboardLength = ReadClipboardAnsi(clipboard, sizeof(clipboard));
        DWORD filteredLength = 0;
        bool pasted = false;
        if (clipboardLength > 0)
        {
            filteredLength = FilterChatClipboardText(clipboard, static_cast<DWORD>(clipboardLength));
            pasted = ReplaceChatSelection(overlay, buffer, length, clipboard, filteredLength);
        }
        Consume(manager, key);

        return true;
    }

    const bool isLeft = key == DIK_LEFT || key == DIK_NUMPAD4;
    const bool isRight = key == DIK_RIGHT || key == DIK_NUMPAD5;
    if (shift && (isLeft || isRight || key == DIK_HOME || key == DIK_END))
    {
        if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
        DWORD next = caret;
        if (key == DIK_HOME) next = 0;
        else if (key == DIK_END) next = length;
        else if (isLeft) next = ctrl ? PreviousWord(buffer, static_cast<WORD>(caret)) : (caret > 0 ? caret - 1 : 0);
        else next = ctrl ? NextWord(buffer, length, static_cast<WORD>(caret)) : (std::min<DWORD>)(length, caret + 1);
        const bool begin = !selection->active;
        BeginOrUpdateChatSelection(overlay, selection, length, next, begin);
        Consume(manager, key);

        return true;
    }

    if (!shift && (isLeft || isRight || key == DIK_HOME || key == DIK_END))
    {
        if (!ClaimChatNavigationRepeat(overlay, manager, key))
        {
            Consume(manager, key);
            return true;
        }

        DWORD next = caret;
        if (hasSelection)
        {
            next = (isRight || key == DIK_END) ? selLast : selFirst;
        }
        else if (key == DIK_HOME)
        {
            next = 0;
        }
        else if (key == DIK_END)
        {
            next = length;
        }
        else if (isLeft)
        {
            next = ctrl ? PreviousWord(buffer, static_cast<WORD>(caret))
                : (caret > 0 ? caret - 1 : 0);
        }
        else
        {
            next = ctrl ? NextWord(buffer, length, static_cast<WORD>(caret))
                : (std::min<DWORD>)(length, caret + 1);
        }

        *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) = next;
        ResetChatSelection(selection, overlay, next, length);
        Consume(manager, key);
        return true;
    }

    if (key == DIK_BACKSPACE || key == DIK_DELETE)
    {
        if (hasSelection)
        {
            if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
            const bool deleted = ReplaceChatSelection(overlay, buffer, length, "", 0);
            Consume(manager, key);

            return true;
        }
        if (ctrl && !alt)
        {
            WORD first = static_cast<WORD>(caret), last = static_cast<WORD>(caret);
            if (key == DIK_BACKSPACE) first = PreviousWord(buffer, static_cast<WORD>(caret));
            else last = NextWord(buffer, length, static_cast<WORD>(caret));
            if (first != last)
            {
                if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
                selection->anchor = first;
                selection->active = true;
                selection->lastCaret = static_cast<WORD>(caret);
                selection->lastLength = length;
                const bool deleted = ReplaceChatSelection(overlay, buffer, length, "", 0);
                Consume(manager, key);

                return true;
            }
        }
        return false;
    }

    if (hasSelection && !ctrl && !alt)
    {
        const WORD ascii = CurrentAscii(manager);
        if (ascii != 0xFFFF && ascii <= 0xFF && IsAllowedChar(6, static_cast<unsigned char>(ascii)))
        {
            if (!ClaimShortcutKey(key)) { Consume(manager, key); return true; }
            const char ch = static_cast<char>(ascii);
            const bool replaced = ReplaceChatSelection(overlay, buffer, length, &ch, 1);
            Consume(manager, key);

            return true;
        }
    }

    return false;
}

static void DrawChatSelectionBackground(void* overlay, const DWORD* drawArgs)
{
    const BYTE mode = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x734, 1))
        ? *reinterpret_cast<BYTE*>(reinterpret_cast<BYTE*>(overlay) + 0x734) : 0xFF;
    const DWORD nativeLength = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x754, sizeof(DWORD)))
        ? *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x754) : 0xFFFFFFFFu;
    const DWORD nativeCaret = (overlay && !IsBadReadPtr(
        reinterpret_cast<BYTE*>(overlay) + 0x748, sizeof(DWORD)))
        ? *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748) : 0xFFFFFFFFu;

    if (!overlay || !drawArgs)
        return;

    if (mode != 6)
        return;

    SelectionState* selection = FindSelectionState(overlay);
    if (!selection || !selection->active)
        return;

    const DWORD length = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x74C + 8);
    const DWORD caretRaw = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(overlay) + 0x748);
    if (length == 0 || length > kChatTextCapacity || caretRaw > length)
        return;
    if (selection->lastLength != length || selection->lastCaret != caretRaw)
    {
        ResetChatSelection(selection, overlay, caretRaw, length);
        return;
    }

    WORD first = 0, last = 0;
    ChatSelectionBounds(overlay, selection, length, first, last);
    if (first >= last)
        return;

    const char* renderedText = reinterpret_cast<const char*>(drawArgs[2]);
    const DWORD renderedLength = BoundedTextLength(renderedText, kChatTextCapacity + 1);
    if (!renderedText || renderedLength != length)
        return;

    char prefix[kChatTextCapacity + 1] = {};
    char selected[kChatTextCapacity + 1] = {};
    if (first)
        memcpy(prefix, renderedText, first);
    memcpy(selected, renderedText + first, last - first);
    prefix[first] = '\0';
    selected[last - first] = '\0';

    const float textX = *reinterpret_cast<const float*>(&drawArgs[0]);
    const float textY = *reinterpret_cast<const float*>(&drawArgs[1]);
    const float rawScale = *reinterpret_cast<const float*>(&drawArgs[4]);
    const float textScale = (rawScale > 0.01f && rawScale < 100.0f) ? rawScale : 1.0f;
    const DWORD renderer = NativeRenderer();
    const BYTE rendererFlag = NativeRendererFlag(renderer);
    if (!renderer || rendererFlag != 1)
        return;

    const float prefixWidth = MeasureNativeTextWidth(prefix);
    const float selectedWidth = MeasureNativeTextWidth(selected);
    const float fontHeight = NativeInputFontHeight();
    if (!(selectedWidth > 0.0f && selectedWidth < 100000.0f) ||
        !(fontHeight > 0.0f && fontHeight < 1000.0f))
        return;

    const float x1 = textX + prefixWidth * textScale;
    const float x2 = x1 + selectedWidth * textScale;
    const float y1 = textY - 2.f;
    const float y2 = y1 + 4.f + fontHeight * textScale;
    if (!(x2 > x1 && y2 > y1))
        return;

    DrawSelectionQuad(x1, y1, x2, y2);
}

static void __declspec(naked) ChatInputPrimaryHook()
{
    __asm
    {
        pushfd
        pushad
        mov eax, [esp + 4]
        lea edx, [esp + 36]  

        mov ecx, [eax + 0x754]
        push ecx
        push edx
        push eax
        call HandleChatInput
        add esp, 12
        mov [esp + 28], eax    
        popad
        popfd
        test eax, eax
        jnz handled

        mov eax, [0x78D5F4]
        mov ecx, 0x490E60
        call ecx
        push 0x5B4979
        ret

    handled:
        push 0x5B49BF
        ret
    }
}

static void __declspec(naked) ChatInputSecondaryHook()
{
    __asm
    {
        pushfd
        pushad
        mov eax, [esp + 4]
        lea edx, [esp + 36]

        mov ecx, [eax + 0x754]
        push ecx
        push edx
        push eax
        call HandleChatInput
        add esp, 12
        mov [esp + 28], eax
        popad
        popfd
        test eax, eax
        jnz handled

        mov eax, [0x78D5F4]
        mov ecx, 0x490E60
        call ecx
        push 0x5B5121
        ret

    handled:
        push 0x5B5167
        ret
    }
}

static void __declspec(naked) ChatSelectionDrawHook()
{
    __asm
    {
        pushfd
        pushad
        mov eax, [esp + 8] 
        mov eax, [eax + 0x5E]     
        lea edx, [esp + 36]      
        push edx
        push eax
        call DrawChatSelectionBackground
        add esp, 8
        popad
        popfd

        mov ecx, 0x5F0F30
        call ecx
        push 0x5B607A
        ret
    }
}

static void __declspec(naked) InputBoxTextEditHook()
{
    __asm
    {
        pushfd
        pushad

        push edx
        push eax
        call HandleInputBox
        add esp, 8
        popad
        popfd

        push ebx
        push ecx
        push esi
        push edi
        push ebp
        push 0x4AA5C5
        ret
    }
}

static void __declspec(naked) InputBoxSelectionDrawHook()
{
    __asm
    {
        pushfd
        pushad

        mov eax, [esp + 4]
        lea edx, [esp + 36]
        push edx
        push eax
        call DrawSelectionBackground
        add esp, 8
        popad
        popfd

        mov ecx, 0x5F0F30
        call ecx
        push 0x4AA29F
        ret
    }
}

static void InputBoxTextEdit()
{
    injector::MakeJMP(0x4AA5C0, InputBoxTextEditHook, true);
    injector::MakeJMP(0x4AA29A, InputBoxSelectionDrawHook, true);
    injector::MakeJMP(0x5B4974, ChatInputPrimaryHook, true);
    injector::MakeJMP(0x5B511C, ChatInputSecondaryHook, true);
    injector::MakeJMP(0x5B6075, ChatSelectionDrawHook, true);
}