#include <jni.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <vector>
#include <android/dlext.h>
#include <android/log.h>
#include "zygisk.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FFSpoof", __VA_ARGS__)
struct LsplantInitInfo { void *(*inline_hooker)(void *, void *); bool (*inline_unhooker)(void *); void *(*art_symbol_resolver)(const char *); void (*art_symbol_prefix_resolver)(void *); };
using DobbyHook_t = int (*)(void *, void *, void **);
using DobbyDestroy_t = int (*)(void *);
using LsplantInit_t = bool (*)(JNIEnv *, const LsplantInitInfo &);
using LsplantHook_t = jobject (*)(JNIEnv *, jobject, jobject, jobject);
static DobbyHook_t pDobbyHook = nullptr;
static DobbyDestroy_t pDobbyDestroy = nullptr;
static LsplantHook_t pLsplantHook = nullptr;
static void *artHandle = nullptr;
static void *myHooker(void *t, void *r) { void *b = nullptr; return (pDobbyHook && pDobbyHook(t, r, &b) == 0) ? b : nullptr; }
static bool myUnhooker(void *t) { return pDobbyDestroy && pDobbyDestroy(t) == 0; }
static void *myResolver(const char *s) { if (!artHandle) artHandle = dlopen("libart.so", RTLD_NOW | RTLD_NOLOAD); return artHandle ? dlsym(artHandle, s) : nullptr; }
static jobject JNICALL nativeHookMethod(JNIEnv *e, jclass, jobject t, jobject h, jobject cb) { return pLsplantHook ? pLsplantHook(e, t, h, cb) : nullptr; }
static void *dlopenFd(int fd, const char *n, int flags = RTLD_NOW | RTLD_LOCAL) { if (fd < 0) return nullptr; android_dlextinfo i{}; i.flags = ANDROID_DLEXT_USE_LIBRARY_FD; i.library_fd = fd; void *h = android_dlopen_ext(n, flags, &i); close(fd); return h; }
class FFSpoofModule : public zygisk::ModuleBase {
public:
    void onLoad(zygisk::Api *api, JNIEnv *env) override { this->api = api; this->env = env; }
    void preAppSpecialize(zygisk::AppSpecializeArgs *args) override {
        if (!args || !args->nice_name) { api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY); return; }
        const char *pkg = env->GetStringUTFChars(args->nice_name, nullptr);
        if (pkg) { if (strcmp(pkg, "com.android.settings") == 0 || strcmp(pkg, "com.android.vending") == 0) should_hook = true; env->ReleaseStringUTFChars(args->nice_name, pkg); }
        if (!should_hook) { api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY); return; }
        int dirfd = api->getModuleDir();
        if (dirfd >= 0) {
            fdCpp = openat(dirfd, "zygisk/libc++_shared.so", O_RDONLY | O_CLOEXEC);
            fdDobby = openat(dirfd, "zygisk/libdobby.so", O_RDONLY | O_CLOEXEC);
            fdLsp = openat(dirfd, "zygisk/liblsplant.so", O_RDONLY | O_CLOEXEC);
            fdDex = openat(dirfd, "classes.dex", O_RDONLY | O_CLOEXEC);
            if (fdCpp >= 0) api->exemptFd(fdCpp);
            if (fdDobby >= 0) api->exemptFd(fdDobby);
            if (fdLsp >= 0) api->exemptFd(fdLsp);
            if (fdDex >= 0) api->exemptFd(fdDex);
            close(dirfd);
        }
    }
    void postAppSpecialize(const zygisk::AppSpecializeArgs *args) override {
        if (!should_hook) return;
        void *hCpp = dlopenFd(fdCpp, "libc++_shared.so", RTLD_NOW | RTLD_GLOBAL);
        void *hDobby = dlopenFd(fdDobby, "libdobby.so");
        void *hLsp = dlopenFd(fdLsp, "liblsplant.so");
        LOGI("dlopenFd cpp=%p dobby=%p lsp=%p dex=%d", hCpp, hDobby, hLsp, fdDex);
        if (!hDobby || !hLsp || fdDex < 0) { if (fdDex >= 0) close(fdDex); return; }
        pDobbyHook = (DobbyHook_t)dlsym(hDobby, "DobbyHook");
        pDobbyDestroy = (DobbyDestroy_t)dlsym(hDobby, "DobbyDestroy");
        auto pInit = (LsplantInit_t)dlsym(hLsp, "LSPlantInit");
        pLsplantHook = (LsplantHook_t)dlsym(hLsp, "LSPlantHook");
        if (!pDobbyHook || !pInit || !pLsplantHook || !pInit(env, {myHooker, myUnhooker, myResolver, nullptr})) { close(fdDex); return; }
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
    zygisk::Api *api = nullptr; JNIEnv *env = nullptr; bool should_hook = false; int fdCpp = -1, fdDobby = -1, fdLsp = -1, fdDex = -1;
};
REGISTER_ZYGISK_MODULE(FFSpoofModule)
