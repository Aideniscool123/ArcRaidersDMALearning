// emu.cpp
#include "../pch.h"
#include "emu.h"
#include "dma_handler.h"
#include "../sdk/offsets.h"

// ---------------------------------------------------------
// Externs from other translation units
// ---------------------------------------------------------

extern DMAHandler mem;

// target_base is set in main.cpp after mem.Init + GetBaseDaddy
namespace globals
{
    extern uint64_t target_base;
}

// small helper
static inline bool IsCanonicalUserPtr(uint64_t p)
{
    if (!p) return false;
    if (p >= 0xFFFF800000000000ull) return false; // rough kernel filter
    return true;
}

static bool VerifyUWorldCandidate(const char* name, uint64_t uworld)
{
    (void)name;

    if (!IsCanonicalUserPtr(uworld))
        return false;

    uint64_t persistentLevel = 0;
    if (!mem.Read(uworld + Offsets::UWorld::PersistentLevel, &persistentLevel, sizeof(persistentLevel)))
        return false;

    if (!IsCanonicalUserPtr(persistentLevel))
        return false;

    uint64_t owningWorld = 0;
    if (!mem.Read(persistentLevel + Offsets::ULevel::OwningWorld, &owningWorld, sizeof(owningWorld)))
        return false;

    if (owningWorld != uworld)
        return false;

    return true;
}

// ---------------------------------------------------------
// emu namespace: Unicorn engine and stack config
// ---------------------------------------------------------
namespace emu
{
    // STACK_BASE / STACK_SIZE are defined inline in emu.h.
    uc_engine* uc = nullptr;

    void Reset()
    {
        if (uc)
        {
            uc_close(uc);
            uc = nullptr;
        }
    }
}

// Global invalid memory hook
static uc_hook gInvalidMemHook = 0;

// Helper: page-align down
static inline uint64_t PageAlign(uint64_t addr)
{
    return addr & ~0xFFFULL;
}

// Invalid memory callback: map the missing page from real process
static bool hook_mem_invalid(
    uc_engine* uc,
    uc_mem_type type,
    uint64_t address,
    int size,
    int64_t value,
    void* user_data)
{
    (void)uc;
    (void)user_data;
    (void)value;
    (void)type;
    (void)size;

    uint64_t rip = 0;
    uc_reg_read(emu::uc, UC_X86_REG_RIP, &rip);

    // Page-align and map a single page from the real game
    const uint64_t pageBase = PageAlign(address);
    uint8_t buf[0x1000]{};

    // Try to read the real page via DMA. If it fails, we map zeros.
    if (!mem.Read(pageBase, buf, sizeof(buf)))
    {
        std::cout << "[UC] mem.Read failed for 0x"
            << std::hex << pageBase << std::dec
            << ", mapping zero page\n";
    }

    // Map page in Unicorn (ignore "already mapped" error)
    uc_err err = uc_mem_map(emu::uc,
        pageBase,
        0x1000,
        UC_PROT_READ | UC_PROT_WRITE | UC_PROT_EXEC);
    if (err != UC_ERR_OK && err != UC_ERR_MAP)
    {
        std::cout << "[UC] uc_mem_map(0x"
            << std::hex << pageBase << ") failed: "
            << uc_strerror(err) << std::dec << "\n";
        return false;
    }

    // Write the page contents (or zeros if mem.Read failed)
    err = uc_mem_write(emu::uc, pageBase, buf, sizeof(buf));
    if (err != UC_ERR_OK)
    {
        std::cout << "[UC] uc_mem_write(0x"
            << std::hex << pageBase << ") failed: "
            << uc_strerror(err) << std::dec << "\n";
        return false;
    }

    // Returning true tells Unicorn "retry this access now that memory exists"
    return true;
}

