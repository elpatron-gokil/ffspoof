#include <jni.h>
#include <dlfcn.h>
#include <cstring>
#include <vector>
#include <fstream>
#include <android/log.h>
#include "zygisk.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FFSpoof", __VA_ARGS__)

struct LsplantInitInfo {
    void *(*inline_hooker)(void *, void *);
    bool (*inline_unhooker)(void *);
    void *(*art_symbol_resolver)(const char *);
    void (*art_symbol_prefix_resolver)(void *);
};
using DobbyHook_t = int (*)(void *, void *, void **);
using DobbyDestroy_t = int (*)(void *);
using LsplantInit_t = bool (*)(JNIEnv *, const LsplantInitInfo &);
using LsplantHook_t = jobject (*)(JNIEnv *, jobject, jobject, jobject);
static DobbyHook_t pDobbyHook = nullptr;
static DobbyDestroy_t pDobbyDestroy = nullptr;
static LsplantHook_t pLsplantHook = nullptr;
static void *artHandle = nullptr;

static void *myHooker(void *target, void *replace) {
    void *backup = nullptr;
    return (pDobbyHook && pDobbyHook(target, replace, &backup) == 0) ? backup : nullptr;
}
static bool myUnhooker(void *target) { return pDobbyDestroy && pDobbyDestroy(target) == 0; }
static void *myResolver(const char *sym) {
    if (!artHandle) artHandle = dlopen("libart.so", RTLD_NOW | RTLD_NOLOAD);
    return artHandle ? dlsym(artHandle, sym) : nullptr;
}
static jobject JNICALL nativeHookMethod(JNIEnv *env, jclass, jobject target, jobject hooker, jobject callback) {
    return pLsplantHook ? pLsplantHook(env, target, hooker, callback) : nullptr;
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
        void *hDobby = dlopen("/data/adb/modules/ffspoof/zygisk/libdobby.so", RTLD_NOW | RTLD_LOCAL);
        void *hLsp = dlopen("/data/adb/modules/ffspoof/zygisk/liblsplant.so", RTLD_NOW | RTLD_LOCAL);
        LOGI("dlopen dobby=%p lsp=%p", hDobby, hLsp);
        if (!hDobby || !hLsp) return;
        pDobbyHook = (DobbyHook_t)dlsym(hDobby, "DobbyHook");
        pDobbyDestroy = (DobbyDestroy_t)dlsym(hDobby, "DobbyDestroy");
        auto pInit = (LsplantInit_t)dlsym(hLsp, "LSPlantInit");
        pLsplantHook = (LsplantHook_t)dlsym(hLsp, "LSPlantHook");
        if (!pDobbyHook || !pInit || !pLsplantHook || !pInit(env, {myHooker, myUnhooker, myResolver, nullptr})) return;
        std::ifstream f("/data/adb/modules/ffspoof/classes.dex", std::ios::binary);
        std::ifstream f("/data/adb/modules/ffspoof/classes.dex", std::ios::binary);
        std::vector<uint8_t> dex((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (dex.empty()) return;
        jobject byteBuf = env->NewDirectByteBuffer(dex.data(), dex.size());
        jclass loaderCls = env->FindClass("dalvik/system/InMemoryDexClassLoader");
        jclass sysCls = env->FindClass("java/lang/ClassLoader");
        jobject sysLoader = env->CallStaticObjectMethod(sysCls, env->GetStaticMethodID(sysCls, "getSystemClassLoader", "()Ljava/lang/ClassLoader;"));
        jobject dexLoader = env->NewObject(loaderCls, env->GetMethodID(loaderCls, "<init>", "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V"), byteBuf, sysLoader);
        jclass entryCls = (jclass)env->CallObjectMethod(dexLoader, env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"), env->NewStringUTF("com.spoof.ff.Entry"));
        if (!entryCls) return;
        JNINativeMethod nm[] = {{"hookMethod", "(Ljava/lang/reflect/Method;Ljava/lang/Object;Ljava/lang/reflect/Method;)Ljava/lang/reflect/Method;", (void*)nativeHookMethod}};
        env->RegisterNatives(entryCls, nm, 1);
        env->CallStaticVoidMethod(entryCls, env->GetStaticMethodID(entryCls, "init", "()V"));
        LOGI("FFSpoof hooks active");
    }
private:
    zygisk::Api *api = nullptr; JNIEnv *env = nullptr; bool should_hook = false;
};
REGISTER_ZYGISK_MODULE(FFSpoofModule)
