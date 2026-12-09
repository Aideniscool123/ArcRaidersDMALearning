#pragma once
#include <vector>
#include <string>
#include "../sdk/game_data.h"
#include "vmmdll.h"

class DMAHandler {
public:
    DMAHandler();
    ~DMAHandler();

    bool Initialize();
    bool ReadMemory(uint64_t address, void* buffer, size_t size);
    bool Read(uint64_t address, void* buffer, size_t size) { return ReadMemory(address, buffer, size); }

    template<typename T>
    T Read(uint64_t address) {
        T buffer;
        if (ReadMemory(address, &buffer, sizeof(T))) return buffer;
        return T();
    }

    uint64_t GetBaseAddress();
    uint64_t GetBaseSize(const std::string& moduleName);

    // ADDED: The function that reads the actual game actors
    std::vector<PlayerData> GetPlayers(uint64_t gWorld);

private:
    bool connected;
    VMM_HANDLE hVMM;
    uint32_t pid;
    uint64_t baseAddress;

    bool GetProcessID(const std::string& processName);
    uint64_t GetModuleBase(const std::string& moduleName);
};