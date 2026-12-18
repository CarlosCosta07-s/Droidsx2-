#include <jni.h>

#include "droidsx2/core/ps2/ps2_system.hpp"

#include <mutex>
#include <string>

namespace {

droidsx2::core::ps2::Ps2System g_system;
std::mutex g_systemMutex;

std::string toUtf8(JNIEnv* env, jstring value) {
    if (value == nullptr) return {};
    const char* chars = env->GetStringUTFChars(value, nullptr);
    if (chars == nullptr) return {};
    std::string result(chars);
    env->ReleaseStringUTFChars(value, chars);
    return result;
}

jstring toJavaString(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeGetCoreInfo(JNIEnv* env, jclass) {
    return toJavaString(
        env,
        "Droidsx2 native core | EE RAM + scratchpad + BIOS ROM + TLB/COP0 memory bus | EE interpreter: pending"
    );
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeInitializeBios(JNIEnv* env, jclass, jstring biosPath) {
    const std::string path = toUtf8(env, biosPath);
    if (path.empty()) {
        return toJavaString(env, "Falha: caminho da BIOS vazio.");
    }

    std::lock_guard<std::mutex> lock(g_systemMutex);
    std::string error;
    if (!g_system.initialize(path, &error)) {
        return toJavaString(env, "Falha ao carregar a BIOS: " + error);
    }

    return toJavaString(
        env,
        "BIOS principal carregada no núcleo próprio. O interpretador EE, IOP, VUs, GS e SPU2 "
        "ainda não estão implementados; nenhum jogo foi iniciado."
    );
}

extern "C" JNIEXPORT void JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeShutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_systemMutex);
    g_system.shutdown();
}
