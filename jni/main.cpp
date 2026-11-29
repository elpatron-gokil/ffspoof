#include <jni.h>
#include <dlfcn.h>
#include <cstring>
#include <vector>
#include <fstream>
#include <android/log.h>
#include "zygisk.hpp"
#include "lsplant.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FFSpoof", __VA_ARGS__)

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
    void onLoad(zygisk::Api *api, JNIEnv *env) override {
        this->api = api;
        this->env = env;
    }

    void preAppSpecialize(zygisk::AppSpecializeArgs *args) override {
        if (!args || !args->nice_name) {
            api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY);
            return;
        }
        const char *pkg = env->GetStringUTFChars(args->nice_name, nullptr);
        if (pkg) {
            if (strcmp(pkg, "com.android.settings") == 0 || strcmp(pkg, "com.android.vending") == 0) {
                should_hook = true;
            }
            env->ReleaseStringUTFChars(args->nice_name, pkg);
        }
        if (!should_hook) {
            api->setOption(zygisk::DLCLOSE_MODULE_LIBRARY);
        }
    }

    void postAppSpecialize(const zygisk::AppSpecializeArgs *args) override {
        if (!should_hook) return;
        lsplant::InitInfo initInfo{
            .inline_hooker = [](void *t, void *r) -> void* { return nullptr; },
            .inline_unhooker = [](void *t) -> bool { return false; },
            .art_symbol_resolver = [](std::string_view sym) -> void* { return symResolve(sym.data()); },
        };
        if (!lsplant::Init(env, initInfo)) {
            LOGI("LSPlant init failed");
            return;
        }

        std::ifstream f("/data/adb/modules/ffspoof/classes.dex", std::ios::binary);
        if (!f) return;
        std::vector<uint8_t> dex((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (dex.empty()) return;

        jobject byteBuf = env->NewDirectByteBuffer(dex.data(), dex.size());
        jclass loaderCls = env->FindClass("dalvik/system/InMemoryDexClassLoader");
        jclass sysCls = env->FindClass("java/lang/ClassLoader");
        jmethodID getSys = env->GetStaticMethodID(sysCls, "getSystemClassLoader", "()Ljava/lang/ClassLoader;");
        jobject sysLoader = env->CallStaticObjectMethod(sysCls, getSys);
        jmethodID ctor = env->GetMethodID(loaderCls, "<init>", "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V");
        jobject dexLoader = env->NewObject(loaderCls, ctor, byteBuf, sysLoader);

        jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
        jstring clsName = env->NewStringUTF("com.spoof.ff.Entry");
        jclass entryCls = (jclass)env->CallObjectMethod(dexLoader, loadClass, clsName);
        if (!entryCls) return;

        JNINativeMethod nm[] = {
            {"hookMethod", "(Ljava/lang/reflect/Method;Ljava/lang/reflect/Method;)V", (void*)nativeHookMethod}
        };
        env->RegisterNatives(entryCls, nm, 1);

        jmethodID initMid = env->GetStaticMethodID(entryCls, "init", "()V");
        if (initMid) env->CallStaticVoidMethod(entryCls, initMid);
        LOGI("FFSpoof initialized successfully");
    }

private:
    zygisk::Api *api = nullptr;
    JNIEnv *env = nullptr;
    bool should_hook = false;
};

REGISTER_ZYGISK_MODULE(FFSpoofModule)
