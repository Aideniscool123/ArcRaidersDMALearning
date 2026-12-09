#include "dma_handler.h"
#include "../sdk/offsets.h"
#include <iostream>

DMAHandler::DMAHandler() : connected(false), hVMM(nullptr), pid(0), baseAddress(0) {}

DMAHandler::~DMAHandler() {
    if (hVMM) {
        VMMDLL_Close(hVMM);
        hVMM = nullptr;
    }
}

bool DMAHandler::Initialize() {
    std::cout << "[DMA] Initializing..." << std::endl;
    
    LPSTR argv[] = { (LPSTR)"", (LPSTR)"-device", (LPSTR)"fpga", (LPSTR)"-v" };
    hVMM = VMMDLL_Initialize(4, (LPCSTR*)argv);
    
    if (!hVMM) {
        std::cout << "[DMA] Failed to initialize VMMDLL. Trying default..." << std::endl;
        hVMM = VMMDLL_Initialize(0, nullptr);
    }

    if (hVMM) {
        connected = true;
        std::cout << "[DMA] VMMDLL Initialized." << std::endl;
        
        if (GetProcessID("PioneerGame.exe")) {
            std::cout << "[DMA] Found Process ID: " << pid << std::endl;
            baseAddress = GetModuleBase("PioneerGame.exe");
            std::cout << "[DMA] Base Address: 0x" << std::hex << baseAddress << std::dec << std::endl;
            return true;
        } else {
            std::cerr << "[DMA] Failed to find process PioneerGame.exe" << std::endl;
        }
    } else {
        std::cerr << "[DMA] Failed to connect to DMA device." << std::endl;
    }
    return false;
}

bool DMAHandler::ReadMemory(uint64_t address, void* buffer, size_t size) {
    if (!connected || !hVMM || !pid) return false;
    return VMMDLL_MemReadEx(hVMM, pid, address, (PBYTE)buffer, size, nullptr, VMMDLL_FLAG_NOCACHE);
}

bool DMAHandler::GetProcessID(const std::string& processName) {
    return VMMDLL_PidGetFromName(hVMM, (LPSTR)processName.c_str(), (PDWORD)&pid);
}

uint64_t DMAHandler::GetModuleBase(const std::string& moduleName) {
    return VMMDLL_ProcessGetModuleBaseU(hVMM, pid, (LPSTR)moduleName.c_str());
}

uint64_t DMAHandler::GetBaseAddress() {
    return baseAddress;
}

uint64_t DMAHandler::GetBaseSize(const std::string& moduleName) {
    if (!connected || !hVMM || !pid) return 0;
    
    PVMMDLL_MAP_MODULEENTRY pModuleEntry = nullptr;
    if (VMMDLL_Map_GetModuleFromNameU(hVMM, pid, (LPSTR)moduleName.c_str(), &pModuleEntry, 0)) {
        uint64_t size = pModuleEntry->cbImageSize;
        VMMDLL_MemFree(pModuleEntry);
        return size;
    }
    return 0;
}

std::vector<PlayerData> DMAHandler::GetPlayers() {
    std::vector<PlayerData> players;
    if (!connected) return players;

    // Logic to traverse GWorld -> Level -> Actors
    // This is where you use the offsets from offsets.h
    
    // Mock data for demonstration
    PlayerData p1;
    p1.name = "Enemy1";
    p1.position = { 100.0f, 200.0f, 0.0f };
    p1.health = 100.0f;
    p1.isLocal = false;
    players.push_back(p1);

    PlayerData local;
    local.name = "Me";
    local.position = { 0.0f, 0.0f, 0.0f };
    local.health = 100.0f;
    local.isLocal = true;
    players.push_back(local);
    
    return players;
}
