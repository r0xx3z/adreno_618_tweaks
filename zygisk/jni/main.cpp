#include <android/log.h>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstdarg>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <unordered_set>

#include "zygisk.hpp"

#define LOG_TAG "AdrenoSpoof"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using zygisk::Api;
using zygisk::AppSpecializeArgs;
using zygisk::ServerSpecializeArgs;

// ------------------------
// Spoof configuration
// ------------------------
static const char *FAKE_RENDERER = "Adreno (TM) 830";
static const char *FAKE_VENDOR   = "Qualcomm";
static const char *FAKE_VERSION  = "OpenGL ES 3.2 V@0502.0 (GIT@0000000, 0000000) (Date:01/01/24)";

// Fake cpuinfo file shipped with the module (fallback to hardcoded content if missing)
static const char *FAKE_CPUINFO_PATHS[] = {
    "/data/local/tmp/adreno_830_cpuinfo",
    "/data/adb/modules/adrenogputweaks/common/spoof/cpuinfo",
    nullptr
};

static const char *FAKE_CPUINFO_CONTENT =
    "Processor\t: AArch64 Processor rev 4 (aarch64)\n"
    "processor\t: 0\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x801\nCPU revision\t: 4\n\n"
    "processor\t: 1\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x801\nCPU revision\t: 4\n\n"
    "processor\t: 2\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x801\nCPU revision\t: 4\n\n"
    "processor\t: 3\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x801\nCPU revision\t: 4\n\n"
    "processor\t: 4\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x800\nCPU revision\t: 2\n\n"
    "processor\t: 5\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x800\nCPU revision\t: 2\n\n"
    "processor\t: 6\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x800\nCPU revision\t: 2\n\n"
    "processor\t: 7\nBogoMIPS\t: 38.40\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32\nCPU implementer\t: 0x51\nCPU architecture: 8\nCPU variant\t: 0xa\nCPU part\t: 0x800\nCPU revision\t: 2\n\n"
    "Hardware : Qualcomm Technologies, Inc SM8750-AB\n";

// GL constants
#define GL_VENDOR   0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION  0x1F02

static inline bool is_cpuinfo_path(const char *path) {
    if (!path) return false;
    // Match exact /proc/cpuinfo and common variants
    return strcmp(path, "/proc/cpuinfo") == 0 || strstr(path, "/proc/cpuinfo") != nullptr;
}

static const char *get_fake_cpuinfo_path() {
    for (int i = 0; FAKE_CPUINFO_PATHS[i]; ++i) {
        struct stat st{};
        if (stat(FAKE_CPUINFO_PATHS[i], &st) == 0 && st.st_size > 0) return FAKE_CPUINFO_PATHS[i];
    }
    return nullptr;
}

// ------------------------
// GLES hooks
// ------------------------
static const char *(*orig_glGetString)(unsigned int name) = nullptr;
static void *(*orig_eglGetProcAddress)(const char *procname) = nullptr;
static void *(*orig_dlsym)(void *handle, const char *symbol) = nullptr;
static const char *(*orig_glGetString_unowned)(unsigned int name) = nullptr;

static const char *my_glGetString(unsigned int name) {
    switch (name) {
        case GL_RENDERER: return FAKE_RENDERER;
        case GL_VENDOR:   return FAKE_VENDOR;
        case GL_VERSION:  return FAKE_VERSION;
        default:
            return nullptr;
    }
}

// Hook eglGetProcAddress so apps resolving glGetString dynamically get our hook.
static void *my_eglGetProcAddress(const char *procname) {
    void *real = orig_eglGetProcAddress ? orig_eglGetProcAddress(procname) : nullptr;
    if (!procname) return real;
    if (strcmp(procname, "glGetString") == 0) {
        // keep the real function pointer for fallback only if it is not our hook
        return (void *) my_glGetString;
    }
    return real;
}

// ------------------------
// Vulkan hooks
// ------------------------
static constexpr size_t VK_DEVICE_NAME_OFFSET_V1 = 20;
static constexpr size_t VK_MAX_PHYSICAL_DEVICE_NAME_SIZE = 256;
// VkPhysicalDeviceProperties2: sType(4) + padding(4) + pNext(8) + properties(20 + name)
static constexpr size_t VK_DEVICE_NAME_OFFSET_V2_64 = 16 + 20; // 36
static constexpr size_t VK_DEVICE_NAME_OFFSET_V2_32 = 8 + 20;  // 28
static inline size_t vk_props2_name_offset() {
    return (sizeof(void*) == 8) ? VK_DEVICE_NAME_OFFSET_V2_64 : VK_DEVICE_NAME_OFFSET_V2_32;
}