// ---------------------------------------------------------
// Minimal TEB stub; replace with your proper GS/TEB setup if needed
// ---------------------------------------------------------
void set_teb()
{
    // If game code uses GS-based TLS/TEB, set UC_X86_REG_GS and map a fake TEB here.
    // For now, this is a no-op stub.
}

// ---------------------------------------------------------
// Map a region around a heap pointer (e.g. GWorld) into Unicorn
// ---------------------------------------------------------
static bool MapHeapRegionForPointer(uint64_t ptr, size_t bytes)
{
    if (!ptr || !bytes) return false;

    auto page_align = [](uint64_t addr) -> uint64_t {
        return addr & ~0xFFFull;
    };

    const uint64_t start = page_align(ptr);
    const uint64_t end = page_align(ptr + bytes - 1) + 0x1000;

    std::vector<uint8_t> buf(0x1000);

    for (uint64_t addr = start; addr < end; addr += 0x1000)
    {
        uc_err err = uc_mem_map(emu::uc, addr, 0x1000, UC_PROT_READ | UC_PROT_WRITE);
        if (err != UC_ERR_OK && err != UC_ERR_MAP)
        {
            // not fatal; some pages might not be needed
        }

        if (!mem.Read(addr, buf.data(), 0x1000))
        {
            continue;
        }

        err = uc_mem_write(emu::uc, addr, buf.data(), 0x1000);
        if (err != UC_ERR_OK)
        {
            // non-fatal for non-essential pages
        }
    }

    return true;
}

// You must set this to your actual exe name (same as in main.cpp)
static const char* kProcessName = "PioneerGame.exe";

bool emu::Init()
{
    if (uc)
        return true;

    if (globals::target_base == 0)
    {
        std::cout << "[emu::Init] globals::target_base is 0. Set it before calling Init().\n";
        return false;
    }

    uc_err err = uc_open(UC_ARCH_X86, UC_MODE_64, &uc);
    if (err != UC_ERR_OK)
    {
        std::cout << "[emu::Init] uc_open failed: " << uc_strerror(err) << "\n";
        uc = nullptr;
        return false;
    }

    // install invalid memory hook BEFORE running any code
    err = uc_hook_add(
        uc,
        &gInvalidMemHook,
        UC_HOOK_MEM_READ_UNMAPPED |
        UC_HOOK_MEM_WRITE_UNMAPPED |
        UC_HOOK_MEM_FETCH_UNMAPPED,
        (void*)hook_mem_invalid,
        nullptr,
        1, 0 // whole address space
    );
    if (err != UC_ERR_OK)
    {
        std::cout << "[emu::Init] uc_hook_add invalid-mem failed: "
            << uc_strerror(err) << "\n";
        uc_close(uc);
        uc = nullptr;
        return false;
    }

    // stack
    err = uc_mem_map(uc, STACK_BASE, STACK_SIZE, UC_PROT_READ | UC_PROT_WRITE);
    if (err != UC_ERR_OK)
    {
        std::cout << "[emu::Init] uc_mem_map stack failed: " << uc_strerror(err) << "\n";
        uc_close(uc);
        uc = nullptr;
        return false;
    }

    // Module size from DMA (also proves the process is mapped and readable)
    const size_t moduleSize = static_cast<size_t>(mem.GetBaseSize(kProcessName));
    if (!moduleSize)
    {
        std::cout << "[emu::Init] GetBaseSize failed for " << kProcessName << "\n";
        uc_close(uc);
        uc = nullptr;
        return false;
    }

    const uint64_t base = globals::target_base;

    // Only the pages that contain the decrypt stubs are mapped up-front. Every
    // other page is pulled from the DMA device on demand by hook_mem_invalid,
    // so startup costs a handful of reads instead of walking the entire image
    // (hundreds of MB, tens of thousands of synchronous FPGA reads).
    struct RequiredPage
    {
        uint64_t    rva;
        const char* name;
    };

    const RequiredPage requiredPages[] = {
        { Offsets::Decrypt::GWorld_Start,        "GWorld" },
        { Offsets::Decrypt::GameInstance_Start,  "GameInstance" },
        { Offsets::Decrypt::CameraManager_Start, "CameraManager" },
        { Offsets::Decrypt::BoneBase_Start,      "BoneBase" },
    };

    std::vector<uint8_t> buffer(0x1000);

    for (const auto& page : requiredPages)
    {
        const uint64_t pageBase = PageAlign(base + page.rva);

        if (!mem.Read(pageBase, buffer.data(), buffer.size()))
        {
            std::cout << "[emu::Init] FATAL: mem.Read failed for " << page.name
                << " page at 0x" << std::hex << pageBase << std::dec << "\n";
            uc_close(uc);
            uc = nullptr;
            return false;
        }

        err = uc_mem_map(uc, pageBase, 0x1000, UC_PROT_READ | UC_PROT_WRITE | UC_PROT_EXEC);
        if (err == UC_ERR_MAP)
        {
            // Already mapped by an earlier stub sharing the same 4 KB page.
            continue;
        }
        if (err != UC_ERR_OK)
        {
            std::cout << "[emu::Init] FATAL: uc_mem_map failed for " << page.name
                << " page at 0x" << std::hex << pageBase << " err=" << uc_strerror(err)
                << std::dec << "\n";
            uc_close(uc);
            uc = nullptr;
            return false;
        }

        err = uc_mem_write(uc, pageBase, buffer.data(), buffer.size());
        if (err != UC_ERR_OK)
        {
            std::cout << "[emu::Init] FATAL: uc_mem_write failed for " << page.name
                << " page at 0x" << std::hex << pageBase << " err=" << uc_strerror(err)
                << std::dec << "\n";
            uc_close(uc);
            uc = nullptr;
            return false;
        }
    }

    std::cout << "[emu::Init] Unicorn initialized (lazy module paging).\n";
    return true;
}

