#pragma once

#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace AnimatedVegetationPatch
{
    constexpr DWORD kFieldObjectVTable = 0x007071B4;
    constexpr DWORD kVegetationDefinitionVTable = 0x007072A4;
    constexpr DWORD kNativeWorldRender = 0x00638390;
    constexpr DWORD kNativeVegetationPrepare = 0x00638030;
    constexpr DWORD kNativeVegetationSubmit = 0x00638250;
    constexpr DWORD kOrdinaryMeshRefreshCallSite = 0x00638080;
    constexpr DWORD kNativeOrdinaryMeshRefresh = 0x005E96E0;
    constexpr BYTE kOrdinaryMeshRefreshCallBytes[5] = {
        0xE8, 0x5B, 0x16, 0xFB, 0xFF
    };

    constexpr DWORD kWorldRenderHookSite = kNativeWorldRender;
    constexpr DWORD kWorldRenderHookResume = kNativeWorldRender + 6;
    constexpr DWORD kVegetationSubmitHookSite = kNativeVegetationSubmit;
    constexpr DWORD kVegetationSubmitHookResume = kNativeVegetationSubmit + 6;

    constexpr BYTE kWorldRenderPrologue[6] = {
        0x53, 0x51, 0x52, 0x56, 0x57, 0x55
    };
    constexpr BYTE kVegetationSubmitPrologue[6] = {
        0x53, 0x51, 0x52, 0x56, 0x89, 0xC3
    };

    constexpr std::uintptr_t kRecordDefinitionOffset = 0x04;
    constexpr std::uintptr_t kWindBendOffset = 0x950;
    constexpr std::uintptr_t kWindBendSpeedOffset = 0x954;
    constexpr std::uintptr_t kInstanceCountOffset = 0x982;
    constexpr std::uintptr_t kInstanceArrayInlineOffset = 0x988;
    constexpr std::uintptr_t kPreparedFlagOffset = 0x931;
    constexpr std::uintptr_t kInstanceMatrixOffset = 0x1A8;

    constexpr DWORD kBuildRotationX = 0x005F8F00;
    constexpr DWORD kBuildRotationY = 0x005F8FE0;
    constexpr DWORD kMultiplyMatrix = 0x005F8610;
    constexpr std::uintptr_t kMatrixStackPointer = 0x007DC5E4;
    constexpr DWORD kNativeExpandVegetationTriangles = 0x005E8F50;
    constexpr DWORD kNativeLockVegetationVertexBuffer = 0x00634950;
    constexpr DWORD kNativeUnlockVegetationVertexBuffer = 0x00634970;
    constexpr DWORD kRendererGlobalPointer = 0x007CF700;
    constexpr DWORD kGeometryCacheEntries = 1024;
    constexpr DWORD kGeometryCacheProbeCount = 48;
    constexpr DWORD kGeometryCacheMaxBytes = 96u * 1024u * 1024u;
    constexpr DWORD kGeometryCacheMaxSingleMeshBytes = 8u * 1024u * 1024u;
    constexpr DWORD kFrameCacheEntries = 16384;
    constexpr DWORD kFrameCacheProbeCount = 32;
    constexpr DWORD kStaticMaterialCacheEntries = 65536;
    constexpr DWORD kStaticMaterialCacheMask = kStaticMaterialCacheEntries - 1;
    constexpr DWORD kMaxInstancesPerObject = 0x7FFF;
    inline volatile LONG g_updateIntervalMs = 0;
    inline volatile LONG g_enabled = 0;
    inline volatile LONG g_installState = 0;
    inline volatile LONG g_meshRefreshSuppressionThreadId = 0;
    inline volatile LONG g_raceContextBits = 0;

    inline volatile LONG g_geometryCacheBytes = 0;
    constexpr DWORD kWindTrigTableSize = 4096;
    constexpr DWORD kWindTrigTableMask = kWindTrigTableSize - 1;
    inline float g_windSineTable[kWindTrigTableSize + 1]{};

    inline volatile LONG g_lastWorldPassSerial = 0;
    inline volatile LONG g_raceTimerTicks = 0;
    inline volatile LONG g_raceTimerValid = 0;
    inline DWORD g_worldRenderTrampolineAddress = 0;
    inline DWORD g_vegetationSubmitTrampolineAddress = 0;
    inline SRWLOCK g_matrixScratchLock = SRWLOCK_INIT;
    inline SRWLOCK g_geometryCacheLock = SRWLOCK_INIT;

    struct SavedInstanceMatrix
    {
        DWORD record;
        DWORD definition;
        DWORD mesh;
        DWORD bufferWrapper;// dynamic vertex-buffer wrapper stored at record +0x1F0
        DWORD sourceVertices;
        DWORD sourceTriangles;
        DWORD packedMeshCounts;
        DWORD triangleCount;
        DWORD geometryBytes;
        DWORD positionBytes;
        DWORD meshVertexCount;
        DWORD indexedBytes;
        DWORD vertexCount;
        DWORD materialMode;
        DWORD windActive;
        float matrix[16];
        float windBasis[9];
        float windMatrix[16];
        DWORD isAffine;
        float bend;
        float speed;
        float phase;
    };

    struct FrameCacheEntry
    {
        DWORD object;
        DWORD serial;
    };

    struct GeometryCacheEntry
    {
        DWORD mesh;
        DWORD sourceVertices;
        DWORD sourceTriangles;
        DWORD packedMeshCounts;
        DWORD geometryBytes;
        DWORD meshVertexCount;
        DWORD expandedVertexCount;
        DWORD indexed;
        BYTE* geometryData;
    };

    struct PositionTemplateView
    {
        BYTE* data;
        bool indexed;
        bool transient;
    };

    struct StaticMaterialCacheEntry
    {
        DWORD record;
        DWORD definition;
        DWORD bufferWrapper;
        DWORD materialValue;
    };

    inline BYTE* g_transformedPositionScratch = nullptr;
    inline DWORD g_transformedPositionScratchBytes = 0;

    inline SavedInstanceMatrix* g_savedMatrices = nullptr;
    inline DWORD g_savedMatrixCapacity = 0;
    inline FrameCacheEntry g_frameCache[kFrameCacheEntries]{};
    inline GeometryCacheEntry g_geometryCache[kGeometryCacheEntries]{};
    inline StaticMaterialCacheEntry g_staticMaterialCache[kStaticMaterialCacheEntries]{};
    inline SRWLOCK g_frameCacheLock = SRWLOCK_INIT;

    inline void InitializeWindTrigTable()
    {
        constexpr double kTwoPiDouble = 6.283185307179586476925286766559;
        for (DWORD i = 0; i < kWindTrigTableSize; ++i)
        {
            const double angle = kTwoPiDouble * static_cast<double>(i) /
                static_cast<double>(kWindTrigTableSize);
            g_windSineTable[i] = static_cast<float>(std::sin(angle));
        }
        g_windSineTable[kWindTrigTableSize] = g_windSineTable[0];
    }

    inline bool GetWindTrigTablePosition(float radians, DWORD& index, float& fraction)
    {
        if (!std::isfinite(radians))
            return false;

        constexpr double kTwoPiDouble = 6.283185307179586476925286766559;
        constexpr double kTableScaleDouble =
            static_cast<double>(kWindTrigTableSize) / kTwoPiDouble;
        double scaled = static_cast<double>(radians) * kTableScaleDouble;
        if (scaled > 100000000.0 || scaled < -100000000.0)
        {
            const double wrapped = std::fmod(static_cast<double>(radians), kTwoPiDouble);
            scaled = wrapped * kTableScaleDouble;
        }

        int base = static_cast<int>(scaled);
        if (static_cast<double>(base) > scaled)
            --base;

        fraction = static_cast<float>(scaled - static_cast<double>(base));
        index = static_cast<DWORD>(base) & kWindTrigTableMask;
        return true;
    }

    inline float FastWindSin(float radians)
    {
        DWORD index = 0;
        float fraction = 0.0f;
        if (!GetWindTrigTablePosition(radians, index, fraction))
            return radians;

        const float a = g_windSineTable[index];
        const float b = g_windSineTable[index + 1];
        return a + (b - a) * fraction;
    }

    inline void FastWindSinCos(float radians, float& sine, float& cosine)
    {
        DWORD index = 0;
        float fraction = 0.0f;
        if (!GetWindTrigTablePosition(radians, index, fraction))
        {
            sine = radians;
            cosine = radians;
            return;
        }

        const float sinA = g_windSineTable[index];
        const float sinB = g_windSineTable[index + 1];
        sine = sinA + (sinB - sinA) * fraction;

        const DWORD cosineIndex = (index + kWindTrigTableSize / 4) & kWindTrigTableMask;
        const float cosA = g_windSineTable[cosineIndex];
        const float cosB = g_windSineTable[cosineIndex + 1];
        cosine = cosA + (cosB - cosA) * fraction;
    }

    inline void SetEnabled(bool enabled)
    {
        InterlockedExchange(&g_enabled, enabled ? 1 : 0);
    }

    inline void SetUpdateInterval(DWORD updateIntervalMs)
    {
        if (updateIntervalMs != 0 && updateIntervalMs < 10) updateIntervalMs = 10;
        if (updateIntervalMs > 250) updateIntervalMs = 250;
        InterlockedExchange(&g_updateIntervalMs, static_cast<LONG>(updateIntervalMs));
    }

    inline float RaceTimerSeconds()
    {
        const LONG ticks = InterlockedCompareExchange(&g_raceTimerTicks, 0, 0);
        return static_cast<float>(ticks) * 0.01f;
    }

    inline void ClearGeometryTemplateCache()
    {
        AcquireSRWLockExclusive(&g_geometryCacheLock);
        for (DWORD i = 0; i < kGeometryCacheEntries; ++i)
        {
            if (g_geometryCache[i].geometryData)
                HeapFree(GetProcessHeap(), 0, g_geometryCache[i].geometryData);
            g_geometryCache[i] = {};
        }
        InterlockedExchange(&g_geometryCacheBytes, 0);
        ReleaseSRWLockExclusive(&g_geometryCacheLock);
    }

    inline DWORD HashStaticMaterialRecord(DWORD record)
    {
        DWORD value = record >> 4;
        value ^= value >> 16;
        value *= 0x7FEB352Du;
        value ^= value >> 15;
        value *= 0x846CA68Bu;
        value ^= value >> 16;
        return value & kStaticMaterialCacheMask;
    }

    inline bool StaticMaterialAlreadyCurrent(const SavedInstanceMatrix& saved,
        DWORD materialValue)
    {
        const StaticMaterialCacheEntry& entry =
            g_staticMaterialCache[HashStaticMaterialRecord(saved.record)];
        return entry.record == saved.record &&
            entry.definition == saved.definition &&
            entry.bufferWrapper == saved.bufferWrapper &&
            entry.materialValue == materialValue;
    }

    inline void RememberStaticMaterial(const SavedInstanceMatrix& saved,
        DWORD materialValue)
    {
        StaticMaterialCacheEntry& entry =
            g_staticMaterialCache[HashStaticMaterialRecord(saved.record)];
        entry.record = saved.record;
        entry.definition = saved.definition;
        entry.bufferWrapper = saved.bufferWrapper;
        entry.materialValue = materialValue;
    }

    inline void ClearStaticMaterialCache()
    {
        AcquireSRWLockExclusive(&g_matrixScratchLock);
        std::memset(g_staticMaterialCache, 0, sizeof(g_staticMaterialCache));
        ReleaseSRWLockExclusive(&g_matrixScratchLock);
    }

    static __declspec(noinline) void BeginWorldRenderPass()
    {
        const LONG serial = InterlockedIncrement(&g_lastWorldPassSerial);
        const DWORD raceContext = static_cast<DWORD>(CDRace());
        const LONG oldRaceContext = InterlockedExchange(&g_raceContextBits, static_cast<LONG>(raceContext));
        const LONG oldTimerValid = InterlockedCompareExchange(&g_raceTimerValid, 0, 0);
        const LONG oldTimerTicks = InterlockedCompareExchange(&g_raceTimerTicks, 0, 0);

        if (raceContext != static_cast<DWORD>(oldRaceContext))
        {
            ClearGeometryTemplateCache();
            ClearStaticMaterialCache();
            AcquireSRWLockExclusive(&g_frameCacheLock);
            std::memset(g_frameCache, 0, sizeof(g_frameCache));
            ReleaseSRWLockExclusive(&g_frameCacheLock);
        }

        if (raceContext != 0)
        {
            const int raceTicks = GetRaceTimer();
            if (oldTimerValid && raceTicks < oldTimerTicks)
            {
                ClearGeometryTemplateCache();
                ClearStaticMaterialCache();
            }
            InterlockedExchange(&g_raceTimerTicks, static_cast<LONG>(raceTicks));
            InterlockedExchange(&g_raceTimerValid, 1);
        }
        else
        {
            InterlockedExchange(&g_raceTimerTicks, 0);
            InterlockedExchange(&g_raceTimerValid, 0);
        }

        if (serial == 0)
        {
            AcquireSRWLockExclusive(&g_frameCacheLock);
            std::memset(g_frameCache, 0, sizeof(g_frameCache));
            ReleaseSRWLockExclusive(&g_frameCacheLock);
            InterlockedExchange(&g_lastWorldPassSerial, 1);
        }
    }

    inline bool ShouldRebuildThisInterval(DWORD object, DWORD intervalSerial)
    {
        bool shouldRebuild = true;
        AcquireSRWLockExclusive(&g_frameCacheLock);
        const DWORD start = ((object >> 4) ^ (object >> 13)) & (kFrameCacheEntries - 1);
        FrameCacheEntry* oldestEntry = nullptr;
        DWORD oldestAge = 0;

        for (DWORD probe = 0; probe < kFrameCacheProbeCount; ++probe)
        {
            FrameCacheEntry& entry = g_frameCache[(start + probe) & (kFrameCacheEntries - 1)];
            if (entry.object == object)
            {
                if (entry.serial == intervalSerial)
                    shouldRebuild = false;
                else
                    entry.serial = intervalSerial;
                ReleaseSRWLockExclusive(&g_frameCacheLock);
                return shouldRebuild;
            }

            if (entry.object == 0)
            {
                entry.object = object;
                entry.serial = intervalSerial;
                ReleaseSRWLockExclusive(&g_frameCacheLock);
                return true;
            }

            const DWORD age = intervalSerial - entry.serial;
            if (!oldestEntry || age > oldestAge)
            {
                oldestEntry = &entry;
                oldestAge = age;
            }
        }
        if (oldestEntry)
        {
            oldestEntry->object = object;
            oldestEntry->serial = intervalSerial;
        }
        ReleaseSRWLockExclusive(&g_frameCacheLock);
        return shouldRebuild;
    }

    inline bool EnsureMatrixScratch(DWORD count)
    {
        if (count <= g_savedMatrixCapacity)
            return true;

        const SIZE_T bytes = static_cast<SIZE_T>(count) * sizeof(SavedInstanceMatrix);
        void* replacement = g_savedMatrices
            ? HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, g_savedMatrices, bytes)
            : HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes);
        if (!replacement)
            return false;

        g_savedMatrices = static_cast<SavedInstanceMatrix*>(replacement);
        g_savedMatrixCapacity = count;
        return true;
    }

    inline void BuildWindRotations(float angleY, float angleX, float* rotationY, float* rotationX)
    {
        __asm
        {
            mov eax, rotationY
            push angleY
            mov ecx, 005F8FE0h
            call ecx

            mov eax, rotationX
            push angleX
            mov ecx, 005F8F00h
            call ecx
        }
    }

    inline void MultiplyInstanceMatrix(float* matrix, float* rotation)
    {
        __asm
        {
            mov eax, matrix
            mov edx, rotation
            mov ecx, 005F8610h
            call ecx
        }
    }
    inline float RandomInstanceWindPhase(DWORD record, DWORD definition, float speed)
    {
        if (speed == 0.0f)
            return 0.0f;

        DWORD seed = record ^ (definition + 0x9E3779B9u);
        seed ^= seed >> 16;
        seed *= 0x7FEB352Du;
        seed ^= seed >> 15;
        seed *= 0x846CA68Bu;
        seed ^= seed >> 16;
        constexpr double kTwoPi = 6.283185307179586476925286766559;
        const double unit = static_cast<double>(seed & 0x00FFFFFFu) / 16777216.0;
        const double phase = unit * kTwoPi;
        return static_cast<float>(speed < 0.0f ? -phase : phase);
    }

    inline bool IsGamePointerRange(DWORD pointer, DWORD bytes)
    {
        return pointer >= 0x10000u && pointer <= 0x7FFF0000u &&
            bytes <= 0x7FFF0000u - pointer;
    }

    inline DWORD HashGeometryMesh(DWORD mesh)
    {
        DWORD value = mesh >> 4;
        value ^= value >> 16;
        value *= 0x7FEB352Du;
        value ^= value >> 15;
        value *= 0x846CA68Bu;
        value ^= value >> 16;
        return value & (kGeometryCacheEntries - 1);
    }

    inline int FindGeometryCacheEntry(DWORD mesh, DWORD sourceVertices,
        DWORD sourceTriangles, DWORD packedCounts, DWORD* freeSlot)
    {
        const DWORD start = HashGeometryMesh(mesh);
        if (freeSlot) *freeSlot = 0xFFFFFFFFu;
        for (DWORD probe = 0; probe < kGeometryCacheProbeCount; ++probe)
        {
            const DWORD index = (start + probe) & (kGeometryCacheEntries - 1);
            const GeometryCacheEntry& entry = g_geometryCache[index];
            if (entry.mesh == mesh)
            {
                if (entry.sourceVertices == sourceVertices &&
                    entry.sourceTriangles == sourceTriangles &&
                    entry.packedMeshCounts == packedCounts)
                    return static_cast<int>(index);
                if (freeSlot) *freeSlot = index;
                return -1;
            }
            if (entry.mesh == 0)
            {
                if (freeSlot) *freeSlot = index;
                return -1;
            }
        }
        return -1;
    }

    inline bool ExpandGeometryTemplateNative(DWORD triangleCount, DWORD sourceVertices,
        DWORD sourceTriangles, BYTE* output)
    {
        if (!triangleCount || !output)
            return false;
        __asm
        {
            push ebx
            push 1
            mov eax, triangleCount
            mov edx, sourceVertices
            mov ecx, sourceTriangles
            mov ebx, output
            mov esi, 005E8F50h
            call esi
            pop ebx
        }
        return true;
    }
    inline bool BuildIndexedPositionTemplate(const SavedInstanceMatrix& saved,
        BYTE*& data, DWORD& dataBytes)
    {
        data = nullptr;
        dataBytes = 0;
        if (!saved.meshVertexCount || !saved.vertexCount ||
            saved.meshVertexCount > 0xFFFFu ||
            static_cast<unsigned long long>(saved.meshVertexCount) * 4ull >
                static_cast<unsigned long long>(saved.vertexCount) * 3ull)
            return false;

        const unsigned long long uniqueBytes64 =
            static_cast<unsigned long long>(saved.meshVertexCount) * 0x0Cu;
        const unsigned long long indexBytes64 =
            static_cast<unsigned long long>(saved.vertexCount) * sizeof(WORD);
        const unsigned long long totalBytes64 = uniqueBytes64 + indexBytes64;
        if (totalBytes64 >= saved.positionBytes ||
            totalBytes64 > kGeometryCacheMaxSingleMeshBytes ||
            totalBytes64 > 0xFFFFFFFFull)
            return false;

        const DWORD uniqueBytes = static_cast<DWORD>(uniqueBytes64);
        const DWORD indexBytes = static_cast<DWORD>(indexBytes64);
        const DWORD totalBytes = static_cast<DWORD>(totalBytes64);
        BYTE* allocation = static_cast<BYTE*>(HeapAlloc(GetProcessHeap(), 0, totalBytes));
        if (!allocation)
            return false;

        for (DWORD vertex = 0; vertex < saved.meshVertexCount; ++vertex)
        {
            const BYTE* source = reinterpret_cast<const BYTE*>(
                static_cast<std::uintptr_t>(saved.sourceVertices) + vertex * 0x20u);
            std::memcpy(allocation + vertex * 0x0Cu, source, 0x0Cu);
        }

        WORD* indices = reinterpret_cast<WORD*>(allocation + uniqueBytes);
        for (DWORD triangle = 0; triangle < saved.triangleCount; ++triangle)
        {
            const BYTE* sourceTriangle = reinterpret_cast<const BYTE*>(
                static_cast<std::uintptr_t>(saved.sourceTriangles) + triangle * 0x48u);
            WORD corner0 = 0;
            WORD corner1 = 0;
            WORD corner2 = 0;
            std::memcpy(&corner0, sourceTriangle + 0x00, sizeof(WORD));
            std::memcpy(&corner1, sourceTriangle + 0x02, sizeof(WORD));
            std::memcpy(&corner2, sourceTriangle + 0x04, sizeof(WORD));
            if (corner0 >= 0x8000u || corner1 >= 0x8000u || corner2 >= 0x8000u ||
                corner0 >= saved.meshVertexCount ||
                corner1 >= saved.meshVertexCount ||
                corner2 >= saved.meshVertexCount)
            {
                HeapFree(GetProcessHeap(), 0, allocation);
                return false;
            }
            indices[triangle * 3u + 0u] = corner0;
            indices[triangle * 3u + 1u] = corner1;
            indices[triangle * 3u + 2u] = corner2;
        }
        (void)indexBytes;
        data = allocation;
        dataBytes = totalBytes;
        return true;
    }
    inline bool BuildCompactPositionTemplate(const SavedInstanceMatrix& saved, BYTE*& positions)
    {
        positions = nullptr;
        BYTE* expanded = static_cast<BYTE*>(HeapAlloc(GetProcessHeap(), 0, saved.geometryBytes));
        if (!expanded)
            return false;

        if (!ExpandGeometryTemplateNative(saved.triangleCount,
            saved.sourceVertices, saved.sourceTriangles, expanded))
        {
            HeapFree(GetProcessHeap(), 0, expanded);
            return false;
        }

        BYTE* compact = static_cast<BYTE*>(HeapAlloc(GetProcessHeap(), 0, saved.positionBytes));
        if (!compact)
        {
            HeapFree(GetProcessHeap(), 0, expanded);
            return false;
        }

        for (DWORD vertex = 0; vertex < saved.vertexCount; ++vertex)
            std::memcpy(compact + vertex * 0x0Cu, expanded + vertex * 0x30u, 0x0Cu);

        HeapFree(GetProcessHeap(), 0, expanded);
        positions = compact;
        return true;
    }
    inline bool BuildPositionTemplate(const SavedInstanceMatrix& saved,
        BYTE*& data, DWORD& dataBytes, bool& indexed)
    {
        data = nullptr;
        dataBytes = 0;
        indexed = false;
        if (BuildIndexedPositionTemplate(saved, data, dataBytes))
        {
            indexed = true;
            return true;
        }

        if (!BuildCompactPositionTemplate(saved, data))
            return false;
        dataBytes = saved.positionBytes;
        return true;
    }
    inline bool AcquirePositionTemplateLocked(const SavedInstanceMatrix& saved,
        PositionTemplateView& view)
    {
        view = {};
        DWORD freeSlot = 0xFFFFFFFFu;
        const int found = FindGeometryCacheEntry(saved.mesh, saved.sourceVertices,
            saved.sourceTriangles, saved.packedMeshCounts, &freeSlot);
        if (found >= 0 && g_geometryCache[found].geometryData)
        {
            const GeometryCacheEntry& entry = g_geometryCache[found];
            view.data = entry.geometryData;
            view.indexed = entry.indexed != 0;
            return true;
        }

        const bool indexedWorthwhile =
            static_cast<unsigned long long>(saved.meshVertexCount) * 4ull <=
                static_cast<unsigned long long>(saved.vertexCount) * 3ull &&
            saved.indexedBytes < saved.positionBytes;
        const DWORD budgetBytes = indexedWorthwhile ? saved.indexedBytes : saved.positionBytes;
        if (freeSlot != 0xFFFFFFFFu && budgetBytes <= kGeometryCacheMaxSingleMeshBytes &&
            static_cast<DWORD>(g_geometryCacheBytes) <= kGeometryCacheMaxBytes - budgetBytes)
        {
            GeometryCacheEntry& entry = g_geometryCache[freeSlot];
            if (entry.geometryData)
            {
                HeapFree(GetProcessHeap(), 0, entry.geometryData);
                InterlockedExchangeAdd(&g_geometryCacheBytes, -static_cast<LONG>(entry.geometryBytes));
            }
            entry = {};

            BYTE* geometryData = nullptr;
            DWORD actualBytes = 0;
            bool indexed = false;
            if (!BuildPositionTemplate(saved, geometryData, actualBytes, indexed))
                return false;
            if (actualBytes <= kGeometryCacheMaxSingleMeshBytes &&
                static_cast<DWORD>(g_geometryCacheBytes) <= kGeometryCacheMaxBytes - actualBytes)
            {
                entry.mesh = saved.mesh;
                entry.sourceVertices = saved.sourceVertices;
                entry.sourceTriangles = saved.sourceTriangles;
                entry.packedMeshCounts = saved.packedMeshCounts;
                entry.geometryBytes = actualBytes;
                entry.meshVertexCount = saved.meshVertexCount;
                entry.expandedVertexCount = saved.vertexCount;
                entry.indexed = indexed ? 1u : 0u;
                entry.geometryData = geometryData;
                InterlockedExchangeAdd(&g_geometryCacheBytes, static_cast<LONG>(actualBytes));
                view.data = geometryData;
                view.indexed = indexed;
                return true;
            }

            view.data = geometryData;
            view.indexed = indexed;
            view.transient = true;
            return true;
        }
        DWORD actualBytes = 0;
        bool indexed = false;
        if (!BuildPositionTemplate(saved, view.data, actualBytes, indexed))
            return false;
        view.indexed = indexed;
        view.transient = true;
        return true;
    }

    inline bool EnsureTransformedPositionScratch(DWORD vertexCount)
    {
        const SIZE_T requiredBytes = static_cast<SIZE_T>(vertexCount) * 0x0Cu;
        if (requiredBytes > 0xFFFFFFFFu)
            return false;
        if (requiredBytes <= g_transformedPositionScratchBytes)
            return true;

        void* replacement = g_transformedPositionScratch
            ? HeapReAlloc(GetProcessHeap(), 0, g_transformedPositionScratch, requiredBytes)
            : HeapAlloc(GetProcessHeap(), 0, requiredBytes);
        if (!replacement)
            return false;
        g_transformedPositionScratch = static_cast<BYTE*>(replacement);
        g_transformedPositionScratchBytes = static_cast<DWORD>(requiredBytes);
        return true;
    }

    inline BYTE* LockVegetationVertexBuffer(DWORD bufferWrapper, float* instanceMatrix)
    {
        BYTE* mapped = nullptr;
        __asm
        {
            pushad
            mov eax, bufferWrapper
            mov edi, instanceMatrix
            mov ecx, 00634950h
            call ecx
            mov mapped, eax
            popad
        }
        return mapped;
    }

    inline void UnlockVegetationVertexBuffer(DWORD bufferWrapper)
    {
        __asm
        {
            pushad
            mov eax, bufferWrapper
            mov ecx, 00634970h
            call ecx
            popad
        }
    }

    inline bool IsAffineInstanceMatrix(const float* matrix)
    {
        constexpr float epsilon = 0.00001f;
        return std::fabs(matrix[3]) <= epsilon &&
            std::fabs(matrix[7]) <= epsilon &&
            std::fabs(matrix[11]) <= epsilon &&
            std::fabs(matrix[15] - 1.0f) <= epsilon;
    }

    inline void TransformPointNative(const float* matrix, float* xyz)
    {
        __asm
        {
            mov eax, matrix
            mov edx, xyz
            mov ecx, 005F8D70h
            call ecx
        }
    }

    inline bool TransformExpandedVertices(const SavedInstanceMatrix& saved,
        const PositionTemplateView& sourceTemplate, BYTE* destinationVertices, DWORD materialValue)
    {
        const DWORD vertexCount = saved.vertexCount;
        const float positionX = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(saved.record) + 0x144);
        const float positionY = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(saved.record) + 0x148);
        const float positionZ = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(saved.record) + 0x14C);
        const bool materialChanged =
            (*reinterpret_cast<const DWORD*>(destinationVertices + 0x18) != materialValue);

        const BYTE* sourcePositions = sourceTemplate.data;
        const WORD* expandedIndices = nullptr;
        DWORD transformVertexCount = vertexCount;
        BYTE* transformedPositions = nullptr;
        if (sourceTemplate.indexed)
        {
            transformVertexCount = saved.meshVertexCount;
            expandedIndices = reinterpret_cast<const WORD*>(sourceTemplate.data + transformVertexCount * 0x0Cu);
            if (!EnsureTransformedPositionScratch(transformVertexCount))
                return false;
            transformedPositions = g_transformedPositionScratch;
        }

        if (saved.isAffine)
        {
            const float* basis = saved.windBasis;
            const float offsetX = saved.matrix[12] + positionX;
            const float offsetY = saved.matrix[13] + positionY;
            const float offsetZ = saved.matrix[14] + positionZ;

            for (DWORD index = 0; index < transformVertexCount; ++index)
            {
                const BYTE* source = sourcePositions + index * 0x0Cu;
                BYTE* destination = sourceTemplate.indexed
                    ? (transformedPositions + index * 0x0Cu)
                    : (destinationVertices + index * 0x30u);
                const float x = *reinterpret_cast<const float*>(source + 0x00);
                const float y = *reinterpret_cast<const float*>(source + 0x04);
                const float z = *reinterpret_cast<const float*>(source + 0x08);

                *reinterpret_cast<float*>(destination + 0x00) =
                    x * basis[0] + y * basis[1] + z * basis[2] + offsetX;
                *reinterpret_cast<float*>(destination + 0x04) =
                    x * basis[3] + y * basis[4] + z * basis[5] + offsetY;
                *reinterpret_cast<float*>(destination + 0x08) =
                    x * basis[6] + y * basis[7] + z * basis[8] + offsetZ;
            }
        }
        else
        {
            const float* matrix = saved.windMatrix;
            for (DWORD index = 0; index < transformVertexCount; ++index)
            {
                const BYTE* source = sourcePositions + index * 0x0Cu;
                BYTE* destination = sourceTemplate.indexed
                    ? (transformedPositions + index * 0x0Cu)
                    : (destinationVertices + index * 0x30u);
                float xyz[3] = {
                    *reinterpret_cast<const float*>(source + 0x00),
                    *reinterpret_cast<const float*>(source + 0x04),
                    *reinterpret_cast<const float*>(source + 0x08)
                };
                TransformPointNative(matrix, xyz);
                *reinterpret_cast<float*>(destination + 0x00) = xyz[0] + positionX;
                *reinterpret_cast<float*>(destination + 0x04) = xyz[1] + positionY;
                *reinterpret_cast<float*>(destination + 0x08) = xyz[2] + positionZ;
            }
        }

        if (sourceTemplate.indexed)
        {
            for (DWORD index = 0; index < vertexCount; ++index)
            {
                const DWORD sourceIndex = expandedIndices[index];
                if (sourceIndex >= transformVertexCount)
                    return false;
                std::memcpy(destinationVertices + index * 0x30u,
                    transformedPositions + sourceIndex * 0x0Cu, 0x0Cu);
            }
        }
        if (materialChanged)
        {
            for (DWORD index = 0; index < vertexCount; ++index)
                *reinterpret_cast<DWORD*>(destinationVertices + index * 0x30u + 0x18u) = materialValue;
        }
        return true;
    }

    inline bool UpdateVegetationMaterialOnly(const SavedInstanceMatrix& saved, DWORD materialValue)
    {
        float* matrix = reinterpret_cast<float*>(static_cast<std::uintptr_t>(saved.record) + kInstanceMatrixOffset);
        BYTE* mapped = LockVegetationVertexBuffer(saved.bufferWrapper, matrix);
        if (!mapped)
            return false;
        if (*reinterpret_cast<const DWORD*>(mapped + 0x18) != materialValue)
        {
            for (DWORD index = 0; index < saved.vertexCount; ++index)
                *reinterpret_cast<DWORD*>(mapped + index * 0x30 + 0x18) = materialValue;
        }

        UnlockVegetationVertexBuffer(saved.bufferWrapper);
        return true;
    }

    inline bool UpdatePreparedVegetationBuffers(DWORD savedCount, DWORD windCount)
    {
        const DWORD rendererBase = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(kRendererGlobalPointer));
        const bool rendererValid = IsGamePointerRange(rendererBase, 0xCC0 + 0x28C);
        const DWORD context = rendererValid ? rendererBase + 0xCC0 : 0;
        const DWORD material0 = context ? *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(context + 0x288)) : 0;
        const DWORD material1 = context ? *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(context + 0x284)) : 0;

        if (windCount != 0)
            AcquireSRWLockExclusive(&g_geometryCacheLock);
        bool success = true;
        DWORD lastMesh = 0;
        DWORD lastSourceVertices = 0;
        DWORD lastSourceTriangles = 0;
        DWORD lastPackedCounts = 0;
        PositionTemplateView lastTemplate{};
        bool lastTemplateValid = false;

        for (DWORD i = 0; i < savedCount; ++i)
        {
            SavedInstanceMatrix& saved = g_savedMatrices[i];
            if ((saved.materialMode == 0 || saved.materialMode == 1) && !rendererValid)
            {
                success = false;
                break;
            }

            DWORD materialValue = 0;
            if (saved.materialMode == 0)
                materialValue = material0;
            else if (saved.materialMode == 1)
                materialValue = material1;
            else
                materialValue = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(saved.record) + 0x15C);

            if (!saved.windActive)
            {
                if (StaticMaterialAlreadyCurrent(saved, materialValue))
                    continue;

                if (!UpdateVegetationMaterialOnly(saved, materialValue))
                {
                    success = false;
                    break;
                }
                RememberStaticMaterial(saved, materialValue);
                continue;
            }

            const bool sameMesh = lastTemplateValid &&
                saved.mesh == lastMesh &&
                saved.sourceVertices == lastSourceVertices &&
                saved.sourceTriangles == lastSourceTriangles &&
                saved.packedMeshCounts == lastPackedCounts;
            if (!sameMesh)
            {
                if (lastTemplate.transient && lastTemplate.data)
                    HeapFree(GetProcessHeap(), 0, lastTemplate.data);
                lastTemplate = {};
                if (!AcquirePositionTemplateLocked(saved, lastTemplate))
                {
                    success = false;
                    lastTemplateValid = false;
                    break;
                }
                lastMesh = saved.mesh;
                lastSourceVertices = saved.sourceVertices;
                lastSourceTriangles = saved.sourceTriangles;
                lastPackedCounts = saved.packedMeshCounts;
                lastTemplateValid = true;
            }

            float* matrix = reinterpret_cast<float*>(static_cast<std::uintptr_t>(saved.record) + kInstanceMatrixOffset);
            BYTE* mapped = LockVegetationVertexBuffer(saved.bufferWrapper, matrix);
            if (!mapped)
            {
                success = false;
                break;
            }

            const bool transformed = TransformExpandedVertices(saved, lastTemplate, mapped, materialValue);
            UnlockVegetationVertexBuffer(saved.bufferWrapper);
            if (!transformed)
            {
                success = false;
                break;
            }
        }

        if (lastTemplate.transient && lastTemplate.data)
            HeapFree(GetProcessHeap(), 0, lastTemplate.data);
        if (windCount != 0)
            ReleaseSRWLockExclusive(&g_geometryCacheLock);
        return success;
    }

    inline void BuildWindBasis(SavedInstanceMatrix& saved, float angleY, float angleX,
        std::uintptr_t savedMatrixStackCursor)
    {
        constexpr double kGameAngleToRadians = 0.02454369140625;
        const float radiansY = static_cast<float>(static_cast<double>(angleY) * kGameAngleToRadians);
        const float radiansX = static_cast<float>(static_cast<double>(angleX) * kGameAngleToRadians);
        float sinY = 0.0f;
        float cosY = 1.0f;
        float sinX = 0.0f;
        float cosX = 1.0f;
        FastWindSinCos(radiansY, sinY, cosY);
        FastWindSinCos(radiansX, sinX, cosX);

        if (saved.isAffine)
        {
            const float* m = saved.matrix;
            for (DWORD row = 0; row < 3; ++row)
            {
                const float m0 = m[row];
                const float m1 = m[4 + row];
                const float m2 = m[8 + row];
                const float y0 = m0 * cosY - m2 * sinY;
                const float y2 = m0 * sinY + m2 * cosY;
                saved.windBasis[row * 3 + 0] = y0;
                saved.windBasis[row * 3 + 1] = y2 * sinX + m1 * cosX;
                saved.windBasis[row * 3 + 2] = y2 * cosX - m1 * sinX;
            }
            return;
        }
        std::memcpy(saved.windMatrix, saved.matrix, sizeof(saved.windMatrix));
        float rotationY[16]{};
        float rotationX[16]{};
        BuildWindRotations(angleY, angleX, rotationY, rotationX);
        volatile std::uintptr_t* const matrixStackCursor =
            reinterpret_cast<volatile std::uintptr_t*>(kMatrixStackPointer);
        *matrixStackCursor = savedMatrixStackCursor;
        MultiplyInstanceMatrix(saved.windMatrix, rotationY);
        MultiplyInstanceMatrix(saved.windMatrix, rotationX);
        *matrixStackCursor = savedMatrixStackCursor;
    }

    inline void InvokeNativeVegetationPrepare(DWORD fieldObject)
    {
        *reinterpret_cast<BYTE*>(static_cast<std::uintptr_t>(fieldObject) + kPreparedFlagOffset) = 0;
        InterlockedExchange(&g_meshRefreshSuppressionThreadId,
            static_cast<LONG>(GetCurrentThreadId()));
        __asm
        {
            mov eax, fieldObject
            mov ecx, 00638030h
            call ecx
        }
        InterlockedExchange(&g_meshRefreshSuppressionThreadId, 0);
    }

    static __declspec(noinline) void RebuildVegetationBeforeSubmit(DWORD fieldObject)
    {
        if (!fieldObject || InterlockedCompareExchange(&g_enabled, 0, 0) == 0)
            return;

        const auto base = static_cast<std::uintptr_t>(fieldObject);
        const DWORD fieldVTable = *reinterpret_cast<const DWORD*>(base + 0xD4);
        if (fieldVTable != kFieldObjectVTable)
            return;

        const DWORD countPacked = *reinterpret_cast<const DWORD*>(base + kInstanceCountOffset);
        const int signedCount = static_cast<std::int32_t>(countPacked) >> 16;
        const DWORD count = signedCount > 0 ? static_cast<DWORD>(signedCount) : 0;
        const DWORD instanceArray = static_cast<DWORD>(base + kInstanceArrayInlineOffset);
        const BYTE preparedBefore = *reinterpret_cast<const BYTE*>(base + kPreparedFlagOffset);
        if (count == 0 || count > kMaxInstancesPerObject)
            return;

        const DWORD updateIntervalMs = static_cast<DWORD>(InterlockedCompareExchange(&g_updateIntervalMs, 0, 0));
        const DWORD raceTicks = static_cast<DWORD>(InterlockedCompareExchange(&g_raceTimerTicks, 0, 0));
        const bool raceTimerValid = InterlockedCompareExchange(&g_raceTimerValid, 0, 0) != 0;
        if (!raceTimerValid)
            return;

        DWORD updateKey = raceTicks;
        if (updateIntervalMs != 0)
        {
            const DWORD intervalTicks = (updateIntervalMs + 9) / 10;
            const DWORD phaseTicks = ((fieldObject >> 4) % intervalTicks);
            updateKey = (raceTicks + phaseTicks) / intervalTicks;
        }
        if (!ShouldRebuildThisInterval(fieldObject, updateKey))
            return;

        AcquireSRWLockExclusive(&g_matrixScratchLock);
        if (!EnsureMatrixScratch(count))
        {
            ReleaseSRWLockExclusive(&g_matrixScratchLock);
            return;
        }

        DWORD savedCount = 0;
        DWORD windCount = 0;
        bool invalidInstance = false;
        bool buffersReady = true;
        for (DWORD i = 0; i < count; ++i)
        {
            const DWORD record = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(instanceArray) + i * sizeof(DWORD));
            if (record < 0x10000 || record > 0x7FFFF000)
            {
                invalidInstance = true;
                break;
            }

            const DWORD definition = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(record) + kRecordDefinitionOffset);
            if (definition < 0x10000 || definition > 0x7FFFF000)
            {
                invalidInstance = true;
                break;
            }

            const DWORD definitionVTable = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(definition) + 0xD4);
            if (definitionVTable != kVegetationDefinitionVTable)
            {
                invalidInstance = true;
                break;
            }

            const DWORD bufferWrapper = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(record) + 0x1F0);
            if (bufferWrapper < 0x10000 || bufferWrapper > 0x7FFFF000)
            {
                invalidInstance = true;
                break;
            }

            const DWORD batchObject = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(bufferWrapper));
            if (!IsGamePointerRange(batchObject, 0x18) ||
                *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(batchObject) + 0x14) == 0)
            {
                buffersReady = false;
            }

            const float bend = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(definition) + kWindBendOffset);
            const float speed = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(definition) + kWindBendSpeedOffset);
            if (!std::isfinite(bend) || !std::isfinite(speed))
            {
                invalidInstance = true;
                break;
            }

            const DWORD mesh = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(record) + 0x8);
            if (mesh < 0x10000 || mesh > 0x7FFFF000)
            {
                invalidInstance = true;
                break;
            }

            const DWORD packedMeshCounts = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(mesh) + 0x1C);
            const DWORD vertexCount = packedMeshCounts & 0xFFFFu;
            const DWORD triangleCount = packedMeshCounts >> 16;
            if (!triangleCount || triangleCount > 0x7FFFu)
            {
                invalidInstance = true;
                break;
            }

            SavedInstanceMatrix& saved = g_savedMatrices[savedCount];
            saved.record = record;
            saved.definition = definition;
            saved.bufferWrapper = bufferWrapper;
            saved.triangleCount = triangleCount;
            saved.vertexCount = triangleCount * 3u;
            saved.materialMode = *reinterpret_cast<const BYTE*>(static_cast<std::uintptr_t>(definition) + 0x958);
            saved.bend = bend;
            saved.speed = speed;
            saved.windActive = (bend != 0.0f && speed != 0.0f) ? 1u : 0u;
            if (saved.windActive)
                ++windCount;

            if (saved.windActive)
            {
                const DWORD sourceVertices = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(mesh) + 0x20);
                const DWORD sourceTriangles = *reinterpret_cast<const DWORD*>(static_cast<std::uintptr_t>(mesh) + 0x24);
                const DWORD geometryBytes = triangleCount * 0x90u;
                const DWORD positionBytes = saved.vertexCount * 0x0Cu;
                if (!vertexCount || geometryBytes == 0 || geometryBytes > kGeometryCacheMaxSingleMeshBytes ||
                    !IsGamePointerRange(sourceVertices, vertexCount * 0x20u) ||
                    !IsGamePointerRange(sourceTriangles, triangleCount * 0x48u))
                {
                    invalidInstance = true;
                    break;
                }

                saved.mesh = mesh;
                saved.sourceVertices = sourceVertices;
                saved.sourceTriangles = sourceTriangles;
                saved.packedMeshCounts = packedMeshCounts;
                saved.geometryBytes = geometryBytes;
                saved.positionBytes = positionBytes;
                saved.meshVertexCount = vertexCount;
                const unsigned long long indexedBytes =
                    static_cast<unsigned long long>(vertexCount) * 0x0Cu +
                    static_cast<unsigned long long>(saved.vertexCount) * sizeof(WORD);
                saved.indexedBytes = indexedBytes <= 0xFFFFFFFFull
                    ? static_cast<DWORD>(indexedBytes) : 0xFFFFFFFFu;
                if (preparedBefore != 0)
                {
                    float* matrix = reinterpret_cast<float*>(static_cast<std::uintptr_t>(record) + kInstanceMatrixOffset);
                    std::memcpy(saved.matrix, matrix, sizeof(saved.matrix));
                    saved.isAffine = IsAffineInstanceMatrix(saved.matrix) ? 1u : 0u;
                    saved.phase = RandomInstanceWindPhase(record, definition, speed);
                }
            }
            else
            {
                saved.mesh = mesh;
                saved.phase = 0.0f;
                saved.isAffine = 1u;
            }
            ++savedCount;
        }

        if (invalidInstance || savedCount != count)
        {
            ReleaseSRWLockExclusive(&g_matrixScratchLock);
            return;
        }

        if (preparedBefore == 0 || !buffersReady)
        {
            ReleaseSRWLockExclusive(&g_matrixScratchLock);
            InvokeNativeVegetationPrepare(fieldObject);
            return;
        }

        if (savedCount == 0)
        {
            ReleaseSRWLockExclusive(&g_matrixScratchLock);
            return;
        }

        if (windCount != 0)
        {
            volatile std::uintptr_t* const matrixStackCursor =
                reinterpret_cast<volatile std::uintptr_t*>(kMatrixStackPointer);
            const std::uintptr_t savedMatrixStackCursor = *matrixStackCursor;
            const float time = RaceTimerSeconds();
            for (DWORD i = 0; i < savedCount; ++i)
            {
                SavedInstanceMatrix& saved = g_savedMatrices[i];
                if (!saved.windActive)
                    continue;
                const float windTime = saved.speed * time + saved.phase;
                const float angleY = saved.bend * FastWindSin(windTime);
                const float angleX = saved.bend * FastWindSin(windTime * 0.5f);
                if (!std::isfinite(angleX) || !std::isfinite(angleY))
                {
                    invalidInstance = true;
                    break;
                }

                BuildWindBasis(saved, angleY, angleX, savedMatrixStackCursor);
            }
            *matrixStackCursor = savedMatrixStackCursor;
        }

        if (invalidInstance)
        {
            ReleaseSRWLockExclusive(&g_matrixScratchLock);
            return;
        }
        if (!UpdatePreparedVegetationBuffers(savedCount, windCount))
            InvokeNativeVegetationPrepare(fieldObject);

        ReleaseSRWLockExclusive(&g_matrixScratchLock);
    }

    static __declspec(noinline) void OnVegetationSubmit(DWORD fieldObject)
    {
        RebuildVegetationBeforeSubmit(fieldObject);
    }

    static __declspec(naked) void WorldRenderEntryHook()
    {
        __asm
        {
            pushfd
            pushad
            call BeginWorldRenderPass
            popad
            popfd
            call dword ptr [g_worldRenderTrampolineAddress]
            ret
        }
    }

    static __declspec(naked) void VegetationSubmitEntryHook()
    {
        __asm
        {
            pushfd
            pushad
            sub esp, 70h
            fnsave [esp]
            mov eax, dword ptr [esp + 08Ch]
            push eax
            call OnVegetationSubmit
            add esp, 4
            frstor [esp]
            add esp, 70h
            popad
            popfd
            call dword ptr [g_vegetationSubmitTrampolineAddress]
            ret
        }
    }
    static __declspec(naked) void OrdinaryMeshRefreshCallGate()
    {
        __asm
        {
            pushfd
            push eax
            mov eax, fs:[24h]
            cmp eax, dword ptr [g_meshRefreshSuppressionThreadId]
            pop eax
            jne run_native_refresh
            popfd
            ret

        run_native_refresh:
            popfd
            push 005E96E0h
            ret
        }
    }

    inline bool InstallOrdinaryMeshRefreshCallGate()
    {
        BYTE current[sizeof(kOrdinaryMeshRefreshCallBytes)]{};
        void* patchSite = reinterpret_cast<void*>(static_cast<std::uintptr_t>(kOrdinaryMeshRefreshCallSite));
        std::memcpy(current, patchSite, sizeof(current));
        if (std::memcmp(current, kOrdinaryMeshRefreshCallBytes, sizeof(current)) != 0)
        {
            return false;
        }

        BYTE patch[sizeof(kOrdinaryMeshRefreshCallBytes)]{};
        patch[0] = 0xE8;
        const DWORD gateAddress = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(&OrdinaryMeshRefreshCallGate));
        const DWORD relative = gateAddress - (kOrdinaryMeshRefreshCallSite + sizeof(patch));
        std::memcpy(patch + 1, &relative, sizeof(relative));

        DWORD oldProtection = 0;
        if (!VirtualProtect(patchSite, sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtection))
        {
            return false;
        }
        std::memcpy(patchSite, patch, sizeof(patch));
        FlushInstructionCache(GetCurrentProcess(), patchSite, sizeof(patch));
        DWORD ignored = 0;
        VirtualProtect(patchSite, sizeof(patch), oldProtection, &ignored);

        BYTE verify[sizeof(patch)]{};
        std::memcpy(verify, patchSite, sizeof(verify));
        return verify[0] == 0xE8 && std::memcmp(verify + 1, patch + 1, 4) == 0;
    }

    inline bool InstallOneDetour(DWORD site, DWORD resume, const BYTE* expectedPrologue,
        void* hook, DWORD* trampolineOut)
    {
        BYTE current[6]{};
        std::memcpy(current, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(site)), sizeof(current));
        if (std::memcmp(current, expectedPrologue, sizeof(current)) != 0)
        {
            return false;
        }

        BYTE* trampoline = static_cast<BYTE*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!trampoline)
            return false;

        std::memcpy(trampoline, expectedPrologue, 6);
        trampoline[6] = 0xE9;
        const DWORD trampolineAddress = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(trampoline));
        const DWORD trampolineRel = resume - (trampolineAddress + 11);
        std::memcpy(trampoline + 7, &trampolineRel, sizeof(trampolineRel));
        FlushInstructionCache(GetCurrentProcess(), trampoline, 11);

        BYTE patch[6]{};
        patch[0] = 0xE9;
        const DWORD hookAddress = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(hook));
        const DWORD hookRel = hookAddress - (site + 5);
        std::memcpy(patch + 1, &hookRel, sizeof(hookRel));
        patch[5] = 0x90;

        DWORD oldProtection = 0;
        void* patchSite = reinterpret_cast<void*>(static_cast<std::uintptr_t>(site));
        if (!VirtualProtect(patchSite, sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtection))
        {
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }

        std::memcpy(patchSite, patch, sizeof(patch));
        FlushInstructionCache(GetCurrentProcess(), patchSite, sizeof(patch));
        DWORD ignored = 0;
        VirtualProtect(patchSite, sizeof(patch), oldProtection, &ignored);

        BYTE verify[6]{};
        std::memcpy(verify, patchSite, sizeof(verify));
        if (verify[0] != 0xE9 || verify[5] != 0x90)
        {
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }

        *trampolineOut = trampolineAddress;
        return true;
    }

    inline bool Install()
    {
        const LONG state = InterlockedCompareExchange(&g_installState, 1, 0);
        if (state != 0)
            return state == 2;
        BYTE worldBytes[6]{};
        BYTE submitBytes[6]{};
        BYTE meshRefreshBytes[sizeof(kOrdinaryMeshRefreshCallBytes)]{};
        std::memcpy(worldBytes, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(kWorldRenderHookSite)), 6);
        std::memcpy(submitBytes, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(kVegetationSubmitHookSite)), 6);
        std::memcpy(meshRefreshBytes, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(kOrdinaryMeshRefreshCallSite)), sizeof(meshRefreshBytes));
        const LONG meshRefreshRelative = *reinterpret_cast<const LONG*>(meshRefreshBytes + 1);
        const DWORD decodedMeshRefreshTarget = kOrdinaryMeshRefreshCallSite + 5 + meshRefreshRelative;
        if (std::memcmp(worldBytes, kWorldRenderPrologue, 6) != 0 ||
            std::memcmp(submitBytes, kVegetationSubmitPrologue, 6) != 0 ||
            std::memcmp(meshRefreshBytes, kOrdinaryMeshRefreshCallBytes, sizeof(meshRefreshBytes)) != 0 ||
            decodedMeshRefreshTarget != kNativeOrdinaryMeshRefresh)
        {
            InterlockedExchange(&g_installState, 3);
            return false;
        }
        InitializeWindTrigTable();

        if (!InstallOrdinaryMeshRefreshCallGate())
        {
            InterlockedExchange(&g_installState, 3);
            return false;
        }

        if (!InstallOneDetour(kWorldRenderHookSite, kWorldRenderHookResume,
            kWorldRenderPrologue, reinterpret_cast<void*>(&WorldRenderEntryHook),
            &g_worldRenderTrampolineAddress))
        {
            InterlockedExchange(&g_installState, 3);
            return false;
        }

        if (!InstallOneDetour(kVegetationSubmitHookSite, kVegetationSubmitHookResume,
            kVegetationSubmitPrologue, reinterpret_cast<void*>(&VegetationSubmitEntryHook),
            &g_vegetationSubmitTrampolineAddress))
        {
            InterlockedExchange(&g_installState, 3);
            return false;
        }

        InterlockedExchange(&g_installState, 2);
        return true;
    }
}
