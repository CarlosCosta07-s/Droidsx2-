if(NOT DEFINED DROIDS2_GAME_INI_MERGE_PATCH OR NOT EXISTS "${DROIDS2_GAME_INI_MERGE_PATCH}")
    message(FATAL_ERROR "DROIDS2_GAME_INI_MERGE_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/game_ini_merge_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/platforms/android/app/src/main/cpp")
set(_native_file "${_native_dir}/native-lib.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

# A deliberately small source fixture containing the pinned upstream anchors.
file(WRITE "${_native_file}" [=[#include <array>
static std::unique_ptr<INISettingsInterface> s_export_game_ini;
using GameIniClaims = std::vector<std::pair<std::string, std::string>>;
using GameIniEntries = std::vector<std::tuple<std::string, std::string, std::string>>;
static GameIniClaims s_export_claims;
static bool s_export_is_stage = false;
static std::string s_export_stage_serial;
static GameIniEntries s_export_stage_entries;
struct StagedGameIni {
    std::string serial;
    GameIniEntries entries;
    GameIniClaims claims;
};
static std::mutex s_staged_game_ini_mutex;
static std::optional<StagedGameIni> s_staged_game_ini;

static void AndroidWriteStagedGameIni(const std::string& serial, const std::string& path) {
    std::optional<StagedGameIni> staged;
    {
        std::lock_guard lock(s_staged_game_ini_mutex);
        if (!s_staged_game_ini)
            return;
        staged = std::move(s_staged_game_ini);
        s_staged_game_ini.reset();
    }
    if (serial.empty() || !StringUtil::compareNoCase(staged->serial, serial)) {
        Console.WriteLnFmt("@@ANDROID_GAMEINI@@ staged settings for {} unused, booting '{}'", staged->serial, serial);
        return;
    }

    std::unique_ptr<INISettingsInterface> ini = OpenGameIniForExport(path);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_kr_co_iefriends_pcsx2_NativeApp_gameIniCommitWrite(JNIEnv*, jclass) {
    if (s_export_is_stage) {
        std::lock_guard lock(s_staged_game_ini_mutex);
        s_staged_game_ini = StagedGameIni{std::move(s_export_stage_serial), std::move(s_export_stage_entries),
            std::move(s_export_claims)};
        s_export_is_stage = false;
        s_export_stage_serial.clear();
        s_export_stage_entries.clear();
        s_export_claims.clear();
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_kr_co_iefriends_pcsx2_NativeApp_gameIniBeginStage(JNIEnv* env, jclass, jstring p_serial) {
    const std::string serial = p_serial ? GetJavaString(env, p_serial) : std::string();
    if (serial.empty())
        return JNI_FALSE;
    s_export_game_ini.reset();
    s_export_claims.clear();
    s_export_stage_entries.clear();
    s_export_stage_serial = serial;
    s_export_is_stage = true;
    return JNI_TRUE;
}

// Drop whatever is staged, for a launch with nothing of its own to write.
extern "C" JNIEXPORT void JNICALL
Java_kr_co_iefriends_pcsx2_NativeApp_gameIniClearStage(JNIEnv*, jclass) {
    std::lock_guard lock(s_staged_game_ini_mutex);
    s_staged_game_ini.reset();
}

static chd_file* open_chd(int fd) {
    std::FILE* fp = ::fdopen(fd, "rb");
    if (!fp)
        return nullptr;
    return nullptr;
}
]=])

include("${DROIDS2_GAME_INI_MERGE_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_GAME_INI_MERGE_STAGE_V1"
    "if (staged->merge_only)"
    "INISettingsInterface ini(path);"
    "bool merge_only = false;"
    "s_export_stage_merge_only = true;"
    "close(fd);"
    "gameIniBeginMergeStage")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "Merge-stage patch did not produce: ${_required}")
    endif()
endforeach()

include("${DROIDS2_GAME_INI_MERGE_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "Merge-stage patch is not idempotent.")
endif()

message(STATUS "Per-game merge-stage CMake patch test passed.")