using PFN_voidfunc = void (*)();
using PFN_vkGetInstanceProcAddr = PFN_voidfunc (*)(void *instance, const char *pName);
using PFN_vkGetPhysicalDeviceProperties = void (*)(void *physicalDevice, void *pProperties);
using PFN_vkGetPhysicalDeviceProperties2 = void (*)(void *physicalDevice, void *pProperties2);

static PFN_vkGetInstanceProcAddr orig_vkGetInstanceProcAddr = nullptr;
static PFN_vkGetPhysicalDeviceProperties orig_vkGetPhysicalDeviceProperties = nullptr;
static PFN_vkGetPhysicalDeviceProperties2 orig_vkGetPhysicalDeviceProperties2 = nullptr;
static PFN_vkGetPhysicalDeviceProperties orig_vkGetPhysicalDevicePropertiesKHR = nullptr;
static PFN_vkGetPhysicalDeviceProperties2 orig_vkGetPhysicalDeviceProperties2KHR = nullptr;

static void patch_device_name(void *propsStruct, size_t nameOffset) {
    if (!propsStruct) return;
    char *nameField = reinterpret_cast<char *>(propsStruct) + nameOffset;
    std::memset(nameField, 0, VK_MAX_PHYSICAL_DEVICE_NAME_SIZE);
    std::strncpy(nameField, FAKE_RENDERER, VK_MAX_PHYSICAL_DEVICE_NAME_SIZE - 1);
}

static void my_vkGetPhysicalDeviceProperties(void *physicalDevice, void *pProperties) {
    if (orig_vkGetPhysicalDeviceProperties) orig_vkGetPhysicalDeviceProperties(physicalDevice, pProperties);
    patch_device_name(pProperties, VK_DEVICE_NAME_OFFSET_V1);
}
static void my_vkGetPhysicalDeviceProperties2(void *physicalDevice, void *pProperties2) {
    if (orig_vkGetPhysicalDeviceProperties2) orig_vkGetPhysicalDeviceProperties2(physicalDevice, pProperties2);
    patch_device_name(pProperties2, vk_props2_name_offset());
}
static void my_vkGetPhysicalDeviceProperties2KHR(void *physicalDevice, void *pProperties2) {
    if (orig_vkGetPhysicalDeviceProperties2KHR) orig_vkGetPhysicalDeviceProperties2KHR(physicalDevice, pProperties2);
    patch_device_name(pProperties2, vk_props2_name_offset());
}

static PFN_voidfunc my_vkGetInstanceProcAddr(void *instance, const char *pName) {
    PFN_voidfunc real = orig_vkGetInstanceProcAddr ? orig_vkGetInstanceProcAddr(instance, pName) : nullptr;
    if (pName && real) {
        if (strcmp(pName, "vkGetPhysicalDeviceProperties") == 0) {
            orig_vkGetPhysicalDeviceProperties = (PFN_vkGetPhysicalDeviceProperties) real;
            return (PFN_voidfunc) (void *) my_vkGetPhysicalDeviceProperties;
        }
        if (strcmp(pName, "vkGetPhysicalDeviceProperties2") == 0) {
            orig_vkGetPhysicalDeviceProperties2 = (PFN_vkGetPhysicalDeviceProperties2) real;
            return (PFN_voidfunc) (void *) my_vkGetPhysicalDeviceProperties2;
        }
        if (strcmp(pName, "vkGetPhysicalDeviceProperties2KHR") == 0) {
            orig_vkGetPhysicalDeviceProperties2KHR = (PFN_vkGetPhysicalDeviceProperties2) real;
            return (PFN_voidfunc) (void *) my_vkGetPhysicalDeviceProperties2KHR;
        }
    }
    return real;
}

