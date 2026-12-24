# Adds a merge-only variant of the upstream launch-time game INI staging API.
# Unlike ConfigStore's full export, this path changes only the keys supplied by Droidsx2.
set(_droids2_upstream_native "${DROIDS2_ARMSX2_ROOT}/platforms/android/app/src/main/cpp/native-lib.cpp")
if(NOT EXISTS "${_droids2_upstream_native}")
    message(FATAL_ERROR "Droidsx2 per-game merge stage: native-lib.cpp was not found.")
endif()

file(READ "${_droids2_upstream_native}" _droids2_native_source)
string(FIND "${_droids2_native_source}"
    "DROIDSX2_GAME_INI_MERGE_STAGE_V1" _droids2_merge_marker)
if(NOT _droids2_merge_marker EQUAL -1)
    message(STATUS "Droidsx2 per-game merge stage V1 already applied.")
    return()
endif()

function(_droids2_replace_game_ini SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "Droidsx2 per-game merge stage: pinned ${LABEL} anchor changed.")
    endif()
    string(REPLACE "${OLD_TEXT}" "${NEW_TEXT}" _source "${_source}")
    set(${SOURCE_VARIABLE} "${_source}" PARENT_SCOPE)
endfunction()

_droids2_replace_game_ini(
    _droids2_native_source
    [=[static bool s_export_is_stage = false;
static std::string s_export_stage_serial;]=]
    [=[static bool s_export_is_stage = false;
static bool s_export_stage_merge_only = false;
static std::string s_export_stage_serial;]=]
    "stage state")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[struct StagedGameIni {
    std::string serial;
    GameIniEntries entries;
    GameIniClaims claims;
};]=]
    [=[struct StagedGameIni {
    std::string serial;
    GameIniEntries entries;
    GameIniClaims claims;
    bool merge_only = false;
};]=]
    "staged INI record")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[    if (serial.empty() || !StringUtil::compareNoCase(staged->serial, serial)) {
        Console.WriteLnFmt("@@ANDROID_GAMEINI@@ staged settings for {} unused, booting '{}'", staged->serial, serial);
        return;
    }

    std::unique_ptr<INISettingsInterface> ini = OpenGameIniForExport(path);]=]
    [=[    if (serial.empty() || !StringUtil::compareNoCase(staged->serial, serial)) {
        Console.WriteLnFmt("@@ANDROID_GAMEINI@@ staged settings for {} unused, booting '{}'", staged->serial, serial);
        return;
    }

    // Droidsx2's small per-game performance editor must not clear the other keys owned
    // by the full upstream ConfigStore exporter. Merge only the supplied keys into the
    // existing INI and leave every unrelated setting/patch/cheat entry untouched.
    if (staged->merge_only) {
        INISettingsInterface ini(path);
        if (!ini.LoadForEdit()) {
            Console.ErrorFmt("@@ANDROID_GAMEINI@@ refusing to merge {}", path);
            return;
        }
        for (const auto& [section, key, value] : staged->entries)
            ini.SetStringValue(section.c_str(), key.c_str(), value.c_str());
        Error error;
        if (!ini.Save(&error))
            Console.ErrorFmt("@@ANDROID_GAMEINI@@ merge failed: {}", error.GetDescription());
        else
            Console.WriteLnFmt("@@ANDROID_GAMEINI@@ merged {} performance keys", staged->entries.size());
        return;
    }

    std::unique_ptr<INISettingsInterface> ini = OpenGameIniForExport(path);]=]
    "launch-time INI writer")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[        s_staged_game_ini = StagedGameIni{std::move(s_export_stage_serial), std::move(s_export_stage_entries),
            std::move(s_export_claims)};
        s_export_is_stage = false;
        s_export_stage_serial.clear();]=]
    [=[        s_staged_game_ini = StagedGameIni{std::move(s_export_stage_serial), std::move(s_export_stage_entries),
            std::move(s_export_claims), s_export_stage_merge_only};
        s_export_is_stage = false;
        s_export_stage_merge_only = false;
        s_export_stage_serial.clear();]=]
    "staged INI commit")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[    s_export_stage_serial = serial;
    s_export_is_stage = true;
    return JNI_TRUE;
}

// Drop whatever is staged, for a launch with nothing of its own to write.]=]
    [=[    s_export_stage_serial = serial;
    s_export_stage_merge_only = false;
    s_export_is_stage = true;
    return JNI_TRUE;
}

// DROIDSX2_GAME_INI_MERGE_STAGE_V1
extern "C" JNIEXPORT jboolean JNICALL
Java_kr_co_iefriends_pcsx2_NativeApp_gameIniBeginMergeStage(JNIEnv* env, jclass, jstring p_serial) {
    const std::string serial = p_serial ? GetJavaString(env, p_serial) : std::string();
    if (serial.empty())
        return JNI_FALSE;
    s_export_game_ini.reset();
    s_export_claims.clear();
    s_export_stage_entries.clear();
    s_export_stage_serial = serial;
    s_export_stage_merge_only = true;
    s_export_is_stage = true;
    return JNI_TRUE;
}

// Drop whatever is staged, for a launch with nothing of its own to write.]=]
    "launch staging entry point")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[Java_kr_co_iefriends_pcsx2_NativeApp_gameIniClearStage(JNIEnv*, jclass) {
    std::lock_guard lock(s_staged_game_ini_mutex);
    s_staged_game_ini.reset();
}]=]
    [=[Java_kr_co_iefriends_pcsx2_NativeApp_gameIniClearStage(JNIEnv*, jclass) {
    s_export_is_stage = false;
    s_export_stage_merge_only = false;
    s_export_stage_serial.clear();
    s_export_stage_entries.clear();
    s_export_claims.clear();
    s_export_game_ini.reset();
    std::lock_guard lock(s_staged_game_ini_mutex);
    s_staged_game_ini.reset();
}]=]
    "stage cleanup")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[    std::FILE* fp = ::fdopen(fd, "rb");
    if (!fp)
        return nullptr;]=]
    [=[    std::FILE* fp = ::fdopen(fd, "rb");
    if (!fp) {
        close(fd);
        return nullptr;
    }]=]
    "serial probe descriptor cleanup")

_droids2_replace_game_ini(
    _droids2_native_source
    [=[#include <array>]=]
    [=[#include <array>
// DROIDSX2_GAME_INI_MERGE_STAGE_V1]=]
    "idempotency marker")

file(WRITE "${_droids2_upstream_native}" "${_droids2_native_source}")
message(STATUS "Droidsx2 per-game merge-only INI staging V1 applied.")
