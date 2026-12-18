#include <jni.h>

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeEmulator_getStatus(JNIEnv* env, jobject /* instance */) {
    return env->NewStringUTF(
        "JNI ativa; núcleo PCSX2 ainda não integrado."
    );
}
