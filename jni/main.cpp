#include <jni.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <vector>
#include <android/dlext.h>
#include <android/log.h>
#include "zygisk.hpp"
#include "lsplant.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FFSpoof", __VA_ARGS__)

using DobbyHook_t = int (*)(void *, void *, void **);
using DobbyDestroy_t = int (*)(void *);
static DobbyHook_t pDobbyHook = nullptr;
static DobbyDestroy_t pDobbyDestroy = nullptr;
static void *artHandle = nullptr;

static void *myHooker(void *target, void *replace) {
    void *backup = nullptr;
    return (pDobbyHook && pDobbyHook(target, replace, &backup) == 0) ? backup : nullptr;
}
static bool myUnhooker(void *target) { return pDobbyDestroy && pDobbyDestroy(target) == 0; }
static void *myResolver(std::string_view sym) {
    if (!artHandle) artHandle = dlopen("libart.so", RTLD_NOW | RTLD_NOLOAD);
    return artHandle ? dlsym(artHandle, sym.data()) : nullptr;
}
static jobject JNICALL nativeHookMethod(JNIEnv *env, jclass, jobject target, jobject hooker, jobject callback) {
    return lsplant::Hook(env, target, hooker, callback);
}
static void *dlopenFd(int fd, const char *name) {
    if (fd < 0) return nullptr;
    android_dlextinfo info{}; info.flags = ANDROID_DLEXT_USE_LIBRARY_FD; info.library_fd = fd;
    void *h = android_dlopen_ext(name, RTLD_NOW | RTLD_LOCAL, &info); close(fd); return h;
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
        if (!should_hook) { api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY); return; }
        int dirfd = api->getModuleDir();
        if (dirfd >= 0) {
            fdDobby = openat(dirfd, "zygisk/libdobby.so", O_RDONLY | O_CLOEXEC);
            fdDex = openat(dirfd, "classes.dex", O_RDONLY | O_CLOEXEC);
            if (fdDobby >= 0) api->exemptFd(fdDobby);
            if (fdDex >= 0) api->exemptFd(fdDex);
            close(dirfd);
        }
    }
    void postAppSpecialize(const zygisk::AppSpecializeArgs *args) override {
        if (!should_hook) return;
        void *hDobby = dlopenFd(fdDobby, "libdobby.so");
        if (!hDobby || fdDex < 0) { if (fdDex >= 0) close(fdDex); return; }
        pDobbyHook = (DobbyHook_t)dlsym(hDobby, "DobbyHook");
        pDobbyDestroy = (DobbyDestroy_t)dlsym(hDobby, "DobbyDestroy");
        lsplant::InitInfo info{.inline_hooker = myHooker, .inline_unhooker = myUnhooker, .art_symbol_resolver = myResolver};
        if (!pDobbyHook || !lsplant::Init(env, info)) { close(fdDex); return; }
        off_t sz = lseek(fdDex, 0, SEEK_END); lseek(fdDex, 0, SEEK_SET);
        std::vector<uint8_t> dex(sz); read(fdDex, dex.data(), sz); close(fdDex);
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
    zygisk::Api *api = nullptr; JNIEnv *env = nullptr; bool should_hook = false; int fdDobby = -1, fdDex = -1;
};
REGISTER_ZYGISK_MODULE(FFSpoofModule)
        off_t sz = lseek(fdDex, 0, SEEK_END); lseek(fdDex, 0, SEEK_SET);
        std::vector<uint8_t> dex(sz); read(fdDex, dex.data(), sz); close(fdDex);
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
    zygisk::Api *api = nullptr; JNIEnv *env = nullptr; bool should_hook = false; int fdDobby = -1, fdDex = -1;
};
REGISTER_ZYGISK_MODULE(FFSpoofModule)
