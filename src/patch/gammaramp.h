#include <d3d9.h>
#include <d3dcompiler.h>
#include <cstdint>

constexpr DWORD kGammaWrapperGlobal = 0x7CF6FC;
constexpr size_t kRampBytes = 0x600;
constexpr size_t kWrapperVtableEntries = 32; // wrapper uses entries through byte offset +0x78
constexpr size_t kD3D9VtableEntries = 17;    // IDirect3D9::CreateDevice is slot 16
constexpr size_t kD3D9ExVtableEntries = 22; // IDirect3D9Ex::CreateDeviceEx is slot 20
constexpr size_t kDeviceVtableEntries = 119; // IDirect3DDevice9::Reset/Present are slots 16/17
constexpr size_t kDeviceCreateAdditionalSwapChainSlot = 13;
constexpr size_t kDeviceGetSwapChainSlot = 14;
constexpr size_t kDeviceResetSlot = 16;
constexpr size_t kDevicePresentSlot = 17;
constexpr size_t kDeviceSetGammaRampSlot = 21; // IDirect3DDevice9::SetGammaRamp
constexpr size_t kDeviceEndSceneSlot = 42;
constexpr size_t kMaxTrackedAdditionalSwapChains = 16;

struct GameGammaRamp
{
    WORD red[256];
    WORD green[256];
    WORD blue[256];
};

constexpr D3DGAMMARAMP MakeNeutralHardwareGammaRamp()
{
    D3DGAMMARAMP ramp{};
    for (unsigned i = 0; i < 256; ++i)
    {
        const WORD value = static_cast<WORD>(i * 257u);
        ramp.red[i] = value;
        ramp.green[i] = value;
        ramp.blue[i] = value;
    }
    return ramp;
}
inline constexpr D3DGAMMARAMP kNeutralHardwareGammaRamp = MakeNeutralHardwareGammaRamp();

struct QuadVertex
{
    float x, y, z, rhw;
    float u, v;
};

using LoadLibraryAFn = HMODULE(WINAPI*)(LPCSTR);
using Direct3DCreate9Fn = IDirect3D9*(WINAPI*)(UINT);
using QueryInterfaceFn = HRESULT(STDMETHODCALLTYPE*)(IUnknown*, REFIID, void**);
using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND,
    DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
using CreateDeviceExFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9Ex*, UINT, D3DDEVTYPE, HWND,
    DWORD, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*, IDirect3DDevice9Ex**);
using CreateAdditionalSwapChainFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9**);
using GetSwapChainFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, IDirect3DSwapChain9**);
using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using EndSceneFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*);
using SetGammaRampFn = void(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, DWORD, const D3DGAMMARAMP*);
using SwapChainPresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
using D3DCompileFn = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*,
    ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

inline bool IsIDirect3D9ExIid(REFIID iid)
{
    // IID_IDirect3D9Ex = {02177241-69FC-400C-8FF1-93A44DF6861D}.
    // Keep it local so the patch does not need an additional dxguid.lib dependency.
    static const GUID kIidDirect3D9Ex = {
        0x02177241, 0x69FC, 0x400C, { 0x8F, 0xF1, 0x93, 0xA4, 0x4D, 0xF6, 0x86, 0x1D }
    };
    return memcmp(&iid, &kIidDirect3D9Ex, sizeof(GUID)) == 0;
}

inline std::atomic<bool> g_enabled{ true };
inline std::atomic<bool> g_latestRampReady{ false };
inline std::atomic<bool> g_usableGameGammaRampReady{ false };
inline std::atomic<unsigned long long> g_rampRevision{ 0 };
inline std::atomic<bool> g_hardwareGammaNeutralized{ false };
inline SRWLOCK g_rampLock = SRWLOCK_INIT;
inline SRWLOCK g_hardwareGammaRestoreLock = SRWLOCK_INIT;
inline D3DGAMMARAMP g_lastHardwareGammaRamp{};
inline UINT g_lastHardwareGammaSwapChain = 0;
inline DWORD g_lastHardwareGammaFlags = 0;
inline std::atomic<bool> g_lastHardwareGammaRampReady{ false };
inline GameGammaRamp g_latestRamp{};

// The F5 TGA writer at 0x631010 reads three 256-byte lookup tables from the
// current video-mode object (+0x90, +0x190, +0x290). Those tables are native
// screenshot gamma transforms. When the current backbuffer already contains
// the CrashPatch shader result, the TGA writer must not apply them again.
constexpr DWORD kScreenshotWriterAddress = 0x00631010;
constexpr size_t kScreenshotWriterPrologueSize = 5;
constexpr DWORD kScreenshotGammaTablesOffset = 0x90;
constexpr size_t kScreenshotGammaTablesSize = 0x300;
inline BYTE g_screenshotWriterOriginalBytes[kScreenshotWriterPrologueSize]{};
inline BYTE* g_screenshotWriterTarget = nullptr;
inline BYTE* g_screenshotWriterTrampoline = nullptr;
inline std::atomic<bool> g_screenshotWriterHookInstalled{ false };

struct ScreenshotGammaLutState
{
    uintptr_t videoMode = 0;
    BYTE originalTables[kScreenshotGammaTablesSize]{};
    unsigned int depth = 0;
    bool active = false;
};
inline thread_local ScreenshotGammaLutState g_screenshotGammaLutState{};

// LoadLibraryA interception is installed from DllMain, before Crashday
// calls LoadLibraryA("...\\dx9.dll") and then dx9_init.
inline void** g_gameLoadLibrarySlot = nullptr;
inline LoadLibraryAFn g_originalLoadLibraryA = nullptr;

inline HMODULE g_dx9Module = nullptr;

// dx9.dll imports Direct3DCreate9 directly. Its IAT entry is replaced as
// soon as LoadLibraryA returns, before the game calls dx9_init.
inline void** g_dx9Create9Slot = nullptr;
inline Direct3DCreate9Fn g_originalDirect3DCreate9 = nullptr;

// Intercept the system Direct3DCreate9 export before dx9.dll is loaded.
inline BYTE* g_d3d9Create9Target = nullptr;
inline BYTE g_d3d9Create9OriginalBytes[8]{};
inline size_t g_d3d9Create9PatchLength = 0;
inline void* g_d3d9Create9Trampoline = nullptr;
inline std::atomic<bool> g_d3d9Create9EntryHooked{ false };

// Patch the shared native IDirect3D9 CreateDevice slot in place.
inline IDirect3D9* g_factoryObject = nullptr;
inline void** g_factoryCreateDeviceSlot = nullptr;
inline std::atomic<bool> g_factoryCreateDeviceSlotHooked{ false };
inline CreateDeviceFn g_originalCreateDevice = nullptr;
// Keep the shared factory CreateDevice slot hooked after the first device.
// Support both legacy IDirect3D9::CreateDevice and IDirect3D9Ex creation paths.
inline void* g_factoryExOriginalVtable = nullptr;
inline void* g_factoryExVtable[kD3D9ExVtableEntries]{};
inline QueryInterfaceFn g_originalFactoryExQueryInterface = nullptr;
inline CreateDeviceFn g_originalFactoryExCreateDevice = nullptr;
inline CreateDeviceExFn g_originalCreateDeviceEx = nullptr;

inline IDirect3DDevice9* g_device = nullptr;
inline void* g_deviceOriginalVtable = nullptr;
inline void* g_deviceVtable[kDeviceVtableEntries]{};
inline void** g_deviceCreateAdditionalSwapChainSlot = nullptr;
inline void** g_deviceGetSwapChainSlot = nullptr;
inline void** g_deviceResetSlot = nullptr;
inline void** g_devicePresentSlot = nullptr;
inline void** g_deviceSetGammaRampSlot = nullptr;
inline void** g_deviceEndSceneSlot = nullptr;
inline CreateAdditionalSwapChainFn g_originalCreateAdditionalSwapChain = nullptr;
inline GetSwapChainFn g_originalGetSwapChain = nullptr;
inline ResetFn g_originalReset = nullptr;
inline PresentFn g_originalPresent = nullptr;
inline SetGammaRampFn g_originalSetGammaRamp = nullptr;
inline EndSceneFn g_originalEndScene = nullptr;
// Recheck tracked device method slots during periodic maintenance.
// The existing CrashPatch maintenance loop runs at approximately 10 ms.
inline SRWLOCK g_deviceHookRepairLock = SRWLOCK_INIT;
// The device, gamma shader, ramp texture and frame texture are shared by
// Present/Reset callbacks. Serialize their lifetime and use across threads.
inline SRWLOCK g_gammaRenderLock = SRWLOCK_INIT;
inline thread_local unsigned int g_gammaRenderLockDepth = 0;
inline std::atomic<bool> g_gammaResetInProgress{ false };

// Track the default and every additional swap chain returned by the device.
// Each additional record holds one COM reference until Reset/shutdown so
// that its Present slot can be safely restored before the object is freed.
struct AdditionalSwapChainHook
{
    IDirect3DSwapChain9* object = nullptr;
    void** presentSlot = nullptr;
    SwapChainPresentFn originalPresent = nullptr;
    bool ownsSlotPatch = false;
};
inline IDirect3DSwapChain9* g_defaultSwapChain = nullptr;
inline void** g_swapChainPresentSlot = nullptr;
inline SwapChainPresentFn g_originalSwapChainPresent = nullptr;
inline AdditionalSwapChainHook g_additionalSwapChains[kMaxTrackedAdditionalSwapChains]{};
inline size_t g_additionalSwapChainCount = 0;
inline thread_local bool g_insideGammaPresent = false;

// SRW locks are not recursive. D3D callbacks can re-enter through a swap-chain
// Present/Reset path on the same thread, so track nesting per thread and only
// acquire the underlying lock at the outermost level.
struct GammaRenderGuard
{
    GammaRenderGuard()
    {
        if (g_gammaRenderLockDepth++ == 0)
            AcquireSRWLockExclusive(&g_gammaRenderLock);
    }

    ~GammaRenderGuard()
    {
        if (g_gammaRenderLockDepth && --g_gammaRenderLockDepth == 0)
            ReleaseSRWLockExclusive(&g_gammaRenderLock);
    }

    GammaRenderGuard(const GammaRenderGuard&) = delete;
    GammaRenderGuard& operator=(const GammaRenderGuard&) = delete;
};

inline void* g_wrapperObject = nullptr;
inline void* g_wrapperOriginalVtable = nullptr;
inline void* g_wrapperVtable[kWrapperVtableEntries]{};
inline void* g_originalGammaSetter = nullptr;

inline IDirect3DPixelShader9* g_gammaShader = nullptr;
inline IDirect3DTexture9* g_rampTexture = nullptr;
inline IDirect3DTexture9* g_frameTexture = nullptr;
inline IDirect3DSurface9* g_frameSurface = nullptr;
inline UINT g_frameWidth = 0;
inline UINT g_frameHeight = 0;
inline D3DFORMAT g_frameFormat = D3DFMT_UNKNOWN;
inline unsigned long long g_uploadedRampRevision = 0;
inline HMODULE g_compilerModule = nullptr;

inline bool IsReadableRange(const void* address, size_t size);
inline IDirect3D9* WINAPI HookDirect3DCreate9(UINT sdkVersion);