// ---------------------------------------------------------
// Decrypt functions
// ---------------------------------------------------------
//
// GWorld: RVA 0x4F80DFC .. 0x4F80EF4, result in one of the regs
// GameInstance: RVA 0x2A5891F .. 0x2A58953, RCX = GWorld, result in XMM0
// CameraManager:RVA 0x2A66AE9 .. 0x2A66BF9, RAX = PlayerController, result in RAX
// BoneBase: RVA 0x3076D50 .. 0x3076E64, RCX = Mesh, result in RAX
//

// Clears the general purpose registers before each emulation so that a value
// left over from a previous run can never be mistaken for a valid result.
static void ZeroRegisters()
{
    const uint64_t zero = 0;
    static const int regs[] = {
        UC_X86_REG_RAX, UC_X86_REG_RBX, UC_X86_REG_RCX, UC_X86_REG_RDX,
        UC_X86_REG_RSI, UC_X86_REG_RDI, UC_X86_REG_R8,  UC_X86_REG_R9,
        UC_X86_REG_R10, UC_X86_REG_R11, UC_X86_REG_R12, UC_X86_REG_R13,
        UC_X86_REG_R14, UC_X86_REG_R15,
    };

    for (int reg : regs)
    {
        uc_reg_write(emu::uc, reg, &zero);
    }
}

// Pushes the virtual stack pointer back to the top of the emulated stack.
static bool PrepareStack()
{
    const uint64_t rsp_val = emu::STACK_BASE + emu::STACK_SIZE - 0x1000;
    return uc_reg_write(emu::uc, UC_X86_REG_RSP, &rsp_val) == UC_ERR_OK;
}

