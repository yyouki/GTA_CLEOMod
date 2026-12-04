#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "call_context_aarch64.h"

struct CRunningScript;

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

class Gtasa210CleoScriptLoader final {
public:
    static constexpr std::size_t kScriptBufferCapacity =
        2U * 1024U * 1024U;
    static constexpr std::size_t kMaxScripts = 64U;
    static constexpr std::size_t kRegisterContextWords =
        kLegacyCallContextWordCount;

    Gtasa210CleoScriptLoader() = default;
    Gtasa210CleoScriptLoader(const Gtasa210CleoScriptLoader&) = delete;
    Gtasa210CleoScriptLoader& operator=(
        const Gtasa210CleoScriptLoader&) = delete;

    // Loads raw GTA SA CLEO .csa bytecode from $EXTERNAL_STORAGE/cleo/sa.
    // The code arena and its registered regions remain alive for the process.
    bool PreloadFromExternalStorage() noexcept;

    // Starts any preloaded scripts that have not yet been accepted by the
    // GTA script manager. Safe to retry after game script initialization.
    bool LaunchPendingScripts() noexcept;
    void ResetForScriptManagerInit() noexcept;
    std::size_t DetachOwnedScriptsForSave() noexcept;
    std::size_t ReattachOwnedScriptsAfterSave() noexcept;
    void OnScriptTerminated(CRunningScript* script) noexcept;

    std::size_t loaded_count() const noexcept { return script_count_; }
    std::size_t started_count() const noexcept;
    uint32_t* FindRegisterContext(CRunningScript* script) noexcept;
    bool OwnsScript(CRunningScript* script) const noexcept;
    bool EncodeScriptOffset(
        CRunningScript* script, int32_t offset, uint32_t* scm_address) const noexcept;

private:
    struct ScriptRecord {
        std::size_t offset = 0U;
        std::size_t size = 0U;
        uint32_t scm_base = 0U;
        char name[128] = {};
        CRunningScript* handle = nullptr;
        std::array<uint32_t, kRegisterContextWords> register_context = {};
        bool started = false;
        bool detached_for_save = false;
    };

    std::array<uint8_t, kScriptBufferCapacity> code_buffer_ = {};
    std::array<ScriptRecord, kMaxScripts> scripts_ = {};
    std::size_t script_count_ = 0U;
    std::size_t used_bytes_ = 0U;
    bool preloaded_ = false;
};

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