inline bool IsReadableRange(const void* address, size_t size)
{
    if (!address || size == 0)
        return false;

    const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
    if (size > static_cast<size_t>(UINTPTR_MAX - begin))
        return false;
    const uintptr_t end = begin + size;

    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(address, &mbi, sizeof(mbi)))
        return false;

    const uintptr_t regionBegin = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    if (mbi.RegionSize > static_cast<SIZE_T>(UINTPTR_MAX - regionBegin))
        return false;
    const uintptr_t regionEnd = regionBegin + mbi.RegionSize;
    if (mbi.State != MEM_COMMIT || begin < regionBegin || end > regionEnd ||
        (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
        return false;

    const DWORD protection = mbi.Protect & 0xFF;
    return protection == PAGE_READONLY || protection == PAGE_READWRITE ||
        protection == PAGE_WRITECOPY || protection == PAGE_EXECUTE_READ ||
        protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
}

// Called around the native sub_631010 TGA writer. The function's machine code
// uses all three byte LUTs at videoMode + 0x90, +0x190 and +0x290. Replace
// those LUTs with identity while the CrashPatch game curve is active. The
// writer reads a backbuffer through the DX9 wrapper and then performs its own
// CPU-side LUT conversion, so retaining the native LUT here applies gamma a
// second time. Native curves are restored immediately after the TGA writer.
inline void __cdecl BeginScreenshotGammaLutBypass(void* videoMode)
{
    ScreenshotGammaLutState& state = g_screenshotGammaLutState;
    if (state.depth++ != 0)
        return;

    state.active = false;
    state.videoMode = 0;

    // The F5 input callback may run after the scene's EndScene but before
    // Present. Do not gate this bypass on a per-frame flag: the screenshot
    // reader obtains the current image through the wrapper, and the native
    // TGA conversion would otherwise apply these same game LUTs a second time.
    // Scope the identity LUT strictly to this writer invocation; the original
    // tables are restored immediately after it returns.
    if (!videoMode ||
        !g_enabled.load(std::memory_order_acquire) ||
        !g_usableGameGammaRampReady.load(std::memory_order_acquire))
        return;

    BYTE* tables = reinterpret_cast<BYTE*>(videoMode) + kScreenshotGammaTablesOffset;
    if (!IsReadableRange(tables, kScreenshotGammaTablesSize))
        return;

    memcpy(state.originalTables, tables, kScreenshotGammaTablesSize);
    state.videoMode = reinterpret_cast<uintptr_t>(videoMode);

    // The three 256-byte LUTs are contiguous in the native video-mode object.
    for (unsigned channel = 0; channel < 3; ++channel)
    {
        BYTE* table = tables + channel * 0x100;
        for (unsigned value = 0; value < 256; ++value)
            table[value] = static_cast<BYTE>(value);
    }

    state.active = true;
}

inline void __cdecl EndScreenshotGammaLutBypass()
{
    ScreenshotGammaLutState& state = g_screenshotGammaLutState;
    if (state.depth == 0)
        return;
    if (--state.depth != 0)
        return;

    if (state.active && state.videoMode)
    {
        BYTE* tables = reinterpret_cast<BYTE*>(state.videoMode) + kScreenshotGammaTablesOffset;
        if (IsReadableRange(tables, kScreenshotGammaTablesSize))
            memcpy(tables, state.originalTables, kScreenshotGammaTablesSize);
    }

    state.active = false;
    state.videoMode = 0;
}

#if defined(_M_IX86)
__declspec(naked) void ScreenshotGammaLutBypassHook()
{
    __asm
    {
        // Crashday calls sub_631010 with EAX=videoMode and EDX=filename.
        // Preserve its custom register ABI around the C++ scope helpers.
        pushad
        push eax
        call BeginScreenshotGammaLutBypass
        add esp, 4
        popad

        // The trampoline replays the five verified one-byte PUSH instructions
        // replaced at the native function entry, then jumps to 0x631015.
        call dword ptr [g_screenshotWriterTrampoline]

        // Preserve the original EAX return value while restoring the native LUTs.
        pushad
        call EndScreenshotGammaLutBypass
        popad
        ret
    }
}
#else
inline void ScreenshotGammaLutBypassHook() {}
#endif

inline bool InstallScreenshotGammaLutBypassHook()
{
#if !defined(_M_IX86)
    return false;
#else
    if (g_screenshotWriterHookInstalled.load(std::memory_order_acquire))
        return true;

    auto* target = reinterpret_cast<BYTE*>(static_cast<uintptr_t>(kScreenshotWriterAddress));
    static constexpr BYTE expectedPrologue[kScreenshotWriterPrologueSize] =
        { 0x53, 0x51, 0x56, 0x57, 0x55 }; // push ebx/ecx/esi/edi/ebp
    if (!IsReadableRange(target, sizeof(expectedPrologue)) ||
        memcmp(target, expectedPrologue, sizeof(expectedPrologue)) != 0)
        return false;

    BYTE* trampoline = static_cast<BYTE*>(VirtualAlloc(nullptr, 10,
        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!trampoline)
        return false;

    memcpy(trampoline, expectedPrologue, sizeof(expectedPrologue));
    trampoline[5] = 0xE9;
    const uint32_t trampolineBackDelta = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(target + sizeof(expectedPrologue)) -
        reinterpret_cast<uintptr_t>(trampoline + 10));
    memcpy(trampoline + 6, &trampolineBackDelta, sizeof(trampolineBackDelta));
    FlushInstructionCache(GetCurrentProcess(), trampoline, 10);

    DWORD oldProtection = 0;
    if (!VirtualProtect(target, sizeof(expectedPrologue), PAGE_EXECUTE_READWRITE, &oldProtection))
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }

    memcpy(g_screenshotWriterOriginalBytes, target, sizeof(expectedPrologue));
    g_screenshotWriterTarget = target;
    g_screenshotWriterTrampoline = trampoline;

    BYTE patch[kScreenshotWriterPrologueSize]{};
    patch[0] = 0xE9;
    const uint32_t hookDelta = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(&ScreenshotGammaLutBypassHook) -
        reinterpret_cast<uintptr_t>(target + sizeof(patch)));
    memcpy(patch + 1, &hookDelta, sizeof(hookDelta));
    memcpy(target, patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), target, sizeof(patch));

    const bool patchVerified = memcmp(target, patch, sizeof(patch)) == 0;
    if (!patchVerified)
    {
        memcpy(target, expectedPrologue, sizeof(expectedPrologue));
        FlushInstructionCache(GetCurrentProcess(), target, sizeof(expectedPrologue));
        DWORD ignored = 0;
        VirtualProtect(target, sizeof(expectedPrologue), oldProtection, &ignored);
        VirtualFree(trampoline, 0, MEM_RELEASE);
        g_screenshotWriterTarget = nullptr;
        g_screenshotWriterTrampoline = nullptr;
        memset(g_screenshotWriterOriginalBytes, 0, sizeof(g_screenshotWriterOriginalBytes));
        return false;
    }

    DWORD ignored = 0;
    VirtualProtect(target, sizeof(expectedPrologue), oldProtection, &ignored);
    g_screenshotWriterHookInstalled.store(true, std::memory_order_release);
    return true;
#endif
}

inline void RestoreScreenshotGammaLutBypassHook()
{
#if defined(_M_IX86)
    if (!g_screenshotWriterHookInstalled.load(std::memory_order_acquire) ||
        !g_screenshotWriterTarget || !g_screenshotWriterTrampoline)
        return;

    BYTE expectedPatch[kScreenshotWriterPrologueSize]{};
    expectedPatch[0] = 0xE9;
    const uint32_t hookDelta = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(&ScreenshotGammaLutBypassHook) -
        reinterpret_cast<uintptr_t>(g_screenshotWriterTarget + sizeof(expectedPatch)));
    memcpy(expectedPatch + 1, &hookDelta, sizeof(hookDelta));

    DWORD oldProtection = 0;
    if (!VirtualProtect(g_screenshotWriterTarget, sizeof(expectedPatch), PAGE_EXECUTE_READWRITE, &oldProtection))
        return;

    bool restored = false;
    if (memcmp(g_screenshotWriterTarget, expectedPatch, sizeof(expectedPatch)) == 0)
    {
        memcpy(g_screenshotWriterTarget, g_screenshotWriterOriginalBytes,
            sizeof(g_screenshotWriterOriginalBytes));
        FlushInstructionCache(GetCurrentProcess(), g_screenshotWriterTarget,
            sizeof(g_screenshotWriterOriginalBytes));
        restored = true;
    }

    DWORD ignored = 0;
    VirtualProtect(g_screenshotWriterTarget, sizeof(expectedPatch), oldProtection, &ignored);

    if (restored)
    {
        VirtualFree(g_screenshotWriterTrampoline, 0, MEM_RELEASE);
        g_screenshotWriterTrampoline = nullptr;
        g_screenshotWriterHookInstalled.store(false, std::memory_order_release);
        g_screenshotWriterTarget = nullptr;
        memset(g_screenshotWriterOriginalBytes, 0, sizeof(g_screenshotWriterOriginalBytes));
    }
#endif
}

inline bool SwapObjectVtable(void* object, void** replacement, void** expected = nullptr)
{
    if (!IsReadableRange(object, sizeof(void*)))
        return false;

    auto** vtablePointer = reinterpret_cast<void***>(object);
    DWORD oldProtection = 0;
    if (!VirtualProtect(vtablePointer, sizeof(void*), PAGE_READWRITE, &oldProtection))
        return false;

    void* previous = InterlockedCompareExchangePointer(
        reinterpret_cast<PVOID volatile*>(vtablePointer), replacement, expected);

    DWORD ignored = 0;
    VirtualProtect(vtablePointer, sizeof(void*), oldProtection, &ignored);
    return previous == expected;
}

inline void** FindImportSlot(HMODULE module, const char* importedDll, const char* functionName)
{
    if (!module || !importedDll || !functionName)
        return nullptr;

    auto* base = reinterpret_cast<BYTE*>(module);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!IsReadableRange(dos, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0)
        return nullptr;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (!IsReadableRange(nt, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        return nullptr;

    const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!directory.VirtualAddress || directory.Size < sizeof(IMAGE_IMPORT_DESCRIPTOR))
        return nullptr;

    auto* imports = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + directory.VirtualAddress);
    const size_t count = directory.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);
    if (!IsReadableRange(imports, count * sizeof(IMAGE_IMPORT_DESCRIPTOR)))
        return nullptr;

    for (size_t i = 0; i < count && imports[i].Name; ++i)
    {
        const char* dllName = reinterpret_cast<const char*>(base + imports[i].Name);
        if (!IsReadableRange(dllName, 2))
            continue;
        // Import strings reside in the mapped image; bound the scan to keep
        // malformed descriptors from walking outside committed memory.
        size_t dllLength = 0;
        while (dllLength < 128 && IsReadableRange(dllName + dllLength, 1) && dllName[dllLength])
            ++dllLength;
        if (dllLength == 128 || _stricmp(dllName, importedDll) != 0)
            continue;

        if (!imports[i].FirstThunk)
            continue;

        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + imports[i].FirstThunk);
        if (imports[i].OriginalFirstThunk)
        {
            // Normal PE case: OriginalFirstThunk preserves import names.
            auto* names = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + imports[i].OriginalFirstThunk);
            for (size_t thunk = 0; thunk < 4096; ++thunk, ++names, ++iat)
            {
                if (!IsReadableRange(names, sizeof(*names)) || !IsReadableRange(iat, sizeof(*iat)))
                    return nullptr;
                if (!names->u1.AddressOfData)
                    break;
                if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal))
                    continue;

                auto* byName = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
                if (!IsReadableRange(byName, sizeof(WORD) + 1))
                    continue;
                const char* importedName = reinterpret_cast<const char*>(byName->Name);
                size_t nameLength = 0;
                while (nameLength < 256 && IsReadableRange(importedName + nameLength, 1) && importedName[nameLength])
                    ++nameLength;
                if (nameLength == 256)
                    continue;
                if (strcmp(importedName, functionName) == 0)
                    return reinterpret_cast<void**>(&iat->u1.Function);
            }
        }
        else
        {
            // Some packed DLLs (including the supplied dx9.dll) omit
            // OriginalFirstThunk. Their IAT is already resolved by the
            // loader, so match the target export address instead.
            HMODULE importedModule = GetModuleHandleA(importedDll);
            FARPROC target = importedModule ? GetProcAddress(importedModule, functionName) : nullptr;
            if (!target)
                continue;

            const DWORD targetAddress = static_cast<DWORD>(reinterpret_cast<uintptr_t>(target));
            for (size_t thunk = 0; thunk < 4096; ++thunk, ++iat)
            {
                if (!IsReadableRange(iat, sizeof(*iat)))
                    return nullptr;
                if (!iat->u1.Function)
                    break;
                if (iat->u1.Function == targetAddress)
                    return reinterpret_cast<void**>(&iat->u1.Function);
            }
        }
    }
    return nullptr;
}

