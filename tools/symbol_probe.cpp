#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace {

constexpr std::array<const char*, 13> kRequiredSymbols = {
    "__ZNK9ASentinel15IsActorInVisionEP6AActor7FVectorff17ECollisionChannelb",
    "__ZNK9ASentinel19_TraceToDetectActorEP6AActor17ECollisionChannelb",
    "__ZN9ASentinel13SetAggressiveEb",
    "__ZN9ASentinel15SetLockOnTargetEP6AActor",
    "__ZNK15AZurgPawnLeader11CanSwarmSeeEv",
    "__ZN15AZurgPawnLeader17_SwarmVisionTraceEP6AActor",
    "__ZN15AZurgPawnLeader28OnVisionColliderEnterOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
    "__ZNK14AZurgPawnSlave17CanSenseProximityEv",
    "__ZNK14AZurgPawnSlave9CanAttackEv",
    "__ZN14AZurgPawnSlave6AttackEP6AActor",
    "__ZNK9AZurgPawn25CanGrabCat_ImplementationEv",
    "__ZN8ACatPawn26_OnGrabCapsuleBeginOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
    "__ZN14AZurgPawnSlave36_OnAttachOnActorColliderBeginOverlapEP19UPrimitiveComponentP6AActorS1_ibRK10FHitResult",
};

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
    if (header->magic == MH_MAGIC_64) {
        const auto* command =
            reinterpret_cast<const load_command*>(header + 1);
        const symtab_command* symbolTable = nullptr;
        for (std::uint32_t index = 0; index < header->ncmds; ++index) {
            if (command->cmd == LC_SYMTAB &&
                command->cmdsize >= sizeof(symtab_command)) {
                symbolTable = reinterpret_cast<const symtab_command*>(command);
                break;
            }
            command = reinterpret_cast<const load_command*>(
                reinterpret_cast<const std::uint8_t*>(command) +
                command->cmdsize);
        }

        if (symbolTable != nullptr &&
            symbolTable->symoff +
                    static_cast<std::uint64_t>(symbolTable->nsyms) *
                        sizeof(nlist_64) <=
                fileSize &&
            symbolTable->stroff + symbolTable->strsize <= fileSize) {
            const auto* entries = reinterpret_cast<const nlist_64*>(
                static_cast<const std::uint8_t*>(mapping) +
                symbolTable->symoff);
            const auto* strings = reinterpret_cast<const char*>(
                static_cast<const std::uint8_t*>(mapping) +
                symbolTable->stroff);

            for (std::uint32_t index = 0; index < symbolTable->nsyms;
                 ++index) {
                const std::uint32_t stringOffset =
                    entries[index].n_un.n_strx;
                if (stringOffset < symbolTable->strsize &&
                    std::strcmp(strings + stringOffset, symbolName) == 0) {
                    result =
                        static_cast<std::uintptr_t>(entries[index].n_value);
                    break;
                }
            }
        }
    }

    munmap(mapping, fileSize);
    return result;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: %s /path/to/Stray-Mac-Shipping\n", argv[0]);
        return 2;
    }

    bool allFound = true;
    for (const char* symbolName : kRequiredSymbols) {
        const std::uintptr_t symbolValue =
            findSymbolValue(argv[1], symbolName);
        const bool found = symbolValue != 0;
        std::printf("%s 0x%llx %s\n", found ? "OK  " : "MISS",
                    static_cast<unsigned long long>(symbolValue),
                    symbolName);
        allFound = allFound && found;
    }

    return allFound ? 0 : 1;
}
