#include <jni.h>

#include "droidsx2/core/ps2/ps2_system.hpp"

#include <iomanip>
#include <mutex>
#include <sstream>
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

const char* stopReasonName(droidsx2::core::ps2::EeRunStopReason reason) noexcept {
    using droidsx2::core::ps2::EeRunStopReason;
    switch (reason) {
    case EeRunStopReason::InstructionLimitReached: return "limite_de_instrucoes";
    case EeRunStopReason::Exception: return "excecao";
    case EeRunStopReason::BlockedByErrorLevel: return "bloqueado_por_ERL";
    case EeRunStopReason::SystemNotInitialized: return "sistema_nao_inicializado";
    case EeRunStopReason::InvalidInstructionLimit: return "limite_invalido";
    }
    return "desconhecido";
}

std::string formatRunResult(
    const droidsx2::core::ps2::EeRunResult& result,
    const droidsx2::core::ps2::Ps2System& system) {
    std::ostringstream output;
    output << "motivo=" << stopReasonName(result.reason)
           << "; executadas=" << result.executedInstructions
           << "; solicitadas=" << result.requestedInstructions
           << "; pc_inicial=0x" << std::hex << std::uppercase << std::setw(8)
           << std::setfill('0') << result.startPc
           << "; pc_final=0x" << std::setw(8) << result.endPc;

    if (result.reason == droidsx2::core::ps2::EeRunStopReason::Exception ||
        result.reason == droidsx2::core::ps2::EeRunStopReason::BlockedByErrorLevel) {
        if (const auto* cop0 = system.cop0()) {
            output << "; cause_exc_code="
                   << std::dec << ((cop0->readRegister(
                       droidsx2::core::ps2::EeCop0::Cause) >> 2U) & 0x1FU);
        }
        output << "; fault_pc=0x" << std::hex << std::uppercase
               << std::setw(8) << result.lastStep.pcBefore
               << "; instruction=0x" << std::setw(8) << result.lastStep.instruction;
    }

    return output.str();
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeGetCoreInfo(JNIEnv* env, jclass) {
    return toJavaString(
        env,
        "Droidsx2 native core | EE RAM + BIOS + TLB/COP0 + memory bus | partial integer R5900 interpreter"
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
        "BIOS principal carregada. Interpretador R5900 parcial inicializado no vetor de reset; "
        "GPU, IOP, áudio, DMA e temporização ainda não permitem iniciar um jogo."
    );
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeRunInstructions(
    JNIEnv* env, jclass, jint maximumInstructions) {
    if (maximumInstructions <= 0) {
        return toJavaString(env, "limite_invalido: use entre 1 e 1000000 instrucoes.");
    }

    std::lock_guard<std::mutex> lock(g_systemMutex);
    const auto result = g_system.runInstructions(
        static_cast<std::uint32_t>(maximumInstructions));
    if (result.reason == droidsx2::core::ps2::EeRunStopReason::SystemNotInitialized) {
        return toJavaString(env, "sistema_nao_inicializado");
    }
    if (result.reason == droidsx2::core::ps2::EeRunStopReason::InvalidInstructionLimit) {
        return toJavaString(env, "limite_invalido: maximo de 1000000 instrucoes.");
    }
    return toJavaString(env, formatRunResult(result, g_system));
}

extern "C" JNIEXPORT void JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeShutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_systemMutex);
    g_system.shutdown();
}
