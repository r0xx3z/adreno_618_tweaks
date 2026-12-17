#include <android/log.h>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <sys/types.h>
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

// GL constants
#define GL_VENDOR   0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION  0x1F02

// ------------------------
// GLES hook (safe fallback)
// ------------------------
static const char *(*orig_glGetString)(unsigned int name) = nullptr;
static bool in_glGetString = false;

static const char *my_glGetString(unsigned int name) {
    switch (name) {
        case GL_RENDERER: return FAKE_RENDERER;
        case GL_VENDOR:   return FAKE_VENDOR;
        case GL_VERSION:  return FAKE_VERSION;
        default: break;
    }

    // Never return nullptr for unknown enums: many renderers do
    // strstr(glGetString(GL_EXTENSIONS), ...) and crash on a null pointer.
    if (in_glGetString || !orig_glGetString) return "";
    if (reinterpret_cast<void *>(orig_glGetString) == reinterpret_cast<void *>(&my_glGetString)) return "";

    in_glGetString = true;
    const char *ret = orig_glGetString(name);
    in_glGetString = false;
    return ret ? ret : "";
}

// ------------------------
// Vulkan hooks
// ------------------------
static constexpr size_t VK_DEVICE_NAME_OFFSET_V1 = 20;
static constexpr size_t VK_MAX_PHYSICAL_DEVICE_NAME_SIZE = 256;
// VkPhysicalDeviceProperties2: sType(4) + pad(4) + pNext(8 on 64-bit / 4 on 32-bit)
static constexpr size_t VK_DEVICE_NAME_OFFSET_V2_64 = 16 + 20;
static constexpr size_t VK_DEVICE_NAME_OFFSET_V2_32 = 8 + 20;
static inline size_t vk_props2_name_offset() {
    return (sizeof(void *) == 8) ? VK_DEVICE_NAME_OFFSET_V2_64 : VK_DEVICE_NAME_OFFSET_V2_32;
}

using PFN_voidfunc = void (*)();
using PFN_vkGetInstanceProcAddr = PFN_voidfunc (*)(void *instance, const char *pName);
using PFN_vkGetPhysicalDeviceProperties = void (*)(void *physicalDevice, void *pProperties);
using PFN_vkGetPhysicalDeviceProperties2 = void (*)(void *physicalDevice, void *pProperties2);

static PFN_vkGetInstanceProcAddr orig_vkGetInstanceProcAddr = nullptr;
static PFN_vkGetPhysicalDeviceProperties orig_vkGetPhysicalDeviceProperties = nullptr;
static PFN_vkGetPhysicalDeviceProperties2 orig_vkGetPhysicalDeviceProperties2 = nullptr;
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
            orig_vkGetPhysicalDeviceProperties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(real);
            return reinterpret_cast<PFN_voidfunc>(reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties));
        }
        if (strcmp(pName, "vkGetPhysicalDeviceProperties2") == 0) {
            orig_vkGetPhysicalDeviceProperties2 = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(real);
            return reinterpret_cast<PFN_voidfunc>(reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties2));
        }
        if (strcmp(pName, "vkGetPhysicalDeviceProperties2KHR") == 0) {
            orig_vkGetPhysicalDeviceProperties2KHR = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(real);
            return reinterpret_cast<PFN_voidfunc>(reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties2KHR));
        }
    }
    return real;
}

// ------------------------
// Process filtering
// ------------------------
// Never inject graphics hooks into system processes: a bad GL/Vulkan call
// there takes down SystemUI / system_server and triggers a soft reboot.
static bool is_system_process(const char *name) {
    if (!name || !*name) return true;
    static const char *prefixes[] = {
        "com.android.", "android.", "com.google.", "com.qti.", "com.qualcomm.",
        "org.lineageos.", "com.miui.", "com.xiaomi.", "vendor.", nullptr
    };
    for (int i = 0; prefixes[i]; ++i) {
        size_t n = strlen(prefixes[i]);
        if (strncmp(name, prefixes[i], n) == 0) return true;
    }
    if (strstr(name, "zygote") || strstr(name, "surfaceflinger") ||
        strstr(name, "system_server") || strstr(name, "bootanimation")) return true;
    return false;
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

class AdrenoSpoofModule : public zygisk::ModuleBase {
public:
    void onLoad(Api *api_, JNIEnv *env_) override { api = api_; env = env_; }

    void preAppSpecialize(AppSpecializeArgs *args) override {
        skipHooks = false;
        if (!args) return;
        if (args->is_child_zygote && *args->is_child_zygote) {
            skipHooks = true;
            return;
        }
        const char *name = nullptr;
        if (env && args->nice_name) name = env->GetStringUTFChars(args->nice_name, nullptr);
        if (is_system_process(name)) skipHooks = true;
        if (name) env->ReleaseStringUTFChars(args->nice_name, name);
    }

    void postAppSpecialize(const AppSpecializeArgs *args) override {
        if (skipHooks) return;
        doHook();
    }

    void preServerSpecialize(ServerSpecializeArgs *args) override {}
    void postServerSpecialize(const ServerSpecializeArgs *args) override {}

private:
    Api *api = nullptr;
    JNIEnv *env = nullptr;
    bool skipHooks = false;

    void doHook() {
        auto libs = collect_mapped_libs();
        int count = 0;
        for (auto &lib : libs) {
            // Never hook our own module's library
            if (lib.path.find("/data/adb/modules/") != std::string::npos) continue;

            api->pltHookRegister(lib.dev, lib.inode, "glGetString",
                                 reinterpret_cast<void *>(&my_glGetString),
                                 reinterpret_cast<void **>(&orig_glGetString));
            api->pltHookRegister(lib.dev, lib.inode, "vkGetInstanceProcAddr",
                                 reinterpret_cast<void *>(&my_vkGetInstanceProcAddr),
                                 reinterpret_cast<void **>(&orig_vkGetInstanceProcAddr));
            api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties",
                                 reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties),
                                 reinterpret_cast<void **>(&orig_vkGetPhysicalDeviceProperties));
            api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties2",
                                 reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties2),
                                 reinterpret_cast<void **>(&orig_vkGetPhysicalDeviceProperties2));
            api->pltHookRegister(lib.dev, lib.inode, "vkGetPhysicalDeviceProperties2KHR",
                                 reinterpret_cast<void *>(&my_vkGetPhysicalDeviceProperties2KHR),
                                 reinterpret_cast<void **>(&orig_vkGetPhysicalDeviceProperties2KHR));
            ++count;
        }
        if (count == 0) return;

        // A failed commit only means no spoof for this app; never abort or crash.
        if (!api->pltHookCommit()) {
            LOGE("pltHookCommit failed (non-fatal, spoof skipped)");
        } else {
            LOGD("hooks active (%d libs)", count);
        }
    }
};

REGISTER_ZYGISK_MODULE(AdrenoSpoofModule)