uint64_t GetDecryptedGWorld()
{
    if (!emu::Init())
        return 0;

    const uint64_t decrypt_start = globals::target_base + Offsets::Decrypt::GWorld_Start;
    const uint64_t decrypt_end   = globals::target_base + Offsets::Decrypt::GWorld_End;

    ZeroRegisters();

    if (!PrepareStack())
    {
        std::cout << "[GetDecryptedGWorld] failed to set up the emulated stack\n";
        return 0;
    }

    set_teb();

    uc_err err = uc_emu_start(
        emu::uc,
        decrypt_start,
        decrypt_end,
        0,
        0
    );

    if (err != UC_ERR_OK)
    {
        uint64_t rip = 0;
        uc_reg_read(emu::uc, UC_X86_REG_RIP, &rip);
        std::cout << "[GetDecryptedGWorld] uc_emu_start failed, RIP=0x"
            << std::hex << rip << " err=" << uc_strerror(err) << std::dec << "\n";
        return 0;
    }

    uint64_t rax = 0, rbx = 0, rcx = 0, rdx = 0, rsi = 0, rdi = 0, r8 = 0;
    uc_reg_read(emu::uc, UC_X86_REG_RAX, &rax);
    uc_reg_read(emu::uc, UC_X86_REG_RBX, &rbx);
    uc_reg_read(emu::uc, UC_X86_REG_RCX, &rcx);
    uc_reg_read(emu::uc, UC_X86_REG_RDX, &rdx);
    uc_reg_read(emu::uc, UC_X86_REG_RSI, &rsi);
    uc_reg_read(emu::uc, UC_X86_REG_RDI, &rdi);
    uc_reg_read(emu::uc, UC_X86_REG_R8, &r8);

    struct Cand { const char* name; uint64_t val; } cands[] = {
        { "RCX", rcx },
        { "RAX", rax },
        { "RBX", rbx },
        { "RDX", rdx },
        { "RSI", rsi },
        { "RDI", rdi },
        { "R8", r8 },
    };

    for (auto& c : cands)
    {
        if (!c.val) continue;
        if (VerifyUWorldCandidate(c.name, c.val))
            return c.val;
    }

    std::cout << "[GetDecryptedGWorld] No valid UWorld candidate found. Range is probably wrong.\n";
    return 0;
}

uint64_t GetDecryptedGameInstance(uint64_t GWorld)
{
    if (!GWorld)
        return 0;

    if (!emu::Init())
        return 0;

    MapHeapRegionForPointer(GWorld, 0x8000);

    const uint64_t decrypt_start = globals::target_base + Offsets::Decrypt::GameInstance_Start;
    const uint64_t decrypt_end   = globals::target_base + Offsets::Decrypt::GameInstance_End;

    ZeroRegisters();

    if (!PrepareStack())
    {
        std::cout << "[GetDecryptedGameInstance] failed to set up the emulated stack\n";
        return 0;
    }

    uc_reg_write(emu::uc, UC_X86_REG_RCX, &GWorld);

    set_teb();

    uc_err err = uc_emu_start(
        emu::uc,
        decrypt_start,
        decrypt_end,
        0,
        0
    );

    if (err != UC_ERR_OK)
    {
        uint64_t rip = 0;
        uc_reg_read(emu::uc, UC_X86_REG_RIP, &rip);
        std::cout << "[GetDecryptedGameInstance] emu failed (RIP: 0x"
            << std::hex << rip << ", err: " << uc_strerror(err) << std::dec << ")\n";
        return 0;
    }

    struct XMM
    {
        uint64_t lo;
        uint64_t hi;
    };

    XMM xmm0{};
    uc_reg_read(emu::uc, UC_X86_REG_XMM0, &xmm0);

    uint64_t gi = xmm0.lo;

    if (!IsCanonicalUserPtr(gi))
    {
        std::cout << "[GetDecryptedGameInstance] non-canonical GI 0x"
            << std::hex << gi << std::dec << "\n";
        return 0;
    }

    TArray<uint64_t> localPlayers{};
    if (!mem.Read(gi + Offsets::UGameInstance::LocalPlayers, &localPlayers, sizeof(localPlayers)))
    {
        return 0;
    }

    if (!IsCanonicalUserPtr(reinterpret_cast<uint64_t>(localPlayers.data)) || localPlayers.count <= 0)
    {
        std::cout << "[GetDecryptedGameInstance] GameInstance has no LocalPlayers\n";
        return 0;
    }

    return gi;
}