// ------------------------
// dlsym hook (catches dlopen+dlsym resolution)
// ------------------------
static void *my_dlsym(void *handle, const char *symbol) {
    void *real = orig_dlsym ? orig_dlsym(handle, symbol) : nullptr;
    if (!symbol) return real;
    if (strcmp(symbol, "glGetString") == 0) {
        // keep the real function pointer for fallback only if it is not our hook
        return (void *) my_glGetString;
    }
    if (strcmp(symbol, "eglGetProcAddress") == 0) {
        if (real && !orig_eglGetProcAddress) orig_eglGetProcAddress = (void *(*)(const char *)) real;
        return (void *) my_eglGetProcAddress;
    }
    if (strcmp(symbol, "vkGetInstanceProcAddr") == 0) {
        if (real && !orig_vkGetInstanceProcAddr) orig_vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr) real;
        return (void *) my_vkGetInstanceProcAddr;
    }
    if (strcmp(symbol, "vkGetPhysicalDeviceProperties") == 0) {
        if (real && !orig_vkGetPhysicalDeviceProperties) orig_vkGetPhysicalDeviceProperties = (PFN_vkGetPhysicalDeviceProperties) real;
        return (void *) my_vkGetPhysicalDeviceProperties;
    }
    if (strcmp(symbol, "vkGetPhysicalDeviceProperties2") == 0) {
        if (real && !orig_vkGetPhysicalDeviceProperties2) orig_vkGetPhysicalDeviceProperties2 = (PFN_vkGetPhysicalDeviceProperties2) real;
        return (void *) my_vkGetPhysicalDeviceProperties2;
    }
    if (strcmp(symbol, "vkGetPhysicalDeviceProperties2KHR") == 0) {
        if (real && !orig_vkGetPhysicalDeviceProperties2KHR) orig_vkGetPhysicalDeviceProperties2KHR = (PFN_vkGetPhysicalDeviceProperties2) real;
        return (void *) my_vkGetPhysicalDeviceProperties2KHR;
    }
    return real;
}

// ------------------------
// /proc/cpuinfo spoof via open/openat
// ------------------------
static int (*orig_open)(const char *pathname, int flags, ...) = nullptr;
static int (*orig_openat)(int dirfd, const char *pathname, int flags, ...) = nullptr;
static FILE *(*orig_fopen)(const char *pathname, const char *mode) = nullptr;

static int open_fake_cpuinfo_fd() {
    const char *fake = get_fake_cpuinfo_path();
    if (fake && orig_openat) return orig_openat(AT_FDCWD, fake, O_RDONLY | O_CLOEXEC);
    if (fake && orig_open) return orig_open(fake, O_RDONLY | O_CLOEXEC);

    // Fallback: anonymous tmp file with embedded content
    char tmpl[] = "/dev/cpuinfoXXXXXX";
    int fd = -1;
    // Try memfd-like fallback via /data/local/tmp not guaranteed; use pipe
    int p[2];
    if (pipe(p) == 0) {
        const char *c = FAKE_CPUINFO_CONTENT;
        size_t len = strlen(c);
        // write in one go (small)
        ssize_t w = write(p[1], c, len);
        (void)w;
        close(p[1]);
        return p[0];
    }
    (void)tmpl; (void)fd;
    return -1;
}

static int my_open(const char *pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) { va_list ap; va_start(ap, flags); mode = (mode_t) va_arg(ap, int); va_end(ap); }
    if (is_cpuinfo_path(pathname)) {
        int fd = open_fake_cpuinfo_fd();
        if (fd >= 0) return fd;
    }
    if (flags & O_CREAT) return orig_open ? orig_open(pathname, flags, mode) : -1;
    return orig_open ? orig_open(pathname, flags) : -1;
}

static int my_openat(int dirfd, const char *pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) { va_list ap; va_start(ap, flags); mode = (mode_t) va_arg(ap, int); va_end(ap); }
    if (is_cpuinfo_path(pathname)) {
        int fd = open_fake_cpuinfo_fd();
        if (fd >= 0) return fd;
    }
    if (flags & O_CREAT) return orig_openat ? orig_openat(dirfd, pathname, flags, mode) : -1;
    return orig_openat ? orig_openat(dirfd, pathname, flags) : -1;
}

static FILE *my_fopen(const char *pathname, const char *mode) {
    if (is_cpuinfo_path(pathname)) {
        const char *fake = get_fake_cpuinfo_path();
        if (fake && orig_fopen) {
            FILE *f = orig_fopen(fake, "r");
            if (f) return f;
        }
        // fallback to pipe-backed fd -> FILE*
        int fd = open_fake_cpuinfo_fd();
        if (fd >= 0) {
            FILE *f = fdopen(fd, "r");
            if (f) return f;
            close(fd);
        }
    }
    return orig_fopen ? orig_fopen(pathname, mode) : nullptr;
}

