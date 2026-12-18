#include <jni.h>
#include <android/log.h>

#include "droidsx2/core/ps2/ps2_system.hpp"

#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>

namespace {

constexpr char kLogTag[] = "Droidsx2EE";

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

const char* stepStatusName(droidsx2::core::ps2::EeStepStatus status) noexcept {
    using droidsx2::core::ps2::EeStepStatus;
    switch (status) {
    case EeStepStatus::Executed: return "executed";
    case EeStepStatus::Exception: return "exception";
    case EeStepStatus::BlockedByErrorLevel: return "blocked_by_erl";
    }
    return "unknown";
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
    using droidsx2::core::ps2::EeCop0;
    using droidsx2::core::ps2::EeRunStopReason;

    std::ostringstream output;
    output << "motivo=" << stopReasonName(result.reason)
           << "; executadas=" << result.executedInstructions
           << "; solicitadas=" << result.requestedInstructions
           << "; pc_inicial=0x" << std::hex << std::uppercase << std::setw(8)
           << std::setfill('0') << result.startPc
           << "; pc_final=0x" << std::setw(8) << result.endPc;

    if (result.reason == EeRunStopReason::Exception ||
        result.reason == EeRunStopReason::BlockedByErrorLevel) {
        output << "; fault_pc=0x" << std::setw(8) << result.lastStep.pcBefore
               << "; instruction=0x" << std::setw(8) << result.lastStep.instruction
               << "; delay_slot=" << std::dec << (result.lastStep.inBranchDelaySlot ? 1 : 0)
               << "; memory_fault=" << static_cast<unsigned>(result.lastStep.memoryFault)
               << "; exception_vector=0x" << std::hex << std::setw(8)
               << result.lastStep.exception.vectorAddress;

        if (result.lastStep.memoryFault != droidsx2::core::ps2::EeMemoryFault::None) {
            output << "; fault_vaddr=0x" << std::hex << std::uppercase << std::setw(8)
                   << result.lastStep.faultVirtualAddress
                   << "; fault_paddr=0x" << std::setw(8)
                   << result.lastStep.faultPhysicalAddress
                   << "; fault_region="
                   << droidsx2::core::ps2::EeMemoryBus::mmioRegionName(
                          droidsx2::core::ps2::EeMemoryBus::classifyMmioRegion(
                              result.lastStep.faultPhysicalAddress))
                   << "; fault_width=" << std::dec
                   << static_cast<unsigned>(result.lastStep.memoryAccessWidth)
                   << "; fault_access=";
            switch (result.lastStep.memoryAccess) {
            case droidsx2::core::ps2::EeTlbAccess::Read: output << "read"; break;
            case droidsx2::core::ps2::EeTlbAccess::Write: output << "write"; break;
            case droidsx2::core::ps2::EeTlbAccess::Execute: output << "execute"; break;
            }

            const std::uint32_t instruction = result.lastStep.instruction;
            if (instruction != 0U) {
                const std::uint32_t baseRegister = (instruction >> 21U) & 0x1FU;
                const std::uint32_t targetRegister = (instruction >> 16U) & 0x1FU;
                if (const auto* interpreter = system.interpreter()) {
                    output << "; base_reg=r" << std::dec << baseRegister
                           << "; base_value=0x" << std::hex << std::setw(16)
                           << interpreter->state().gpr[baseRegister].low
                           << "; target_reg=r" << std::dec << targetRegister
                           << "; target_value=0x" << std::hex << std::setw(16)
                           << interpreter->state().gpr[targetRegister].low;
                }
            }
        }

        if (const auto* cop0 = system.cop0()) {
            const std::uint32_t cause = cop0->readRegister(EeCop0::Cause);
            const std::uint32_t status = cop0->readRegister(EeCop0::Status);
            output << "; cause=0x" << std::hex << std::setw(8) << cause
                   << "; cause_exc_code=" << std::dec << ((cause >> 2U) & 0x1FU)
                   << "; epc=0x" << std::hex << std::setw(8)
                   << cop0->readRegister(EeCop0::Epc)
                   << "; badvaddr=0x" << std::setw(8)
                   << cop0->readRegister(EeCop0::BadVAddr)
                   << "; status=0x" << std::setw(8) << status;
        }
    }

    output << "; recent_trace=[";
    for (std::size_t index = 0U; index < result.recentTraceCount; ++index) {
        const auto& trace = result.recentTrace[index];
        if (index != 0U) {
            output << ',';
        }
        output << "{pc=0x" << std::hex << std::uppercase << std::setw(8) << trace.pc
               << ",opcode=0x" << std::setw(8) << trace.instruction
               << ",next=0x" << std::setw(8) << trace.nextPc
               << std::dec << ",delay=" << (trace.inBranchDelaySlot ? 1 : 0)
               << ",status=" << stepStatusName(trace.status)
               << ",memory_fault=" << static_cast<unsigned>(trace.memoryFault)
               << ",vector=0x" << std::hex << std::uppercase << std::setw(8)
               << trace.exceptionVector << '}';
    }
    output << "]; hot_blocks=[";
    bool firstHotBlock = true;
    for (const auto& block : result.hotBlocks) {
        if (block.executionCount == 0U) {
            continue;
        }
        if (!firstHotBlock) {
            output << ',';
        }
        firstHotBlock = false;
        output << "{pc=0x" << std::hex << std::uppercase << std::setw(8)
               << block.startPc
               << ",end=0x" << std::setw(8) << block.lastEndPc
               << std::dec << ",hits=" << block.executionCount
               << ",avg_len=" << block.averageInstructionCount
               << ",max_len=" << block.maxInstructionCount << '}';
    }
    const auto& decodedCache = result.decodedCacheStats;
    output << "]; decoded_cache={resident=" << decodedCache.residentBlocks
           << ",hits=" << decodedCache.cacheHits
           << ",decoded=" << decodedCache.decodedBlocks
           << ",invalidated=" << decodedCache.invalidatedBlocks
           << ",evicted=" << decodedCache.evictedBlocks
           << ",failures=" << decodedCache.decodeFailures << '}';

    const auto& arm64Cache = result.arm64CodeCacheStats;
    output << "; arm64_code={resident=" << arm64Cache.residentImages
           << ",hits=" << arm64Cache.cacheHits
           << ",compiled=" << arm64Cache.compiledImages
           << ",partial=" << arm64Cache.partialImages
           << ",invalidated=" << arm64Cache.invalidatedImages
           << ",evicted=" << arm64Cache.evictedImages
           << ",unsupported=" << arm64Cache.unsupportedBlocks
           << ",words=" << arm64Cache.emittedWords << '}';

    const auto& executableCache = result.arm64ExecutableCacheStats;
    output << "; arm64_exec={resident=" << executableCache.residentBuffers
           << ",hits=" << executableCache.cacheHits
           << ",published=" << executableCache.publishedBuffers
           << ",invalidated=" << executableCache.invalidatedBuffers
           << ",evicted=" << executableCache.evictedBuffers
           << ",alloc_fail=" << executableCache.allocationFailures
           << ",protect_fail=" << executableCache.protectionFailures
           << ",stale=" << executableCache.staleSources
           << ",unsupported=" << executableCache.unsupportedPlatforms
           << ",malformed=" << executableCache.malformedImages
           << ",bti_fallback=" << executableCache.btiFallbacks
           << ",resident_bytes=" << executableCache.residentBytes
           << ",published_bytes=" << executableCache.publishedCodeBytes
           << ",native_errno=" << executableCache.lastNativeError << '}';

    return output.str();
}

void logRunResult(const droidsx2::core::ps2::EeRunResult& result,
                  const std::string& summary) {
    using droidsx2::core::ps2::EeRunStopReason;
    const int priority =
        result.reason == EeRunStopReason::Exception ||
        result.reason == EeRunStopReason::BlockedByErrorLevel
            ? ANDROID_LOG_ERROR
            : ANDROID_LOG_INFO;
    __android_log_print(priority, kLogTag, "EE run: %s", summary.c_str());
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeGetCoreInfo(JNIEnv* env, jclass) {
    return toJavaString(
        env,
        "Droidsx2 Android native core | EE RAM + BIOS + TLB/COP0 + memory bus | partial integer R5900 interpreter"
    );
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeInitializeBios(JNIEnv* env, jclass, jstring biosPath) {
    const std::string path = toUtf8(env, biosPath);
    if (path.empty()) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "BIOS initialization rejected: empty path");
        return toJavaString(env, "Falha: caminho da BIOS vazio.");
    }

    std::lock_guard<std::mutex> lock(g_systemMutex);
    std::string error;
    if (!g_system.initialize(path, &error)) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "BIOS initialization failed: %s", error.c_str());
        return toJavaString(env, "Falha ao carregar a BIOS: " + error);
    }

    __android_log_print(ANDROID_LOG_INFO, kLogTag,
                        "BIOS loaded; EE interpreter reset to 0xBFC00000. Full BIOS boot is not implemented.");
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
        __android_log_print(ANDROID_LOG_WARN, kLogTag,
                            "EE run rejected: invalid instruction limit %d", maximumInstructions);
        return toJavaString(env, "limite_invalido: use entre 1 e 1000000 instrucoes.");
    }

    std::lock_guard<std::mutex> lock(g_systemMutex);
    const auto result = g_system.runInstructions(
        static_cast<std::uint32_t>(maximumInstructions));
    if (result.reason == droidsx2::core::ps2::EeRunStopReason::SystemNotInitialized) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag,
                            "EE run rejected: system is not initialized");
        return toJavaString(env, "sistema_nao_inicializado");
    }
    if (result.reason == droidsx2::core::ps2::EeRunStopReason::InvalidInstructionLimit) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag,
                            "EE run rejected: invalid instruction limit %d", maximumInstructions);
        return toJavaString(env, "limite_invalido: maximo de 1000000 instrucoes.");
    }

    const std::string summary = formatRunResult(result, g_system);
    logRunResult(result, summary);
    return toJavaString(env, summary);
}

extern "C" JNIEXPORT void JNICALL
Java_org_droidsx2_engine_NativeBridge_nativeShutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_systemMutex);
    const bool wasInitialized = g_system.isInitialized();
    g_system.shutdown();
    if (wasInitialized) {
        __android_log_print(ANDROID_LOG_INFO, kLogTag, "Native PS2 session shut down");
    }
}
