#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "../sdk/game_data.h"
#include <windows.h>

// Fix for MinGW/GCC missing SAL annotations
#ifndef _Check_return_opt_
#define _Check_return_opt_
#endif
#ifndef _In_z_
#define _In_z_
#endif
#ifndef _Printf_format_string_
#define _Printf_format_string_
#endif

#include "vmmdll.h"

class DMAHandler {
public:
    DMAHandler();
    ~DMAHandler();

    bool Initialize();
    bool ReadMemory(uint64_t address, void* buffer, size_t size);
    
    // Wrapper for compatibility with emu.cpp
    bool Read(uint64_t address, void* buffer, size_t size) {
        return ReadMemory(address, buffer, size);
    }

    template<typename T>
    T Read(uint64_t address) {
        T buffer;
        if (ReadMemory(address, &buffer, sizeof(T)))
            return buffer;
        return T();
    }

    uint64_t GetBaseAddress();
    uint64_t GetBaseSize(const std::string& moduleName);
    std::vector<PlayerData> GetPlayers();

private:
    bool connected;
    VMM_HANDLE hVMM;
    uint32_t pid;
    uint64_t baseAddress;
    
    bool GetProcessID(const std::string& processName);
    uint64_t GetModuleBase(const std::string& moduleName);
};