inline bool ReplaceImportSlot(void** slot, void* replacement, void** previous)
{
    if (!slot || !IsReadableRange(slot, sizeof(void*)))
        return false;

    DWORD oldProtection = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtection))
        return false;

    void* current = *slot;
    bool replaced = false;
    if (current != replacement)
    {
        void* observed = InterlockedCompareExchangePointer(
            reinterpret_cast<PVOID volatile*>(slot), replacement, current);
        replaced = observed == current;
        if (previous)
            *previous = observed;
    }
    else
    {
        replaced = true;
        if (previous)
            *previous = current;
    }

    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtection, &ignored);
    return replaced;
}

inline bool CompareExchangeVtableEntry(void** slot, void* expected, void* replacement)
{
    if (!slot || !IsReadableRange(slot, sizeof(void*)))
        return false;
    DWORD oldProtection = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtection))
        return false;
    void* previous = InterlockedCompareExchangePointer(
        reinterpret_cast<PVOID volatile*>(slot), replacement, expected);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtection, &ignored);
    return previous == expected;
}

inline bool IsDx9ModuleName(const char* path)
{
    if (!path || !*path)
        return false;
    const char* base = strrchr(path, '\\');
    const char* slash = strrchr(path, '/');
    if (!base || (slash && slash > base))
        base = slash;
    base = base ? base + 1 : path;
    return _stricmp(base, "dx9.dll") == 0 || _stricmp(base, "dx9") == 0;
}

inline HRESULT STDMETHODCALLTYPE HookCreateAdditionalSwapChain(IDirect3DDevice9* device,
    D3DPRESENT_PARAMETERS* parameters, IDirect3DSwapChain9** returnedSwapChain);
inline HRESULT STDMETHODCALLTYPE HookGetSwapChain(IDirect3DDevice9* device, UINT index,
    IDirect3DSwapChain9** returnedSwapChain);
inline HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters);
inline HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* device, const RECT* sourceRect,
    const RECT* destinationRect, HWND destinationWindow, const RGNDATA* dirtyRegion);
inline HRESULT STDMETHODCALLTYPE HookEndScene(IDirect3DDevice9* device);
inline HRESULT STDMETHODCALLTYPE HookSwapChainPresent(IDirect3DSwapChain9* swapChain,
    const RECT* sourceRect, const RECT* destinationRect, HWND destinationWindow,
    const RGNDATA* dirtyRegion, DWORD flags);
inline void ReleaseDeviceResources();

inline AdditionalSwapChainHook* FindAdditionalSwapChainHook(IDirect3DSwapChain9* swapChain)
{
    for (size_t i = 0; i < g_additionalSwapChainCount; ++i)
    {
        if (g_additionalSwapChains[i].object == swapChain)
            return &g_additionalSwapChains[i];
    }
    return nullptr;
}

inline SwapChainPresentFn FindOriginalSwapChainPresentForSlot(void** presentSlot)
{
    if (presentSlot && presentSlot == g_swapChainPresentSlot && g_originalSwapChainPresent)
        return g_originalSwapChainPresent;
    for (size_t i = 0; i < g_additionalSwapChainCount; ++i)
    {
        if (g_additionalSwapChains[i].presentSlot == presentSlot && g_additionalSwapChains[i].originalPresent)
            return g_additionalSwapChains[i].originalPresent;
    }
    return nullptr;
}

inline bool InstallAdditionalSwapChainPresentHook(IDirect3DSwapChain9* swapChain)
{
    if (!swapChain || swapChain == g_defaultSwapChain)
        return swapChain != nullptr;
    if (FindAdditionalSwapChainHook(swapChain))
        return true;
    if (g_additionalSwapChainCount >= kMaxTrackedAdditionalSwapChains)
    {
        return false;
    }
    if (!IsReadableRange(swapChain, sizeof(void*)))
        return false;

    void** vtable = *reinterpret_cast<void***>(swapChain);
    if (!IsReadableRange(vtable, 4 * sizeof(void*)))
        return false;

    void** presentSlot = &vtable[3];
    void* current = *presentSlot;
    SwapChainPresentFn original = nullptr;
    bool ownsSlotPatch = false;
    if (current == reinterpret_cast<void*>(&HookSwapChainPresent))
    {
        // Multiple swap-chain objects may share the same native vtable.
        // The default-chain hook already owns that shared slot.
        original = FindOriginalSwapChainPresentForSlot(presentSlot);
        if (!original)
            return false;
    }
    else
    {
        if (!current)
            return false;
        void* previous = nullptr;
        if (!ReplaceImportSlot(presentSlot, reinterpret_cast<void*>(&HookSwapChainPresent), &previous) || previous != current)
        {
            if (previous == current || previous == reinterpret_cast<void*>(&HookSwapChainPresent))
                CompareExchangeVtableEntry(presentSlot, reinterpret_cast<void*>(&HookSwapChainPresent), previous);
            return false;
        }
        original = reinterpret_cast<SwapChainPresentFn>(current);
        ownsSlotPatch = true;
    }

    // Keep an independent reference; the method's output reference belongs
    // to the caller and must remain untouched.
    swapChain->AddRef();
    AdditionalSwapChainHook& record = g_additionalSwapChains[g_additionalSwapChainCount++];
    record.object = swapChain;
    record.presentSlot = presentSlot;
    record.originalPresent = original;
    record.ownsSlotPatch = ownsSlotPatch;
    return true;
}

inline bool RestoreDefaultSwapChainPresentHook()
{
    bool restored = true;

    for (size_t i = g_additionalSwapChainCount; i > 0; --i)
    {
        AdditionalSwapChainHook& record = g_additionalSwapChains[i - 1];
        if (record.ownsSlotPatch && record.presentSlot && record.originalPresent)
        {
            if (!CompareExchangeVtableEntry(record.presentSlot,
                reinterpret_cast<void*>(&HookSwapChainPresent), reinterpret_cast<void*>(record.originalPresent)))
                restored = false;
        }
        if (record.object)
            record.object->Release();
        record = {};
    }
    g_additionalSwapChainCount = 0;

    const bool hadDefaultHook = g_swapChainPresentSlot && g_originalSwapChainPresent;
    if (hadDefaultHook)
    {
        if (!CompareExchangeVtableEntry(g_swapChainPresentSlot,
            reinterpret_cast<void*>(&HookSwapChainPresent), reinterpret_cast<void*>(g_originalSwapChainPresent)))
            restored = false;
    }

    if (g_defaultSwapChain)
    {
        g_defaultSwapChain->Release();
        g_defaultSwapChain = nullptr;
    }
    g_swapChainPresentSlot = nullptr;
    g_originalSwapChainPresent = nullptr;

    return restored;
}

inline bool InstallDefaultSwapChainPresentHookFromObject(IDirect3DSwapChain9* swapChain)
{
    if (!swapChain)
        return false;
    if (g_defaultSwapChain == swapChain && g_swapChainPresentSlot && g_originalSwapChainPresent)
        return true;

    if (!IsReadableRange(swapChain, sizeof(void*)))
        return false;
    void** vtable = *reinterpret_cast<void***>(swapChain);
    if (!IsReadableRange(vtable, 4 * sizeof(void*)))
        return false;

    void** presentSlot = &vtable[3];
    void* current = *presentSlot;
    SwapChainPresentFn original = nullptr;
    if (current == reinterpret_cast<void*>(&HookSwapChainPresent))
    {
        original = FindOriginalSwapChainPresentForSlot(presentSlot);
        if (!original)
            return false;
    }
    else
    {
        if (!current)
            return false;
        void* previous = nullptr;
        if (!ReplaceImportSlot(presentSlot, reinterpret_cast<void*>(&HookSwapChainPresent), &previous) || previous != current)
        {
            if (previous == current || previous == reinterpret_cast<void*>(&HookSwapChainPresent))
                CompareExchangeVtableEntry(presentSlot, reinterpret_cast<void*>(&HookSwapChainPresent), previous);
            return false;
        }
        original = reinterpret_cast<SwapChainPresentFn>(current);
    }

    g_defaultSwapChain = swapChain; // caller transfers its GetSwapChain reference to this record
    g_swapChainPresentSlot = presentSlot;
    g_originalSwapChainPresent = original;
    return true;
}

inline bool InstallDefaultSwapChainPresentHook(IDirect3DDevice9* device)
{
    if (!device)
        return false;
    if (g_defaultSwapChain && g_swapChainPresentSlot && g_originalSwapChainPresent)
        return true;

    IDirect3DSwapChain9* swapChain = nullptr;
    HRESULT getHr = D3DERR_INVALIDCALL;
    if (g_originalGetSwapChain)
        getHr = g_originalGetSwapChain(device, 0, &swapChain);
    else
        getHr = device->GetSwapChain(0, &swapChain);
    if (FAILED(getHr) || !swapChain)
    {
        return false;
    }

    if (!InstallDefaultSwapChainPresentHookFromObject(swapChain))
    {
        swapChain->Release();
        return false;
    }
    return true;
}

