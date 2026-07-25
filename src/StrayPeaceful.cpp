#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

namespace {

constexpr std::array<std::uint32_t, 2> kReturnFalseArm64 = {
    0x52800000,  // mov w0, #0
    0xD65F03C0,  // ret
};

constexpr std::array<std::uint32_t, 2> kReturnVoidArm64 = {
    0xD65F03C0,  // ret
    0xD503201F,  // nop
};

struct PatchSpec {
    const char* description;
    const char* symbol;
    std::array<std::uint32_t, 2> replacement;
};

constexpr std::array<PatchSpec, 13> kPeacefulPatches = {{
    {
        "sentinel vision",
        "__ZNK9ASentinel15IsActorInVisionEP6AActor7FVectorff17ECollisionChannelb",
        kReturnFalseArm64,
    },
    {
        "sentinel detection trace",
        "__ZNK9ASentinel19_TraceToDetectActorEP6AActor17ECollisionChannelb",
        kReturnFalseArm64,
    },
    {
        "sentinel aggression",
        "__ZN9ASentinel13SetAggressiveEb",
        kReturnVoidArm64,
    },
    {
        "sentinel target lock",
        "__ZN9ASentinel15SetLockOnTargetEP6AActor",
        kReturnVoidArm64,
    },
    {
        "zurk swarm vision",
        "__ZNK15AZurgPawnLeader11CanSwarmSeeEv",
        kReturnFalseArm64,
    },
    {
        "zurk swarm vision trace",
        "__ZN15AZurgPawnLeader17_SwarmVisionTraceEP6AActor",
        kReturnVoidArm64,
    },
    {
        "zurk vision overlap",
        "__ZN15AZurgPawnLeader28OnVisionColliderEnterOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
        kReturnVoidArm64,
    },
    {
        "zurk proximity sense",
        "__ZNK14AZurgPawnSlave17CanSenseProximityEv",
        kReturnFalseArm64,
    },
    {
        "zurk attack permission",
        "__ZNK14AZurgPawnSlave9CanAttackEv",
        kReturnFalseArm64,
    },
    {
        "zurk attack",
        "__ZN14AZurgPawnSlave6AttackEP6AActor",
        kReturnVoidArm64,
    },
    {
        "zurk cat grab",
        "__ZNK9AZurgPawn25CanGrabCat_ImplementationEv",
        kReturnFalseArm64,
    },
    {
        "cat grab overlap",
        "__ZN8ACatPawn26_OnGrabCapsuleBeginOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
        kReturnVoidArm64,
    },
    {
        "zurk attach overlap",
        "__ZN14AZurgPawnSlave36_OnAttachOnActorColliderBeginOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
        kReturnVoidArm64,
    },
}};

FILE* gLog = nullptr;

void logMessage(const char* format, ...) {
    if (gLog == nullptr) {
        return;
    }

    va_list arguments;
    va_start(arguments, format);
    std::vfprintf(gLog, format, arguments);
    va_end(arguments);
    std::fputc('\n', gLog);
    std::fflush(gLog);
}

void openLog() {
    const char* home = std::getenv("HOME");
    const std::string path =
        home == nullptr ? "/tmp/StrayPeaceful.log"
                        : std::string(home) + "/Library/Logs/StrayPeaceful.log";
    gLog = std::fopen(path.c_str(), "a");
}

std::uintptr_t findSymbolValue(const char* executablePath,
                               const char* symbolName) {
    const int descriptor = open(executablePath, O_RDONLY);
    if (descriptor < 0) {
        return 0;
    }

    struct stat fileInfo = {};
    if (fstat(descriptor, &fileInfo) != 0 || fileInfo.st_size <= 0) {
        close(descriptor);
        return 0;
    }

    const auto fileSize = static_cast<std::size_t>(fileInfo.st_size);
    void* mapping =
        mmap(nullptr, fileSize, PROT_READ, MAP_PRIVATE, descriptor, 0);
    close(descriptor);
    if (mapping == MAP_FAILED) {
        return 0;
    }

    std::uintptr_t result = 0;
    const auto* header = static_cast<const mach_header_64*>(mapping);
    if (header->magic != MH_MAGIC_64) {
        munmap(mapping, fileSize);
        return 0;
    }

    const auto* command = reinterpret_cast<const load_command*>(header + 1);
    const symtab_command* symbolTable = nullptr;
    for (std::uint32_t index = 0; index < header->ncmds; ++index) {
        if (command->cmd == LC_SYMTAB &&
            command->cmdsize >= sizeof(symtab_command)) {
            symbolTable = reinterpret_cast<const symtab_command*>(command);
            break;
        }
        command = reinterpret_cast<const load_command*>(
            reinterpret_cast<const std::uint8_t*>(command) + command->cmdsize);
    }

    if (symbolTable != nullptr &&
        symbolTable->symoff +
                static_cast<std::uint64_t>(symbolTable->nsyms) *
                    sizeof(nlist_64) <=
            fileSize &&
        symbolTable->stroff + symbolTable->strsize <= fileSize) {
        const auto* entries = reinterpret_cast<const nlist_64*>(
            static_cast<const std::uint8_t*>(mapping) + symbolTable->symoff);
        const auto* strings = reinterpret_cast<const char*>(
            static_cast<const std::uint8_t*>(mapping) + symbolTable->stroff);

        for (std::uint32_t index = 0; index < symbolTable->nsyms; ++index) {
            const std::uint32_t stringOffset = entries[index].n_un.n_strx;
            if (stringOffset >= symbolTable->strsize) {
                continue;
            }
            if (std::strcmp(strings + stringOffset, symbolName) == 0) {
                result = static_cast<std::uintptr_t>(entries[index].n_value);
                break;
            }
        }
    }

    munmap(mapping, fileSize);
    return result;
}

std::optional<std::uint32_t> findStrayImageIndex() {
    const std::uint32_t imageCount = _dyld_image_count();
    for (std::uint32_t index = 0; index < imageCount; ++index) {
        const char* imagePath = _dyld_get_image_name(index);
        if (imagePath != nullptr &&
            std::strstr(imagePath, "Stray-Mac-Shipping") != nullptr) {
            return index;
        }
    }
    return std::nullopt;
}

void* resolveMainImageSymbol(const char* symbol) {
    const auto imageIndex = findStrayImageIndex();
    if (!imageIndex.has_value()) {
        return nullptr;
    }

    const char* executablePath = _dyld_get_image_name(*imageIndex);
    const std::uintptr_t symbolValue =
        findSymbolValue(executablePath, symbol);
    if (symbolValue == 0) {
        return nullptr;
    }

    const auto slide = static_cast<std::uintptr_t>(
        _dyld_get_image_vmaddr_slide(*imageIndex));
    return reinterpret_cast<void*>(
        symbolValue + slide);
}

bool replaceInstructions(void* address,
                         const std::array<std::uint32_t, 2>& instructions) {
    if (address == nullptr) {
        return false;
    }

    vm_size_t pageSize = 0;
    if (host_page_size(mach_host_self(), &pageSize) != KERN_SUCCESS ||
        pageSize == 0) {
        logMessage("Cannot determine the VM page size");
        return false;
    }

    const auto target = reinterpret_cast<mach_vm_address_t>(address);
    const auto pageStart = target & ~(static_cast<mach_vm_address_t>(pageSize) - 1);
    const auto pageEnd =
        (target + sizeof(instructions) + pageSize - 1) &
        ~(static_cast<mach_vm_address_t>(pageSize) - 1);
    const auto length = pageEnd - pageStart;

    kern_return_t writable = mach_vm_protect(
        mach_task_self(), pageStart, length, false,
        VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE | VM_PROT_COPY);
    if (writable == KERN_SUCCESS) {
        std::memcpy(address, instructions.data(), sizeof(instructions));
        sys_icache_invalidate(address, sizeof(instructions));

        const kern_return_t executable = mach_vm_protect(
            mach_task_self(), pageStart, length, false,
            VM_PROT_READ | VM_PROT_EXECUTE);
        if (executable != KERN_SUCCESS) {
            logMessage("mach_vm_protect(RX) failed: %s",
                       mach_error_string(executable));
            return false;
        }
        return true;
    }

    logMessage("Direct code-page write unavailable (%s); trying a private "
               "remap",
               mach_error_string(writable));

    mach_vm_address_t scratch = 0;
    kern_return_t result = mach_vm_allocate(
        mach_task_self(), &scratch, length, VM_FLAGS_ANYWHERE);
    if (result != KERN_SUCCESS) {
        logMessage("mach_vm_allocate failed: %s", mach_error_string(result));
        return false;
    }

    std::memcpy(reinterpret_cast<void*>(scratch),
                reinterpret_cast<const void*>(pageStart),
                static_cast<std::size_t>(length));
    const auto patchOffset = target - pageStart;
    std::memcpy(reinterpret_cast<void*>(scratch + patchOffset),
                instructions.data(), sizeof(instructions));

    result = mach_vm_protect(mach_task_self(), scratch, length, false,
                             VM_PROT_READ | VM_PROT_EXECUTE);
    if (result != KERN_SUCCESS) {
        logMessage("mach_vm_protect(scratch RX) failed: %s",
                   mach_error_string(result));
        mach_vm_deallocate(mach_task_self(), scratch, length);
        return false;
    }

    mach_vm_address_t replacement = pageStart;
    vm_prot_t currentProtection = VM_PROT_NONE;
    vm_prot_t maximumProtection = VM_PROT_NONE;
    result = mach_vm_remap(
        mach_task_self(), &replacement, length, 0,
        VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), scratch, false,
        &currentProtection, &maximumProtection, VM_INHERIT_COPY);
    mach_vm_deallocate(mach_task_self(), scratch, length);
    if (result != KERN_SUCCESS || replacement != pageStart) {
        logMessage("mach_vm_remap failed: %s", mach_error_string(result));
        return false;
    }

