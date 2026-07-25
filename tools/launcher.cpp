#include <mach-o/dyld.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr const char* kDefaultGamePath =
    "/Library/Application Support/Steam/steamapps/common/Stray/"
    "Stray.app/Contents/MacOS/Stray-Mac-Shipping";

std::string executableDirectory() {
    std::uint32_t size = PATH_MAX;
    char unresolved[PATH_MAX] = {};
    if (_NSGetExecutablePath(unresolved, &size) != 0) {
        return {};
    }

    char resolved[PATH_MAX] = {};
    if (realpath(unresolved, resolved) == nullptr) {
        return {};
    }

    std::string path(resolved);
    const std::size_t separator = path.find_last_of('/');
    return separator == std::string::npos ? std::string{}
                                          : path.substr(0, separator);
}

bool isRegularFile(const std::string& path) {
    struct stat fileInfo = {};
    return stat(path.c_str(), &fileInfo) == 0 &&
           S_ISREG(fileInfo.st_mode);
}

}  // namespace

int main() {
    const std::string buildDirectory = executableDirectory();
    if (buildDirectory.empty()) {
        std::fprintf(stderr,
                     "StrayPeaceful: cannot locate the launcher directory\n");
        return 1;
    }

    const std::string modLibrary =
        buildDirectory + "/StrayPeaceful.dylib";
    if (!isRegularFile(modLibrary)) {
        std::fprintf(stderr, "StrayPeaceful: mod library not found: %s\n",
                     modLibrary.c_str());
        return 1;
    }

    const char* homeDirectory = std::getenv("HOME");
    if (homeDirectory == nullptr) {
        std::fprintf(stderr,
                     "StrayPeaceful: HOME is not available\n");
        return 1;
    }

    const std::string gameBinary =
        std::string(homeDirectory) + kDefaultGamePath;
    if (access(gameBinary.c_str(), X_OK) != 0) {
        std::fprintf(stderr,
                     "StrayPeaceful: game executable not found: %s\n",
                     gameBinary.c_str());
        return 1;
    }

    setenv("DYLD_INSERT_LIBRARIES", modLibrary.c_str(), 1);
    setenv("SteamAppId", "1332010", 0);
    setenv("SteamGameId", "1332010", 0);

    char* const arguments[] = {
        const_cast<char*>(gameBinary.c_str()),
        nullptr,
    };
    execv(gameBinary.c_str(), arguments);

    std::fprintf(stderr, "StrayPeaceful: cannot launch Stray: %s\n",
                 std::strerror(errno));
    return 1;
}
