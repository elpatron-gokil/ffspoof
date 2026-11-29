#include <jni.h>
#include <dlfcn.h>
#include <cstring>
#include <vector>
#include <fstream>
#include <android/log.h>
#include "zygisk.hpp"
#include "lsplant.hpp"

static void *artHandle = nullptr;
static void *symResolve(const char *symbol) {
    if (!artHandle) artHandle = dlopen("libart.so", RTLD_NOW | RTLD_NOLOAD);
    return artHandle ? dlsym(artHandle, symbol) : nullptr;
}
static void JNICALL nativeHookMethod(JNIEnv *env, jclass, jobject target, jobject callback) {
    lsplant::Hook(env, target, nullptr, callback);
}
class FFSpoofModule : public zygisk::ModuleBase {
public:
    void onLoad(zygisk::Api *api, JNIEnv *env) override { this->api = api; this->env = env; }
    void preAppSpecialize(zygisk::AppSpecializeArgs *args) override {
        if (!args || !args->nice_name) { api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY); return; }
        const char *pkg = env->GetStringUTFChars(args->nice_name, nullptr);
        if (pkg) {
            if (strcmp(pkg, "com.android.settings") == 0 || strcmp(pkg, "com.android.vending") == 0) should_hook = true;
            env->ReleaseStringUTFChars(args->nice_name, pkg);
        }
        if (!should_hook) api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY);
    }
    void postAppSpecialize(const zygisk::AppSpecializeArgs *args) override {
        if (!should_hook) return;
        lsplant::InitInfo initInfo{
            .inline_hooker = [](void *, void *) -> void* { return nullptr; },
            .inline_unhooker = [](void *) -> bool { return false; },
            .art_symbol_resolver = [](std::string_view sym) -> void* { return symResolve(sym.data()); },
        };
        if (!lsplant::Init(env, initInfo)) return;
        std::ifstream f("/data/adb/modules/ffspoof/classes.dex", std::ios::binary);
        if (!f) return;
        std::vector<uint8_t> dex((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (dex.empty()) return;
private:
    zygisk::Api *api = nullptr; JNIEnv *env = nullptr; bool should_hook = false;
};
REGISTER_ZYGISK_MODULE(FFSpoofModule)