    result = mach_vm_protect(mach_task_self(), pageStart, length, false,
                             VM_PROT_READ | VM_PROT_EXECUTE);
    if (result != KERN_SUCCESS) {
        logMessage("mach_vm_protect(remapped RX) failed: %s",
                   mach_error_string(result));
        return false;
    }

    sys_icache_invalidate(address, sizeof(instructions));
    return true;
}

bool isStrayProcess() {
    return findStrayImageIndex().has_value();
}

__attribute__((constructor)) void loadStrayPeaceful() {
    openLog();
    const auto strayImageIndex = findStrayImageIndex();
    const char* mainImage =
        strayImageIndex.has_value() ? _dyld_get_image_name(*strayImageIndex)
                                    : nullptr;
    logMessage("StrayPeaceful constructor (pid %d, image %s)", getpid(),
               mainImage == nullptr ? "<unknown>" : mainImage);
    std::fprintf(stderr, "[StrayPeaceful] constructor in %s\n",
                 mainImage == nullptr ? "<unknown>" : mainImage);

    if (!isStrayProcess()) {
        logMessage("SKIP: current process is not Stray");
        return;
    }

    std::array<void*, kPeacefulPatches.size()> patchAddresses = {};
    bool compatible = true;
    for (std::size_t index = 0; index < kPeacefulPatches.size(); ++index) {
        const PatchSpec& patch = kPeacefulPatches[index];
        patchAddresses[index] = resolveMainImageSymbol(patch.symbol);
        if (patchAddresses[index] == nullptr) {
            logMessage("COMPATIBILITY FAIL %s: symbol not found (%s)",
                       patch.description, patch.symbol);
            compatible = false;
        }
    }

    if (!compatible) {
        logMessage("Peaceful mode: no patches applied");
        return;
    }

    std::size_t appliedPatchCount = 0;
    for (std::size_t index = 0; index < kPeacefulPatches.size(); ++index) {
        const PatchSpec& patch = kPeacefulPatches[index];
        void* address = patchAddresses[index];
        if (replaceInstructions(address, patch.replacement)) {
            logMessage("OK %s at %p", patch.description, address);
            ++appliedPatchCount;
        } else {
            logMessage("FAIL %s at %p", patch.description, address);
        }
    }

    logMessage("Peaceful mode: %zu/%zu safeguards enabled",
               appliedPatchCount, kPeacefulPatches.size());
}

}  // namespace