inline HRESULT STDMETHODCALLTYPE HookCreateAdditionalSwapChain(IDirect3DDevice9* device,
    D3DPRESENT_PARAMETERS* parameters, IDirect3DSwapChain9** returnedSwapChain)
{
    GammaRenderGuard renderGuard;
    const HRESULT hr = g_originalCreateAdditionalSwapChain
        ? g_originalCreateAdditionalSwapChain(device, parameters, returnedSwapChain) : D3DERR_INVALIDCALL;
    if (device == g_device && SUCCEEDED(hr) && returnedSwapChain && *returnedSwapChain && *returnedSwapChain != g_defaultSwapChain)
    {
        (void)InstallAdditionalSwapChainPresentHook(*returnedSwapChain);
    }
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookGetSwapChain(IDirect3DDevice9* device, UINT index,
    IDirect3DSwapChain9** returnedSwapChain)
{
    GammaRenderGuard renderGuard;
    const HRESULT hr = g_originalGetSwapChain
        ? g_originalGetSwapChain(device, index, returnedSwapChain) : D3DERR_INVALIDCALL;
    if (device == g_device && SUCCEEDED(hr) && returnedSwapChain && *returnedSwapChain && *returnedSwapChain != g_defaultSwapChain)
    {
        (void)InstallAdditionalSwapChainPresentHook(*returnedSwapChain);
    }
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
{
    GammaRenderGuard renderGuard;
    const bool trackedDevice = device == g_device;
    if (trackedDevice)
        g_gammaResetInProgress.store(true, std::memory_order_release);

    bool chainRestored = true;
    if (trackedDevice)
    {
        chainRestored = RestoreDefaultSwapChainPresentHook();
        ReleaseDeviceResources();
    }

    const bool wasHardwareGammaNeutralized = trackedDevice &&
        g_hardwareGammaNeutralized.load(std::memory_order_acquire);
    const HRESULT hr = g_originalReset ? g_originalReset(device, parameters) : D3DERR_INVALIDCALL;
    if (trackedDevice && SUCCEEDED(hr))
    {
        g_hardwareGammaNeutralized.store(false, std::memory_order_release);

        // The captured game curve is rendered into the backbuffer in both
        // windowed and fullscreen modes. Keep the hardware LUT neutral in both
        // modes as well; otherwise screenshot capture paths can read pixels
        // that have already received the shader curve and receive the native
        // curve a second time.
        if (g_enabled.load(std::memory_order_acquire) &&
            g_latestRampReady.load(std::memory_order_acquire) && g_originalSetGammaRamp)
        {
            g_originalSetGammaRamp(device, 0, D3DSGR_NO_CALIBRATION,
                &kNeutralHardwareGammaRamp);
            g_hardwareGammaNeutralized.store(true, std::memory_order_release);
        }
        else if (wasHardwareGammaNeutralized &&
            g_lastHardwareGammaRampReady.load(std::memory_order_acquire) && g_originalSetGammaRamp)
        {
            D3DGAMMARAMP savedRamp{};
            UINT swapChain = 0;
            DWORD flags = 0;
            AcquireSRWLockShared(&g_hardwareGammaRestoreLock);
            savedRamp = g_lastHardwareGammaRamp;
            swapChain = g_lastHardwareGammaSwapChain;
            flags = g_lastHardwareGammaFlags;
            ReleaseSRWLockShared(&g_hardwareGammaRestoreLock);
            g_originalSetGammaRamp(device, swapChain, flags, &savedRamp);
        }
    }

    if (trackedDevice && chainRestored)
    {
        (void)InstallDefaultSwapChainPresentHook(device);
    }
    if (trackedDevice)
        g_gammaResetInProgress.store(false, std::memory_order_release);
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookEndScene(IDirect3DDevice9* device)
{
    return g_originalEndScene ? g_originalEndScene(device) : D3DERR_INVALIDCALL;
}

inline void STDMETHODCALLTYPE HookSetGammaRamp(IDirect3DDevice9* device, UINT swapChain,
    DWORD flags, const D3DGAMMARAMP* ramp)
{
    GammaRenderGuard renderGuard;
    if (!g_originalSetGammaRamp)
        return;

    const bool trackedDeviceRamp = device == g_device && ramp != nullptr;
    const bool trackedImplicitSwapChainRamp = trackedDeviceRamp && swapChain == 0;
    if (trackedImplicitSwapChainRamp)
    {
        D3DGAMMARAMP rampToRestore = *ramp;
        const bool wrapperSubmittedNeutralRamp =
            memcmp(ramp, &kNeutralHardwareGammaRamp, sizeof(D3DGAMMARAMP)) == 0;
        if (wrapperSubmittedNeutralRamp && g_latestRampReady.load(std::memory_order_acquire))
        {
            // GammaRampSetterHook has already captured the game's real curve
            // and replaced only the wrapper's native argument with identity.
            // Preserve the real curve here so an explicit ASI unload can
            // restore the native device state instead of restoring identity.
            AcquireSRWLockShared(&g_rampLock);
            memcpy(&rampToRestore, &g_latestRamp, sizeof(rampToRestore));
            ReleaseSRWLockShared(&g_rampLock);
        }

        AcquireSRWLockExclusive(&g_hardwareGammaRestoreLock);
        g_lastHardwareGammaRamp = rampToRestore;
        g_lastHardwareGammaSwapChain = swapChain;
        g_lastHardwareGammaFlags = flags;
        g_lastHardwareGammaRampReady.store(true, std::memory_order_release);
        ReleaseSRWLockExclusive(&g_hardwareGammaRestoreLock);
    }

    const bool bakeIntoBackbuffer = trackedImplicitSwapChainRamp &&
        g_enabled.load(std::memory_order_acquire);
    if (!bakeIntoBackbuffer)
    {
        // Preserve native gamma on helper/auxiliary devices, additional swap
        // chains, and runs where the backbuffer post-process is disabled.
        g_originalSetGammaRamp(device, swapChain, flags, ramp);
        return;
    }

    // The original curve is retained in g_lastHardwareGammaRamp and baked by
    // ApplyGammaPostProcess. Never leave it active in the hardware LUT: F5's
    // screenshot path can read the presented image and otherwise apply this
    // same curve on top of the already corrected backbuffer.
    g_hardwareGammaNeutralized.store(true, std::memory_order_release);
    g_originalSetGammaRamp(device, swapChain, D3DSGR_NO_CALIBRATION,
        &kNeutralHardwareGammaRamp);
}

inline void EnsureHardwareGammaNeutralized(IDirect3DDevice9* device)
{
    if (!device || device != g_device || !g_enabled.load(std::memory_order_acquire) ||
        !g_originalSetGammaRamp)
        return;

    bool expected = false;
    if (!g_hardwareGammaNeutralized.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        return;

    // The game may have set its hardware ramp before the first Present.
    // Keep the hardware LUT neutral in both windowed and fullscreen modes:
    // the original curve is already applied to the backbuffer by the shader.
    g_originalSetGammaRamp(device, 0, D3DSGR_NO_CALIBRATION,
        &kNeutralHardwareGammaRamp);
}

inline bool RestoreDeviceMethodHooks()
{
    bool restored = RestoreDefaultSwapChainPresentHook();
    struct SlotRestore
    {
        void** slot;
        void* hook;
        void* original;
    };
    const SlotRestore slots[] = {
        { g_deviceCreateAdditionalSwapChainSlot, reinterpret_cast<void*>(&HookCreateAdditionalSwapChain), reinterpret_cast<void*>(g_originalCreateAdditionalSwapChain) },
        { g_deviceGetSwapChainSlot, reinterpret_cast<void*>(&HookGetSwapChain), reinterpret_cast<void*>(g_originalGetSwapChain) },
        { g_deviceResetSlot, reinterpret_cast<void*>(&HookReset), reinterpret_cast<void*>(g_originalReset) },
        { g_devicePresentSlot, reinterpret_cast<void*>(&HookPresent), reinterpret_cast<void*>(g_originalPresent) },
        { g_deviceSetGammaRampSlot, reinterpret_cast<void*>(&HookSetGammaRamp), reinterpret_cast<void*>(g_originalSetGammaRamp) },
        { g_deviceEndSceneSlot, reinterpret_cast<void*>(&HookEndScene), reinterpret_cast<void*>(g_originalEndScene) }
    };
    for (const auto& item : slots)
    {
        if (item.slot && item.original && !CompareExchangeVtableEntry(item.slot, item.hook, item.original))
            restored = false;
    }
    if (restored)
    {
        g_deviceOriginalVtable = nullptr;
        g_deviceCreateAdditionalSwapChainSlot = nullptr;
        g_deviceGetSwapChainSlot = nullptr;
        g_deviceResetSlot = nullptr;
        g_devicePresentSlot = nullptr;
        g_deviceSetGammaRampSlot = nullptr;
        g_deviceEndSceneSlot = nullptr;
        g_originalCreateAdditionalSwapChain = nullptr;
        g_originalGetSwapChain = nullptr;
        g_originalReset = nullptr;
        g_originalPresent = nullptr;
        g_originalSetGammaRamp = nullptr;
        g_originalEndScene = nullptr;
        g_device = nullptr;
    }
    return restored;
}

inline bool EnsureDeviceMethodHooksPresent();

inline bool InstallDeviceHooks(IDirect3DDevice9* device)
{
    GammaRenderGuard renderGuard;
    if (!device || !IsReadableRange(device, sizeof(void*)))
        return false;
    void** nativeVtable = *reinterpret_cast<void***>(device);
    if (!IsReadableRange(nativeVtable, sizeof(g_deviceVtable)))
        return false;
    if (g_device == device && g_deviceCreateAdditionalSwapChainSlot && g_deviceGetSwapChainSlot &&
        g_deviceResetSlot && g_devicePresentSlot && g_deviceSetGammaRampSlot && g_deviceEndSceneSlot)
        return true;
    if (g_device && g_device != device)
    {
        return false;
    }

    void** createAdditionalSlot = &nativeVtable[kDeviceCreateAdditionalSwapChainSlot];
    void** getSwapChainSlot = &nativeVtable[kDeviceGetSwapChainSlot];
    void** resetSlot = &nativeVtable[kDeviceResetSlot];
    void** presentSlot = &nativeVtable[kDevicePresentSlot];
    void** setGammaRampSlot = &nativeVtable[kDeviceSetGammaRampSlot];
    void** endSceneSlot = &nativeVtable[kDeviceEndSceneSlot];
    const auto nativeCreateAdditional = reinterpret_cast<CreateAdditionalSwapChainFn>(*createAdditionalSlot);
    const auto nativeGetSwapChain = reinterpret_cast<GetSwapChainFn>(*getSwapChainSlot);
    const auto nativeReset = reinterpret_cast<ResetFn>(*resetSlot);
    const auto nativePresent = reinterpret_cast<PresentFn>(*presentSlot);
    const auto nativeSetGammaRamp = reinterpret_cast<SetGammaRampFn>(*setGammaRampSlot);
    const auto nativeEndScene = reinterpret_cast<EndSceneFn>(*endSceneSlot);
    if (!nativeCreateAdditional || !nativeGetSwapChain || !nativeReset || !nativePresent || !nativeSetGammaRamp || !nativeEndScene)
        return false;

    memcpy(g_deviceVtable, nativeVtable, sizeof(g_deviceVtable)); // save the native table before patching
    g_deviceOriginalVtable = nativeVtable;
    g_deviceCreateAdditionalSwapChainSlot = createAdditionalSlot;
    g_deviceGetSwapChainSlot = getSwapChainSlot;
    g_deviceResetSlot = resetSlot;
    g_devicePresentSlot = presentSlot;
    g_deviceSetGammaRampSlot = setGammaRampSlot;
    g_deviceEndSceneSlot = endSceneSlot;
    g_originalCreateAdditionalSwapChain = nativeCreateAdditional;
    g_originalGetSwapChain = nativeGetSwapChain;
    g_originalReset = nativeReset;
    g_originalPresent = nativePresent;
    g_originalSetGammaRamp = nativeSetGammaRamp;
    g_originalEndScene = nativeEndScene;
    g_device = device;

    // Acquire and hook the default chain through the saved native method
    // before GetSwapChain itself is wrapped.
    (void)InstallDefaultSwapChainPresentHook(device);

    struct SlotPatch
    {
        void** slot;
        void* replacement;
        void* expected;
    };
    const SlotPatch patches[] = {
        { createAdditionalSlot, reinterpret_cast<void*>(&HookCreateAdditionalSwapChain), reinterpret_cast<void*>(nativeCreateAdditional) },
        { getSwapChainSlot, reinterpret_cast<void*>(&HookGetSwapChain), reinterpret_cast<void*>(nativeGetSwapChain) },
        { resetSlot, reinterpret_cast<void*>(&HookReset), reinterpret_cast<void*>(nativeReset) },
        { presentSlot, reinterpret_cast<void*>(&HookPresent), reinterpret_cast<void*>(nativePresent) },
        { setGammaRampSlot, reinterpret_cast<void*>(&HookSetGammaRamp), reinterpret_cast<void*>(nativeSetGammaRamp) },
        { endSceneSlot, reinterpret_cast<void*>(&HookEndScene), reinterpret_cast<void*>(nativeEndScene) }
    };
    size_t patched = 0;
    for (; patched < sizeof(patches) / sizeof(patches[0]); ++patched)
    {
        void* previous = nullptr;
        if (!ReplaceImportSlot(patches[patched].slot, patches[patched].replacement, &previous) || previous != patches[patched].expected)
        {
            if (previous == patches[patched].expected || previous == patches[patched].replacement)
                CompareExchangeVtableEntry(patches[patched].slot, patches[patched].replacement, previous);
            break;
        }
    }
    if (patched != sizeof(patches) / sizeof(patches[0]))
    {
        while (patched > 0)
        {
            --patched;
            CompareExchangeVtableEntry(patches[patched].slot, patches[patched].replacement, patches[patched].expected);
        }
        RestoreDefaultSwapChainPresentHook();
        g_device = nullptr;
        g_deviceOriginalVtable = nullptr;
        g_deviceCreateAdditionalSwapChainSlot = nullptr;
        g_deviceGetSwapChainSlot = nullptr;
        g_deviceResetSlot = nullptr;
        g_devicePresentSlot = nullptr;
        g_deviceSetGammaRampSlot = nullptr;
        g_deviceEndSceneSlot = nullptr;
        g_originalCreateAdditionalSwapChain = nullptr;
        g_originalGetSwapChain = nullptr;
        g_originalReset = nullptr;
        g_originalPresent = nullptr;
        g_originalSetGammaRamp = nullptr;
        g_originalEndScene = nullptr;
        return false;
    }
    return true;
}

template <typename Fn>
inline bool EnsureDeviceMethodSlot(void** vtable, size_t index, void* hook,
    Fn& original, void**& slotStorage)
{
    void** slot = &vtable[index];
    if (!IsReadableRange(slot, sizeof(void*)))
        return false;

    void* current = *slot;
    slotStorage = slot;
    if (current == hook)
        return original != nullptr;
    if (!current)
        return false;

    // Publish the chain target before the slot becomes callable through
    // our hook, avoiding a window where a concurrent call could observe
    // HookX while its original function pointer is still stale.
    original = reinterpret_cast<Fn>(current);
    void* previous = nullptr;
    if (!ReplaceImportSlot(slot, hook, &previous) || previous != current)
    {
        return false;
    }

    // The pointer immediately before the repair is now our chained target.
    return true;
}

inline bool EnsureDeviceMethodHooksPresent()
{
    GammaRenderGuard renderGuard;
    if (!g_device || !IsReadableRange(g_device, sizeof(void*)))
        return false;

    AcquireSRWLockExclusive(&g_deviceHookRepairLock);
    void** activeVtable = *reinterpret_cast<void***>(g_device);
    if (!IsReadableRange(activeVtable, (kDeviceEndSceneSlot + 1) * sizeof(void*)))
    {
        ReleaseSRWLockExclusive(&g_deviceHookRepairLock);
        return false;
    }

    if (g_deviceOriginalVtable && activeVtable != g_deviceOriginalVtable)
    {
        ReleaseSRWLockExclusive(&g_deviceHookRepairLock);
        return false;
    }

    const bool ok =
        EnsureDeviceMethodSlot(activeVtable, kDeviceCreateAdditionalSwapChainSlot,
            reinterpret_cast<void*>(&HookCreateAdditionalSwapChain),
            g_originalCreateAdditionalSwapChain, g_deviceCreateAdditionalSwapChainSlot) &&
        EnsureDeviceMethodSlot(activeVtable, kDeviceGetSwapChainSlot,
            reinterpret_cast<void*>(&HookGetSwapChain),
            g_originalGetSwapChain, g_deviceGetSwapChainSlot) &&
        EnsureDeviceMethodSlot(activeVtable, kDeviceResetSlot,
            reinterpret_cast<void*>(&HookReset),
            g_originalReset, g_deviceResetSlot) &&
        EnsureDeviceMethodSlot(activeVtable, kDevicePresentSlot,
            reinterpret_cast<void*>(&HookPresent),
            g_originalPresent, g_devicePresentSlot) &&
        EnsureDeviceMethodSlot(activeVtable, kDeviceSetGammaRampSlot,
            reinterpret_cast<void*>(&HookSetGammaRamp),
            g_originalSetGammaRamp, g_deviceSetGammaRampSlot) &&
        EnsureDeviceMethodSlot(activeVtable, kDeviceEndSceneSlot,
            reinterpret_cast<void*>(&HookEndScene),
            g_originalEndScene, g_deviceEndSceneSlot);

    ReleaseSRWLockExclusive(&g_deviceHookRepairLock);

    return ok;
}

inline bool InstallFactoryCreateDeviceSlotHook(IDirect3D9* d3d);
inline bool RestoreFactoryCreateDeviceSlotHook();
inline bool InstallFactoryExHooks(IDirect3D9Ex* d3dEx);

inline HRESULT STDMETHODCALLTYPE HookCreateDevice(IDirect3D9* self, UINT adapter,
    D3DDEVTYPE deviceType, HWND focusWindow, DWORD behaviorFlags,
    D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** returnedDevice)
{
    const HRESULT hr = g_originalCreateDevice
        ? g_originalCreateDevice(self, adapter, deviceType, focusWindow, behaviorFlags, parameters, returnedDevice)
        : D3DERR_INVALIDCALL;

    if (SUCCEEDED(hr) && returnedDevice && *returnedDevice)
    {
        if (!g_device)
            InstallDeviceHooks(*returnedDevice);
    }
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookFactoryExQueryInterface(IUnknown* self, REFIID riid, void** object)
{
    const HRESULT hr = g_originalFactoryExQueryInterface
        ? g_originalFactoryExQueryInterface(self, riid, object) : E_NOINTERFACE;
    if (SUCCEEDED(hr) && object && *object && IsIDirect3D9ExIid(riid))
        InstallFactoryExHooks(reinterpret_cast<IDirect3D9Ex*>(*object));
    return hr;
}

inline void RestoreFactoryExVtable(IDirect3D9Ex* self)
{
    if (self && g_factoryExOriginalVtable && IsReadableRange(self, sizeof(void*)) &&
        *reinterpret_cast<void***>(self) == g_factoryExVtable)
        SwapObjectVtable(self, reinterpret_cast<void**>(g_factoryExOriginalVtable), g_factoryExVtable);
}

inline HRESULT STDMETHODCALLTYPE HookFactoryExCreateDevice(IDirect3D9Ex* self, UINT adapter,
    D3DDEVTYPE deviceType, HWND focusWindow, DWORD behaviorFlags,
    D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** returnedDevice)
{
    const HRESULT hr = g_originalFactoryExCreateDevice
        ? g_originalFactoryExCreateDevice(reinterpret_cast<IDirect3D9*>(self), adapter, deviceType,
            focusWindow, behaviorFlags, parameters, returnedDevice)
        : D3DERR_INVALIDCALL;

    if (SUCCEEDED(hr) && returnedDevice && *returnedDevice)
    {
        InstallDeviceHooks(*returnedDevice);
    }
    RestoreFactoryExVtable(self);
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookCreateDeviceEx(IDirect3D9Ex* self, UINT adapter,
    D3DDEVTYPE deviceType, HWND focusWindow, DWORD behaviorFlags,
    D3DPRESENT_PARAMETERS* parameters, D3DDISPLAYMODEEX* fullscreenMode,
    IDirect3DDevice9Ex** returnedDevice)
{
    const HRESULT hr = g_originalCreateDeviceEx
        ? g_originalCreateDeviceEx(self, adapter, deviceType, focusWindow, behaviorFlags,
            parameters, fullscreenMode, returnedDevice)
        : D3DERR_INVALIDCALL;

    if (SUCCEEDED(hr) && returnedDevice && *returnedDevice)
    {
        InstallDeviceHooks(reinterpret_cast<IDirect3DDevice9*>(*returnedDevice));
    }
    RestoreFactoryExVtable(self);
    return hr;
}

inline bool InstallFactoryExHooks(IDirect3D9Ex* d3dEx)
{
    if (!d3dEx || !IsReadableRange(d3dEx, sizeof(void*)))
        return false;
    void** originalVtable = *reinterpret_cast<void***>(d3dEx);
    if (!IsReadableRange(originalVtable, sizeof(g_factoryExVtable)))
        return false;
    if (originalVtable == g_factoryExVtable)
        return true;

    memcpy(g_factoryExVtable, originalVtable, sizeof(g_factoryExVtable));
    g_factoryExOriginalVtable = originalVtable;
    g_originalFactoryExQueryInterface = reinterpret_cast<QueryInterfaceFn>(originalVtable[0]);
    g_originalFactoryExCreateDevice = reinterpret_cast<CreateDeviceFn>(originalVtable[16]);
    g_originalCreateDeviceEx = reinterpret_cast<CreateDeviceExFn>(originalVtable[20]);
    if (!g_originalFactoryExQueryInterface || !g_originalFactoryExCreateDevice || !g_originalCreateDeviceEx)
        return false;

    g_factoryExVtable[0] = reinterpret_cast<void*>(&HookFactoryExQueryInterface);
    g_factoryExVtable[16] = reinterpret_cast<void*>(&HookFactoryExCreateDevice);
    g_factoryExVtable[20] = reinterpret_cast<void*>(&HookCreateDeviceEx);
    if (!SwapObjectVtable(d3dEx, g_factoryExVtable, originalVtable))
        return false;
    return true;
}

inline bool RestoreFactoryCreateDeviceSlotHook()
{
    if (!g_factoryCreateDeviceSlotHooked.load(std::memory_order_acquire) ||
        !g_factoryCreateDeviceSlot || !g_originalCreateDevice)
        return true;

    // Compare-exchange only if the slot still points at our wrapper. This
    // avoids overwriting a later hook installed by another component.
    DWORD oldProtection = 0;
    if (!VirtualProtect(g_factoryCreateDeviceSlot, sizeof(void*), PAGE_READWRITE, &oldProtection))
    {
        return false;
    }

    void* previous = InterlockedCompareExchangePointer(
        reinterpret_cast<PVOID volatile*>(g_factoryCreateDeviceSlot),
        reinterpret_cast<void*>(g_originalCreateDevice),
        reinterpret_cast<void*>(&HookCreateDevice));
    DWORD ignored = 0;
    VirtualProtect(g_factoryCreateDeviceSlot, sizeof(void*), oldProtection, &ignored);

    if (previous != reinterpret_cast<void*>(&HookCreateDevice))
    {
        g_factoryCreateDeviceSlotHooked.store(false, std::memory_order_release);
        return false;
    }

    g_factoryCreateDeviceSlotHooked.store(false, std::memory_order_release);
    // Keep the saved factory/self/original-method pointers for any call
    // that fetched HookCreateDevice just before the slot was restored.
    return true;
}

inline bool InstallFactoryCreateDeviceSlotHook(IDirect3D9* d3d)
{
    if (!d3d || !IsReadableRange(d3d, sizeof(void*)))
        return false;

    void** nativeVtable = *reinterpret_cast<void***>(d3d);
    if (!IsReadableRange(nativeVtable, kD3D9VtableEntries * sizeof(void*)))
        return false;
    void** slot = &nativeVtable[16];
    void* nativeMethod = *slot;
    if (!nativeMethod)
        return false;

    if (g_factoryCreateDeviceSlotHooked.load(std::memory_order_acquire))
    {
        if (g_factoryCreateDeviceSlot == slot && *slot == reinterpret_cast<void*>(&HookCreateDevice))
        {
            return true;
        }
        return false;
    }
    if (g_factoryObject && g_factoryObject != d3d)
    {
        return false;
    }
    if (nativeMethod == reinterpret_cast<void*>(&HookCreateDevice))
    {
        return false;
    }

    g_factoryObject = d3d;
    g_factoryCreateDeviceSlot = slot;
    g_originalCreateDevice = reinterpret_cast<CreateDeviceFn>(nativeMethod);

    void* previous = nullptr;
    if (!ReplaceImportSlot(slot, reinterpret_cast<void*>(&HookCreateDevice), &previous))
    {
        g_factoryObject = nullptr;
        g_factoryCreateDeviceSlot = nullptr;
        g_originalCreateDevice = nullptr;
        return false;
    }
    if (previous != nativeMethod)
    {
        // A concurrent patch changed the slot between our read and the
        // exchange. Restore that observed value rather than guessing.
        void* ignored = nullptr;
        ReplaceImportSlot(slot, previous, &ignored);
        g_factoryObject = nullptr;
        g_factoryCreateDeviceSlot = nullptr;
        g_originalCreateDevice = nullptr;
        return false;
    }

    g_factoryCreateDeviceSlotHooked.store(true, std::memory_order_release);
    return true;
}

inline IDirect3D9* WINAPI HookDirect3DCreate9(UINT sdkVersion)
{
    IDirect3D9* d3d = g_originalDirect3DCreate9
        ? g_originalDirect3DCreate9(sdkVersion) : nullptr;
    // Patch only IDirect3D9::CreateDevice; the factory object vptr remains native.
    if (d3d)
        (void)InstallFactoryCreateDeviceSlotHook(d3d);

    return d3d;
}

inline bool InstallD3D9Create9EntryHook(HMODULE d3d9Module)
{
#if !defined(_M_IX86)
    (void)d3d9Module;
    return false;
#else
    if (g_d3d9Create9EntryHooked.load(std::memory_order_acquire))
        return true;
    if (!d3d9Module)
        return false;

    FARPROC exported = GetProcAddress(d3d9Module, "Direct3DCreate9");
    BYTE* target = reinterpret_cast<BYTE*>(exported);
    if (!target || !IsReadableRange(target, 8))
    {
        return false;
    }

    // Different D3D9 implementations expose different compiler prologues.
    // v38 only accepted the 5-byte MSVC hotpatch form (8B FF 55 8B EC).
    // The target seen with the original packed Crashday dx9.dll is instead
    // 55 8B EC 8B 4D xx: push ebp; mov ebp,esp; mov ecx,[ebp+disp8].
    // Its first six bytes are complete, position-independent x86 instructions,
    // so they can be copied verbatim to a trampoline and safely resumed at +6.
    size_t patchLength = 0;
    const BYTE hotpatchPrologue[5] = { 0x8B, 0xFF, 0x55, 0x8B, 0xEC };
    if (memcmp(target, hotpatchPrologue, sizeof(hotpatchPrologue)) == 0)
    {
        patchLength = sizeof(hotpatchPrologue);
    }
    else if (target[0] == 0x55 && target[1] == 0x8B && target[2] == 0xEC &&
        target[3] == 0x8B && target[4] == 0x4D)
    {
        // ModRM 0x4D encodes a disp8 memory operand, so byte 5 completes
        // the instruction regardless of its displacement value.
        patchLength = 6;
    }
    else
    {
        return false;
    }

    const SIZE_T trampolineSize = patchLength + 5;
    BYTE* trampoline = static_cast<BYTE*>(VirtualAlloc(nullptr, trampolineSize,
        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!trampoline)
    {
        return false;
    }

    memcpy(trampoline, target, patchLength);
    trampoline[patchLength] = 0xE9;
    const intptr_t returnDelta = reinterpret_cast<intptr_t>(target + patchLength) -
        reinterpret_cast<intptr_t>(trampoline + patchLength + 5);
    const int32_t returnRelative = static_cast<int32_t>(returnDelta);
    memcpy(trampoline + patchLength + 1, &returnRelative, sizeof(returnRelative));

    DWORD oldProtection = 0;
    if (!VirtualProtect(target, patchLength, PAGE_EXECUTE_READWRITE, &oldProtection))
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }

    memcpy(g_d3d9Create9OriginalBytes, target, patchLength);
    g_d3d9Create9PatchLength = patchLength;
    g_d3d9Create9Target = target;
    g_d3d9Create9Trampoline = trampoline;
    g_originalDirect3DCreate9 = reinterpret_cast<Direct3DCreate9Fn>(trampoline);

    BYTE patch[8];
    memset(patch, 0x90, sizeof(patch));
    patch[0] = 0xE9;
    const intptr_t hookDelta = reinterpret_cast<intptr_t>(&HookDirect3DCreate9) -
        reinterpret_cast<intptr_t>(target + 5);
    const int32_t hookRelative = static_cast<int32_t>(hookDelta);
    memcpy(patch + 1, &hookRelative, sizeof(hookRelative));
    memcpy(target, patch, patchLength);
    FlushInstructionCache(GetCurrentProcess(), target, patchLength);
    DWORD ignored = 0;
    VirtualProtect(target, patchLength, oldProtection, &ignored);

    g_d3d9Create9EntryHooked.store(true, std::memory_order_release);
    return true;
#endif
}

inline void RestoreD3D9Create9EntryHook()
{
#if defined(_M_IX86)
    const size_t patchLength = g_d3d9Create9PatchLength;
    if (g_d3d9Create9EntryHooked.load(std::memory_order_acquire) &&
        g_d3d9Create9Target && g_d3d9Create9Trampoline &&
        patchLength >= 5 && patchLength <= sizeof(g_d3d9Create9OriginalBytes) &&
        IsReadableRange(g_d3d9Create9Target, patchLength))
    {
        DWORD oldProtection = 0;
        if (VirtualProtect(g_d3d9Create9Target, patchLength, PAGE_EXECUTE_READWRITE, &oldProtection))
        {
            BYTE expectedJump[8];
            memset(expectedJump, 0x90, sizeof(expectedJump));
            expectedJump[0] = 0xE9;
            const intptr_t delta = reinterpret_cast<intptr_t>(&HookDirect3DCreate9) -
                reinterpret_cast<intptr_t>(g_d3d9Create9Target + 5);
            const int32_t relative = static_cast<int32_t>(delta);
            memcpy(expectedJump + 1, &relative, sizeof(relative));
            if (memcmp(g_d3d9Create9Target, expectedJump, patchLength) == 0)
            {
                memcpy(g_d3d9Create9Target, g_d3d9Create9OriginalBytes, patchLength);
                FlushInstructionCache(GetCurrentProcess(), g_d3d9Create9Target, patchLength);
            }
            DWORD ignored = 0;
            VirtualProtect(g_d3d9Create9Target, patchLength, oldProtection, &ignored);
        }
        VirtualFree(g_d3d9Create9Trampoline, 0, MEM_RELEASE);
    }
#endif
    g_d3d9Create9Target = nullptr;
    g_d3d9Create9PatchLength = 0;
    g_d3d9Create9Trampoline = nullptr;
    memset(g_d3d9Create9OriginalBytes, 0, sizeof(g_d3d9Create9OriginalBytes));
    g_d3d9Create9EntryHooked.store(false, std::memory_order_release);
    g_originalDirect3DCreate9 = nullptr;
}

inline bool InstallDx9FactoryHook(HMODULE dx9Module)
{
    if (!dx9Module)
        return false;

    g_dx9Module = dx9Module;

    void** slot = FindImportSlot(dx9Module, "d3d9.dll", "Direct3DCreate9");
    if (!slot)
    {
        return false;
    }
    if (*slot == reinterpret_cast<void*>(&HookDirect3DCreate9))
    {
        g_dx9Create9Slot = slot;
        return true;
    }

    void* previous = nullptr;
    if (!ReplaceImportSlot(slot, reinterpret_cast<void*>(&HookDirect3DCreate9), &previous))
        return false;

    if (!g_d3d9Create9EntryHooked.load(std::memory_order_acquire))
        g_originalDirect3DCreate9 = reinterpret_cast<Direct3DCreate9Fn>(previous);
    g_dx9Create9Slot = slot;
    return g_originalDirect3DCreate9 != nullptr;
}

inline HMODULE WINAPI HookLoadLibraryA(LPCSTR path)
{
    // Catch D3D9 creation even when a packed dx9.dll initializes during LoadLibraryA.
    if (IsDx9ModuleName(path) && g_originalLoadLibraryA &&
        !g_d3d9Create9EntryHooked.load(std::memory_order_acquire))
    {
        HMODULE d3d9Module = GetModuleHandleA("d3d9.dll");
        if (!d3d9Module)
            d3d9Module = g_originalLoadLibraryA("d3d9.dll");
        if (d3d9Module)
        {
            InstallD3D9Create9EntryHook(d3d9Module);
        }
    }

    HMODULE module = g_originalLoadLibraryA ? g_originalLoadLibraryA(path) : nullptr;
    if (module && IsDx9ModuleName(path))
    {
        InstallDx9FactoryHook(module);
    }
    return module;
}

inline bool InstallDx9InitReturnHook();

// ModLoader may load this ASI after it has altered the executable IAT or
// loaded dx9.dll. Re-chain our loader hook and discover late-loaded dx9.
inline void MaintainLoaderCaptureHooks()
{
    HMODULE executable = GetModuleHandleW(nullptr);
    if (executable)
    {
        void** slot = FindImportSlot(executable, "kernel32.dll", "LoadLibraryA");
        if (slot && IsReadableRange(slot, sizeof(void*)))
        {
            void* current = *slot;
            if (current == reinterpret_cast<void*>(&HookLoadLibraryA))
                g_gameLoadLibrarySlot = slot;
            else
            {
                void* previous = nullptr;
                if (ReplaceImportSlot(slot, reinterpret_cast<void*>(&HookLoadLibraryA), &previous) &&
                    previous && previous != reinterpret_cast<void*>(&HookLoadLibraryA))
                {
                    g_originalLoadLibraryA = reinterpret_cast<LoadLibraryAFn>(previous);
                    g_gameLoadLibrarySlot = slot;
                }
            }
        }
    }

    HMODULE dx9Module = GetModuleHandleA("dx9.dll");
    if (!dx9Module)
        return;

    if (!g_d3d9Create9EntryHooked.load(std::memory_order_acquire))
    {
        HMODULE d3d9Module = GetModuleHandleA("d3d9.dll");
        if (d3d9Module)
            InstallD3D9Create9EntryHook(d3d9Module);
    }

    if (g_dx9Module != dx9Module || !g_dx9Create9Slot ||
        !IsReadableRange(g_dx9Create9Slot, sizeof(void*)) ||
        *g_dx9Create9Slot != reinterpret_cast<void*>(&HookDirect3DCreate9))
        InstallDx9FactoryHook(dx9Module);
}

inline bool InstallEarlyHooks()
{
    bool loadLibraryHooked = false;
    HMODULE executable = GetModuleHandleW(nullptr);
    if (executable)
    {
        void** slot = FindImportSlot(executable, "kernel32.dll", "LoadLibraryA");
        if (slot)
        {
            if (*slot == reinterpret_cast<void*>(&HookLoadLibraryA))
            {
                g_gameLoadLibrarySlot = slot;
                loadLibraryHooked = true;
            }
            else
            {
                void* previous = nullptr;
                if (ReplaceImportSlot(slot, reinterpret_cast<void*>(&HookLoadLibraryA), &previous))
                {
                    g_originalLoadLibraryA = reinterpret_cast<LoadLibraryAFn>(previous);
                    g_gameLoadLibrarySlot = slot;
                    loadLibraryHooked = g_originalLoadLibraryA != nullptr;
                }
            }
        }
    }

    // Covers the less common case where dx9.dll was already loaded before
    // CrashPatch's DllMain installed the LoadLibraryA IAT hook.
    HMODULE existingDx9 = GetModuleHandleA("dx9.dll");
    if (existingDx9)
    {
        HMODULE d3d9Module = GetModuleHandleA("d3d9.dll");
        if (d3d9Module && !g_d3d9Create9EntryHooked.load(std::memory_order_acquire))
            InstallD3D9Create9EntryHook(d3d9Module);
        InstallDx9FactoryHook(existingDx9);
    }

    // sub_631010 is the native F5 TGA writer. Hook it before the game thread
    // leaves LoadLibrary/DllMain so the first screenshot cannot bypass the fix.
    InstallScreenshotGammaLutBypassHook();
    InstallDx9InitReturnHook();
    return loadLibraryHooked;
}

// Crashday's captured game ramp is encoded as an 8-bit value multiplied
// by 255 (the observed full-scale endpoint is 255*255 = 0xFE01), not as a
// conventional 0..65535 D3DGAMMARAMP. Detect this exact encoding and
// normalize it to 0..255. For any conventional WORD ramp, divide by 257.
inline bool UsesByteTimes255Encoding(const GameGammaRamp& ramp)
{
    return ramp.red[255] == 0xFE01 &&
        ramp.green[255] == 0xFE01 &&
        ramp.blue[255] == 0xFE01;
}

inline BYTE GammaRampWordToByte(WORD value, bool byteTimes255)
{
    const DWORD divisor = byteTimes255 ? 255u : 257u;
    const DWORD rounding = divisor / 2u;
    DWORD converted = (static_cast<DWORD>(value) + rounding) / divisor;
    if (converted > 255u)
        converted = 255u;
    return static_cast<BYTE>(converted);
}

void __cdecl StoreGameRamp(const void* ramp)
{
    GammaRenderGuard renderGuard;
    // Capture immediately; dx9_init and the first ramp call can race worker startup.
    if (!IsReadableRange(ramp, sizeof(GameGammaRamp)))
    {
        return;
    }

    GameGammaRamp incoming{};
    memcpy(&incoming, ramp, sizeof(incoming));

    // Capture each changed table; Crashday may first submit a zero-filled placeholder.
    bool changed = false;
    AcquireSRWLockExclusive(&g_rampLock);
    if (!g_latestRampReady.load(std::memory_order_relaxed) ||
        memcmp(&incoming, &g_latestRamp, sizeof(incoming)) != 0)
    {
        g_latestRamp = incoming;
        g_rampRevision.fetch_add(1, std::memory_order_release);
        g_latestRampReady.store(true, std::memory_order_release);
        changed = true;
    }
    ReleaseSRWLockExclusive(&g_rampLock);

    if (changed)
    {
        bool allZero = true;
        const WORD* channels[3] = { incoming.red, incoming.green, incoming.blue };
        for (unsigned channel = 0; channel < 3; ++channel)
        {
            for (unsigned i = 0; i < 256; ++i)
            {
                const WORD value = channels[channel][i];
                if (value != 0)
                    allZero = false;
            }
        }
        g_usableGameGammaRampReady.store(!allZero, std::memory_order_release);
        if (!allZero)
        {
            EnsureDeviceMethodHooksPresent();
        }
    }
}

#if defined(_M_IX86)
__declspec(naked) void GammaRampSetterHook()
{
    __asm
    {
        // Entry stack: [esp+4] = wrapper, [esp+8] = 0x600-byte ramp.
        // The caller supplies the wrapper and ramp as two stack arguments.
        pushfd
        pushad
        push dword ptr [esp + 2Ch] // original [esp+8] ramp pointer
        call StoreGameRamp
        add esp, 4
        popad
        popfd
        // Keep the wrapper's native call sequence and calling convention,
        // but replace its hardware-ramp argument with a true linear D3D9
        // identity curve. The original game curve is already stored above and
        // is applied exactly once by ApplyGammaPostProcess. Doing this at the
        // wrapper boundary also covers helper devices / screenshot paths that
        // do not pass through the tracked device's SetGammaRamp vtable hook.
        push eax
        mov eax, offset kNeutralHardwareGammaRamp
        mov dword ptr [esp + 0Ch], eax
        pop eax
        jmp dword ptr [g_originalGammaSetter]
    }
}
#else
inline void GammaRampSetterHook() {}
#endif

inline bool InstallOrMaintainGammaSetterHook()
{
    GammaRenderGuard renderGuard;
#if !defined(_M_IX86)
    return false;
#else
    // This hook is also installed synchronously from the sub_5EA600
    // post-call hook. Do not gate installation on INI parsing: the game's
    // first SetGammaRamp can occur before the CrashPatch worker starts.
    if (!IsReadableRange(reinterpret_cast<const void*>(static_cast<uintptr_t>(kGammaWrapperGlobal)), sizeof(DWORD)))
        return false;

    const DWORD wrapperAddress = *reinterpret_cast<const DWORD*>(kGammaWrapperGlobal);
    void* wrapper = reinterpret_cast<void*>(static_cast<uintptr_t>(wrapperAddress));
    if (!wrapper || !IsReadableRange(wrapper, sizeof(void*)))
        return false;

    void** currentVtable = *reinterpret_cast<void***>(wrapper);
    if (!IsReadableRange(currentVtable, sizeof(g_wrapperVtable)))
        return false;
    if (wrapper == g_wrapperObject && currentVtable == g_wrapperVtable)
        return true;

    if (g_wrapperObject && g_wrapperObject != wrapper && IsReadableRange(g_wrapperObject, sizeof(void*)) &&
        *reinterpret_cast<void***>(g_wrapperObject) == g_wrapperVtable)
        SwapObjectVtable(g_wrapperObject, reinterpret_cast<void**>(g_wrapperOriginalVtable), g_wrapperVtable);

    memcpy(g_wrapperVtable, currentVtable, sizeof(g_wrapperVtable));
    g_originalGammaSetter = currentVtable[2];
    if (!g_originalGammaSetter)
        return false;
    g_wrapperVtable[2] = reinterpret_cast<void*>(&GammaRampSetterHook);
    g_wrapperOriginalVtable = currentVtable;
    if (!SwapObjectVtable(wrapper, g_wrapperVtable, currentVtable))
        return false;

    g_wrapperObject = wrapper;
    return true;
#endif
}

inline void __cdecl RearmDeviceHooksAfterDx9Init()
{
    EnsureDeviceMethodHooksPresent();
}

#if defined(_M_IX86)
// sub_5EA600 creates dx9.dll's wrapper and writes its return value to
// dword_7CF6FC. The game's first sub_5EDD70 call can happen before the
// CrashPatch worker reaches its 10 ms maintenance loop, so install the
// wrapper vtable hook synchronously immediately after sub_5EA600 returns.
__declspec(naked) int Dx9InitAfterCallHook()
{
    __asm
    {
        // Use an indirect call: 05EA600h is a game VA, not a relative displacement.
        // Preserve ECX because the game's custom ABI leaves it intact.
        push ecx
        mov ecx, 05EA600h
        call ecx       // original custom ABI: EAX=DLL name, EDX=window/context
        pop ecx
        push eax       // preserve the original return value
        pushfd
        // D3D9 can refresh this temporary per-device table before returning
        // from dx9_init. Reapply the known hooks at the stable return point.
        pushad
        call RearmDeviceHooksAfterDx9Init
        popad
        pushad
        call InstallOrMaintainGammaSetterHook
        popad
        popfd
        pop eax
        ret
    }
}
#else
inline int Dx9InitAfterCallHook() { return 0; }
#endif

inline bool InstallDx9InitReturnHook()
{
#if !defined(_M_IX86)
    return false;
#else
    static bool installed = false;
    if (installed)
        return true;

    // Verified callsite in sub_5EAA50: E8 18 FA FF FF -> sub_5EA600.
    const BYTE expected[5] = { 0xE8, 0x18, 0xFA, 0xFF, 0xFF };
    auto* site = reinterpret_cast<const BYTE*>(static_cast<uintptr_t>(0x005EABE3));
    if (!IsReadableRange(site, sizeof(expected)) || memcmp(site, expected, sizeof(expected)) != 0)
    {
        return false;
    }
    injector::MakeCALL(0x005EABE3, Dx9InitAfterCallHook, true);
    installed = true;
    return true;
#endif
}

inline bool EnsureCompilerLoaded()
{
    if (g_compilerModule)
        return true;

    const wchar_t* candidates[] = {
        L"d3dcompiler_47.dll", L"d3dcompiler_46.dll", L"d3dcompiler_43.dll", L"d3dcompiler_42.dll"
    };
    for (const wchar_t* name : candidates)
    {
        HMODULE module = GetModuleHandleW(name);
        if (!module)
            module = LoadLibraryW(name);
        if (module && GetProcAddress(module, "D3DCompile"))
        {
            g_compilerModule = module;
            return true;
        }
    }
    return false;
}

inline bool CreateGammaShader(IDirect3DDevice9* device)
{
    if (g_gammaShader)
        return true;
    if (!EnsureCompilerLoaded())
    {
        return false;
    }

    auto compile = reinterpret_cast<D3DCompileFn>(GetProcAddress(g_compilerModule, "D3DCompile"));
    if (!compile)
        return false;

    static const char shaderSource[] = R"HLSL(
        sampler2D SourceSampler : register(s0);
        sampler2D RampSampler   : register(s1);

        float4 main(float2 uv : TEXCOORD0) : COLOR0
        {
            float4 color = tex2D(SourceSampler, uv);
            float2 redUV   = float2(color.r * 0.99609375 + 0.001953125, 0.5);
            float2 greenUV = float2(color.g * 0.99609375 + 0.001953125, 0.5);
            float2 blueUV  = float2(color.b * 0.99609375 + 0.001953125, 0.5);
            float red   = tex2D(RampSampler, redUV).r;
            float green = tex2D(RampSampler, greenUV).g;
            float blue  = tex2D(RampSampler, blueUV).b;
            return float4(red, green, blue, color.a);
        }
    )HLSL";

    ID3DBlob* bytecode = nullptr;
    ID3DBlob* errors = nullptr;
    const HRESULT compileResult = compile(shaderSource, sizeof(shaderSource) - 1,
        "CrashPatch_GammaRamp_PostProcess", nullptr, nullptr, "main", "ps_2_0",
        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bytecode, &errors);

    if (FAILED(compileResult) || !bytecode)
    {
        if (errors) errors->Release();
        if (bytecode) bytecode->Release();
        return false;
    }
    if (errors) errors->Release();

    const HRESULT createResult = device->CreatePixelShader(
        static_cast<const DWORD*>(bytecode->GetBufferPointer()), &g_gammaShader);
    bytecode->Release();
    if (FAILED(createResult) || !g_gammaShader)
    {
        return false;
    }
    return true;
}

inline void ReleaseFrameResources()
{
    if (g_frameSurface) { g_frameSurface->Release(); g_frameSurface = nullptr; }
    if (g_frameTexture) { g_frameTexture->Release(); g_frameTexture = nullptr; }
    g_frameWidth = 0;
    g_frameHeight = 0;
    g_frameFormat = D3DFMT_UNKNOWN;
}

inline void ReleaseDeviceResources()
{
    ReleaseFrameResources();
    if (g_rampTexture) { g_rampTexture->Release(); g_rampTexture = nullptr; }
    if (g_gammaShader) { g_gammaShader->Release(); g_gammaShader = nullptr; }
    g_uploadedRampRevision = 0;
}

inline bool EnsureRampTexture(IDirect3DDevice9* device)
{
    if (g_rampTexture)
        return true;
    const HRESULT hr = device->CreateTexture(256, 1, 1, D3DUSAGE_DYNAMIC,
        D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &g_rampTexture, nullptr);
    if (FAILED(hr) || !g_rampTexture)
        return false;
    g_uploadedRampRevision = 0;
    return true;
}

inline bool UpdateRampTexture(unsigned long long revision, const GameGammaRamp& ramp)
{
    if (!g_rampTexture)
        return false;
    if (revision == g_uploadedRampRevision)
        return true;

    D3DLOCKED_RECT locked{};
    if (FAILED(g_rampTexture->LockRect(0, &locked, nullptr, D3DLOCK_DISCARD)))
        return false;

    constexpr LONG kRampRowBytes = 256 * static_cast<LONG>(sizeof(DWORD));
    if (!locked.pBits || locked.Pitch < kRampRowBytes)
    {
        g_rampTexture->UnlockRect(0);
        return false;
    }

    const bool byteTimes255 = UsesByteTimes255Encoding(ramp);
    auto* row = static_cast<DWORD*>(locked.pBits);
    for (unsigned int i = 0; i < 256; ++i)
    {
        const DWORD red = GammaRampWordToByte(ramp.red[i], byteTimes255);
        const DWORD green = GammaRampWordToByte(ramp.green[i], byteTimes255);
        const DWORD blue = GammaRampWordToByte(ramp.blue[i], byteTimes255);
        row[i] = 0xFF000000u | (red << 16) | (green << 8) | blue;
    }

    const HRESULT unlockHr = g_rampTexture->UnlockRect(0);
    if (FAILED(unlockHr))
    {
        return false;
    }
    g_uploadedRampRevision = revision;
    return true;
}

inline bool EnsureFrameTexture(IDirect3DDevice9* device, const D3DSURFACE_DESC& desc)
{
    if (g_frameTexture && g_frameWidth == desc.Width && g_frameHeight == desc.Height && g_frameFormat == desc.Format)
        return true;

    ReleaseFrameResources();
    const HRESULT textureResult = device->CreateTexture(desc.Width, desc.Height, 1,
        D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &g_frameTexture, nullptr);
    if (FAILED(textureResult) || !g_frameTexture)
        return false;

    const HRESULT surfaceResult = g_frameTexture->GetSurfaceLevel(0, &g_frameSurface);
    if (FAILED(surfaceResult) || !g_frameSurface)
    {
        ReleaseFrameResources();
        return false;
    }

    g_frameWidth = desc.Width;
    g_frameHeight = desc.Height;
    g_frameFormat = desc.Format;
    return true;
}

inline void ApplyGammaPostProcess(IDirect3DDevice9* device, IDirect3DSwapChain9* presentingSwapChain = nullptr)
{
    if (g_gammaResetInProgress.load(std::memory_order_acquire))
        return;
    if (!g_enabled.load(std::memory_order_acquire))
    {
        return;
    }
    if (!device || device != g_device)
    {
        return;
    }
    if (!g_latestRampReady.load(std::memory_order_acquire))
    {
        return;
    }

    // Bake the captured curve into the backbuffer in every presentation mode.
    // Keep the hardware LUT neutral so screenshots and display output cannot
    // receive the same game gamma curve a second time.
    EnsureHardwareGammaNeutralized(device);

    GameGammaRamp ramp{};
    unsigned long long revision = 0;
    AcquireSRWLockShared(&g_rampLock);
    ramp = g_latestRamp;
    revision = g_rampRevision.load(std::memory_order_relaxed);
    ReleaseSRWLockShared(&g_rampLock);

    D3DCAPS9 caps{};
    const HRESULT capsHr = device->GetDeviceCaps(&caps);
    if (FAILED(capsHr))
    {
        return;
    }
    if (caps.PixelShaderVersion < D3DPS_VERSION(2, 0))
    {
        return;
    }

    IDirect3DSurface9* backBuffer = nullptr;
    const HRESULT backBufferHr = presentingSwapChain
        ? presentingSwapChain->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)
        : device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
    if (FAILED(backBufferHr) || !backBuffer)
    {
        if (backBuffer) backBuffer->Release();
        return;
    }

    D3DSURFACE_DESC desc{};
    const HRESULT descHr = backBuffer->GetDesc(&desc);
    if (FAILED(descHr) || !desc.Width || !desc.Height || desc.Format == D3DFMT_UNKNOWN)
    {
        backBuffer->Release();
        return;
    }

    if (!CreateGammaShader(device))
    {
        backBuffer->Release();
        return;
    }
    if (!EnsureRampTexture(device))
    {
        backBuffer->Release();
        return;
    }
    if (!EnsureFrameTexture(device, desc))
    {
        backBuffer->Release();
        return;
    }
    if (!UpdateRampTexture(revision, ramp))
    {
        backBuffer->Release();
        return;
    }

    // Copy the unmodified backbuffer before binding it as the output target.
    const HRESULT copyHr = device->StretchRect(backBuffer, nullptr, g_frameSurface, nullptr, D3DTEXF_NONE);
    if (FAILED(copyHr))
    {
        backBuffer->Release();
        return;
    }

    IDirect3DSurface9* oldRenderTarget = nullptr;
    IDirect3DSurface9* oldDepthSurface = nullptr;
    const HRESULT targetHr = device->GetRenderTarget(0, &oldRenderTarget);
    if (FAILED(targetHr) || !oldRenderTarget)
    {
        if (oldRenderTarget) oldRenderTarget->Release();
        backBuffer->Release();
        return;
    }
    device->GetDepthStencilSurface(&oldDepthSurface); // no depth surface is valid for some swap-chain setups

    IDirect3DStateBlock9* stateBlock = nullptr;
    const HRESULT stateBlockHr = device->CreateStateBlock(D3DSBT_ALL, &stateBlock);
    if (FAILED(stateBlockHr) || !stateBlock)
    {
        if (stateBlock) stateBlock->Release();
        if (oldRenderTarget) oldRenderTarget->Release();
        if (oldDepthSurface) oldDepthSurface->Release();
        backBuffer->Release();
        return;
    }
    const HRESULT captureStateHr = stateBlock->Capture();
    if (FAILED(captureStateHr))
    {
        stateBlock->Release();
        if (oldRenderTarget) oldRenderTarget->Release();
        if (oldDepthSurface) oldDepthSurface->Release();
        backBuffer->Release();
        return;
    }

    bool sceneStarted = false;
    HRESULT hr = device->SetRenderTarget(0, backBuffer);
    if (SUCCEEDED(hr))
        hr = device->SetDepthStencilSurface(nullptr);

    D3DVIEWPORT9 viewport{};
    viewport.X = 0;
    viewport.Y = 0;
    viewport.Width = desc.Width;
    viewport.Height = desc.Height;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    if (SUCCEEDED(hr))
        hr = device->SetViewport(&viewport);

    if (SUCCEEDED(hr))
    {
        hr = device->BeginScene();
        sceneStarted = SUCCEEDED(hr);
    }

    if (sceneStarted)
    {
        device->SetPixelShader(g_gammaShader);
        device->SetVertexShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        device->SetTexture(0, g_frameTexture);
        device->SetTexture(1, g_rampTexture);

        for (DWORD sampler = 0; sampler < 2; ++sampler)
        {
            device->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetSamplerState(sampler, D3DSAMP_SRGBTEXTURE, FALSE);
        }

        device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS,
            desc.MultiSampleType == D3DMULTISAMPLE_NONE ? FALSE : TRUE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
        device->SetRenderState(D3DRS_COLORWRITEENABLE,
            D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
            D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);

        const float width = static_cast<float>(desc.Width);
        const float height = static_cast<float>(desc.Height);
        // D3D9 XYZRHW vertices use the half-pixel convention. UVs must
        // span [0,1] at the quad edges so pixel centers sample texel centers.
        const float u0 = 0.0f;
        const float v0 = 0.0f;
        const float u1 = 1.0f;
        const float v1 = 1.0f;
        const QuadVertex quad[4] = {
            { -0.5f,       -0.5f,        0.0f, 1.0f, u0, v0 },
            { width - 0.5f, -0.5f,        0.0f, 1.0f, u1, v0 },
            { -0.5f,        height - 0.5f, 0.0f, 1.0f, u0, v1 },
            { width - 0.5f, height - 0.5f, 0.0f, 1.0f, u1, v1 }
        };

        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(QuadVertex));
        device->EndScene();
    }

    // Restore all original state after our private scene. Render-target
    // surfaces are restored explicitly as D3D9 state blocks are not relied
    // on for COM surface ownership.
    stateBlock->Apply();
    if (oldRenderTarget)
        device->SetRenderTarget(0, oldRenderTarget);
    if (oldDepthSurface)
        device->SetDepthStencilSurface(oldDepthSurface);

    stateBlock->Release();
    if (oldRenderTarget) oldRenderTarget->Release();
    if (oldDepthSurface) oldDepthSurface->Release();
    backBuffer->Release();

}

inline HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* device, const RECT* sourceRect,
    const RECT* destinationRect, HWND destinationWindow, const RGNDATA* dirtyRegion)
{
    GammaRenderGuard renderGuard;
    const bool ownsPresentGuard = !g_insideGammaPresent;
    if (ownsPresentGuard)
    {
        g_insideGammaPresent = true;
        if (!g_gammaResetInProgress.load(std::memory_order_acquire))
            ApplyGammaPostProcess(device);
    }
    const HRESULT hr = g_originalPresent
        ? g_originalPresent(device, sourceRect, destinationRect, destinationWindow, dirtyRegion)
        : D3DERR_INVALIDCALL;
    if (ownsPresentGuard)
        g_insideGammaPresent = false;
    return hr;
}

inline HRESULT STDMETHODCALLTYPE HookSwapChainPresent(IDirect3DSwapChain9* swapChain,
    const RECT* sourceRect, const RECT* destinationRect, HWND destinationWindow,
    const RGNDATA* dirtyRegion, DWORD flags)
{
    GammaRenderGuard renderGuard;
    SwapChainPresentFn original = nullptr;
    bool tracked = false;
    if (swapChain == g_defaultSwapChain)
    {
        tracked = true;
        original = g_originalSwapChainPresent;
    }
    else if (AdditionalSwapChainHook* record = FindAdditionalSwapChainHook(swapChain))
    {
        tracked = true;
        original = record->originalPresent;
    }
    if (!original && IsReadableRange(swapChain, sizeof(void*)))
    {
        void** vtable = *reinterpret_cast<void***>(swapChain);
        if (IsReadableRange(vtable, 4 * sizeof(void*)))
            original = FindOriginalSwapChainPresentForSlot(&vtable[3]);
    }

    if (!original)
        return D3DERR_INVALIDCALL; // a hooked slot without its saved original is unsafe to chain


    const bool ownsPresentGuard = !g_insideGammaPresent;
    if (tracked && g_device && ownsPresentGuard)
    {
        g_insideGammaPresent = true;
        if (!g_gammaResetInProgress.load(std::memory_order_acquire))
            ApplyGammaPostProcess(g_device, swapChain);
    }
    const HRESULT hr = original
        ? original(swapChain, sourceRect, destinationRect, destinationWindow, dirtyRegion, flags)
        : D3DERR_INVALIDCALL;
    if (ownsPresentGuard)
        g_insideGammaPresent = false;
    return hr;
}

inline void MaintainGammaRamp()
{
    GammaRenderGuard renderGuard;
    if (g_enabled.load(std::memory_order_acquire))
    {
        if (!g_screenshotWriterHookInstalled.load(std::memory_order_acquire))
            InstallScreenshotGammaLutBypassHook();

        // Recover when ModLoader loads CrashPatch late or replaces the
        // executable's LoadLibraryA import after our initial DllMain hook.
        MaintainLoaderCaptureHooks();

        // Do not throttle this check: a runtime/overlay that replaces the
        // device vtable entries is detected on the next maintenance pass.
        // CrashPatch's existing loop sleeps for 10 ms between passes.
        if (g_device)
            EnsureDeviceMethodHooksPresent();
        InstallOrMaintainGammaSetterHook();
    }
}

inline void RestoreHardwareGammaRampForUnload()
{
    if (!g_device || !g_originalSetGammaRamp ||
        !g_hardwareGammaNeutralized.load(std::memory_order_acquire) ||
        !g_lastHardwareGammaRampReady.load(std::memory_order_acquire))
        return;

    D3DGAMMARAMP savedRamp{};
    UINT swapChain = 0;
    DWORD flags = 0;
    AcquireSRWLockShared(&g_hardwareGammaRestoreLock);
    savedRamp = g_lastHardwareGammaRamp;
    swapChain = g_lastHardwareGammaSwapChain;
    flags = g_lastHardwareGammaFlags;
    ReleaseSRWLockShared(&g_hardwareGammaRestoreLock);

    // Use the saved native method directly: the SetGammaRamp vtable slot is
    // still hooked at this point, but we must restore the unmodified curve.
    g_originalSetGammaRamp(g_device, swapChain, flags, &savedRamp);
    g_hardwareGammaNeutralized.store(false, std::memory_order_release);
}

inline void Shutdown()
{
    RestoreScreenshotGammaLutBypassHook();
    RestoreHardwareGammaRampForUnload();
    g_enabled.store(false, std::memory_order_release);
    RestoreFactoryCreateDeviceSlotHook();

    if (g_wrapperObject && g_wrapperOriginalVtable && IsReadableRange(g_wrapperObject, sizeof(void*)) &&
        *reinterpret_cast<void***>(g_wrapperObject) == g_wrapperVtable)
        SwapObjectVtable(g_wrapperObject, reinterpret_cast<void**>(g_wrapperOriginalVtable), g_wrapperVtable);

    if (g_device)
    {
        ReleaseDeviceResources();
        RestoreDeviceMethodHooks();
    }

    if (g_dx9Create9Slot && IsReadableRange(g_dx9Create9Slot, sizeof(void*)) &&
        *g_dx9Create9Slot == reinterpret_cast<void*>(&HookDirect3DCreate9))
    {
        void* ignored = nullptr;
        void* restoreTarget = g_d3d9Create9EntryHooked.load(std::memory_order_acquire)
            ? static_cast<void*>(g_d3d9Create9Target)
            : reinterpret_cast<void*>(g_originalDirect3DCreate9);
        ReplaceImportSlot(g_dx9Create9Slot, restoreTarget, &ignored);
    }
    RestoreD3D9Create9EntryHook();

    if (g_gameLoadLibrarySlot && IsReadableRange(g_gameLoadLibrarySlot, sizeof(void*)) &&
        *g_gameLoadLibrarySlot == reinterpret_cast<void*>(&HookLoadLibraryA))
    {
        void* ignored = nullptr;
        ReplaceImportSlot(g_gameLoadLibrarySlot, reinterpret_cast<void*>(g_originalLoadLibraryA), &ignored);
    }

    g_dx9Create9Slot = nullptr;
    g_dx9Module = nullptr;
    g_gameLoadLibrarySlot = nullptr;
    g_wrapperObject = nullptr;
    g_wrapperOriginalVtable = nullptr;
    g_device = nullptr;
    g_deviceOriginalVtable = nullptr;
    g_originalGammaSetter = nullptr;
}