uint64_t GetDecryptedCameraManager(uint64_t PlayerController)
{
    if (!PlayerController)
        return 0;

    if (!emu::Init())
        return 0;

    MapHeapRegionForPointer(PlayerController, 0x4000);

    const uint64_t decrypt_start = globals::target_base + Offsets::Decrypt::CameraManager_Start;
    const uint64_t decrypt_end   = globals::target_base + Offsets::Decrypt::CameraManager_End;

    ZeroRegisters();

    if (!PrepareStack())
    {
        std::cout << "[GetDecryptedCameraManager] failed to set up the emulated stack\n";
        return 0;
    }

    uc_reg_write(emu::uc, UC_X86_REG_RAX, &PlayerController);

    set_teb();

    uc_err err = uc_emu_start(
        emu::uc,
        decrypt_start,
        decrypt_end,
        0,
        0
    );

    if (err != UC_ERR_OK)
    {
        uint64_t rip = 0;
        uc_reg_read(emu::uc, UC_X86_REG_RIP, &rip);
        std::cout << "[GetDecryptedCameraManager] emu failed (RIP: 0x"
            << std::hex << rip << ", err: " << uc_strerror(err) << std::dec << ")\n";
        return 0;
    }

    uint64_t cam = 0;
    uc_reg_read(emu::uc, UC_X86_REG_RAX, &cam);

    if (!IsCanonicalUserPtr(cam))
    {
        std::cout << "[GetDecryptedCameraManager] non-canonical CameraManager 0x"
            << std::hex << cam << std::dec << "\n";
        return 0;
    }

    return cam;
}

uint64_t GetDecryptedBoneBase(uint64_t mesh)
{
    if (!mesh)
        return 0;

    if (!emu::Init())
        return 0;

    MapHeapRegionForPointer(mesh, 0x4000);

    const uint64_t decrypt_start = globals::target_base + Offsets::Decrypt::BoneBase_Start;
    const uint64_t decrypt_end   = globals::target_base + Offsets::Decrypt::BoneBase_End;

    ZeroRegisters();

    if (!PrepareStack())
    {
        std::cout << "[GetDecryptedBoneBase] failed to set up the emulated stack\n";
        return 0;
    }

    uc_err err = uc_reg_write(emu::uc, UC_X86_REG_RCX, &mesh);
    if (err != UC_ERR_OK)
    {
        std::cout << "[GetDecryptedBoneBase] uc_reg_write RCX failed: "
            << uc_strerror(err) << "\n";
        return 0;
    }

    set_teb();

    err = uc_emu_start(
        emu::uc,
        decrypt_start,
        decrypt_end,
        0,
        0
    );

    if (err != UC_ERR_OK)
    {
        uint64_t rip = 0;
        uc_reg_read(emu::uc, UC_X86_REG_RIP, &rip);
        std::cout << "[GetDecryptedBoneBase] emu failed (RIP: 0x"
            << std::hex << rip << ", err: " << uc_strerror(err) << std::dec << ")\n";
        return 0;
    }

    uint64_t boneBase = 0;
    err = uc_reg_read(emu::uc, UC_X86_REG_RAX, &boneBase);
    if (err != UC_ERR_OK)
    {
        std::cout << "[GetDecryptedBoneBase] uc_reg_read RAX failed: "
            << uc_strerror(err) << "\n";
        return 0;
    }

    if (!IsCanonicalUserPtr(boneBase))
    {
        std::cout << "[GetDecryptedBoneBase] non-canonical bone base 0x"
            << std::hex << boneBase << std::dec << "\n";
        return 0;
    }

    return boneBase;
}
