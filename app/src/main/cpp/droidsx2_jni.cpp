#include <jni.h>

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeEmulator_getDiagnosticStatus(JNIEnv* env, jobject /* instance */) {
    return env->NewStringUTF(
        "JNI de diagnóstico ativa; núcleo ARMSX2 desativado nesta compilação."
    );
}