// ------------------------
// Library scan + registration
// ------------------------
struct LibEntry { dev_t dev; ino_t inode; std::string path; };

static std::vector<LibEntry> collect_mapped_libs() {
    std::vector<LibEntry> out;
    std::unordered_set<std::string> seen;
    std::ifstream maps("/proc/self/maps");
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find(".so") == std::string::npos) continue;
        std::istringstream iss(line);
        std::string addr, perms, offset, dev_str, inode_str, path;
        iss >> addr >> perms >> offset >> dev_str >> inode_str;
        std::getline(iss, path);
        size_t p = path.find_first_not_of(' ');
        if (p == std::string::npos) continue;
        path = path.substr(p);
        if (seen.count(path)) continue;
        seen.insert(path);
        struct stat st{};
        if (stat(path.c_str(), &st) != 0) continue;
        out.push_back({static_cast<dev_t>(st.st_dev), static_cast<ino_t>(st.st_ino), path});
    }
    return out;
}

static bool should_hook_graphics(const std::string &path) {
    return path.find("GLES") != std::string::npos ||
           path.find("EGL")  != std::string::npos ||
           path.find("egl")  != std::string::npos ||
           path.find("vulkan") != std::string::npos ||
           path.find("adreno") != std::string::npos ||
           path.find("gl") != std::string::npos;
}

static bool should_hook_libc(const std::string &path) {
    const char *base = strrchr(path.c_str(), '/');
    base = base ? base + 1 : path.c_str();
    return strstr(base, "libc.so") != nullptr || strstr(base, "libc.") != nullptr;
}

class AdrenoSpoofModule : public zygisk::ModuleBase {
public:
    void onLoad(Api *api_, JNIEnv *env_) override { api = api_; env = env_; }

    void preAppSpecialize(AppSpecializeArgs *args) override {
        // Optionally we could gate by process name here.
        // For now spoof broadly (most game checks run in app process).
    }

    void postAppSpecialize(const AppSpecializeArgs *args) override { doHook(); }
    void preServerSpecialize(ServerSpecializeArgs *args) override {}
    void postServerSpecialize(const ServerSpecializeArgs *args) override {}

private:
    Api *api = nullptr;
    JNIEnv *env = nullptr;

    void doHook() {
        auto libs = collect_mapped_libs();
        int g = 0, c = 0;

        for (auto &lib : libs) {
            if (should_hook_graphics(lib.path)) {
                api->pltHookRegister(lib.dev, lib.inode, "glGetString", (void *) my_glGetString, (void **) &orig_glGetString);
                api->pltHookRegister(lib.dev, lib.inode, "eglGetProcAddress", (void *) my_eglGetProcAddress, (void **) &orig_eglGetProcAddress);
                api->pltHookRegister(lib.dev, lib.inode, "dlsym", (void *) my_dlsym, (void **) &orig_dlsym);
                api->pltHookRegister(lib.dev, lib.inode, "vkGetInstanceProcAddr", (void *) my_vkGetInstanceProcAddr, (void **) &orig_vkGetInstanceProcAddr);
                api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties", (void *) my_vkGetPhysicalDeviceProperties, (void **) &orig_vkGetPhysicalDeviceProperties);
                api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties2", (void *) my_vkGetPhysicalDeviceProperties2, (void **) &orig_vkGetPhysicalDeviceProperties2);
                api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties2KHR", (void *) my_vkGetPhysicalDeviceProperties2KHR, (void **) &orig_vkGetPhysicalDeviceProperties2KHR);
                g++;
            }
            if (should_hook_libc(lib.path)) {
                api->pltHookRegister(lib.dev, lib.inode, "open", (void *) my_open, (void **) &orig_open);
                api->pltHookRegister(lib.dev, lib.inode, "openat", (void *) my_openat, (void **) &orig_openat);
                api->pltHookRegister(lib.dev, lib.inode, "fopen", (void *) my_fopen, (void **) &orig_fopen);
                c++;
            }
        }

        if (g == 0 && c == 0) {
            LOGD("no candidate libs found");
            return;
        }
        if (!api->pltHookCommit()) {
            LOGE("pltHookCommit failed");
        } else {
            LOGD("hooks active (graphics libs=%d libc libs=%d)", g, c);
        }
    }
};

REGISTER_ZYGISK_MODULE(AdrenoSpoofModule)
