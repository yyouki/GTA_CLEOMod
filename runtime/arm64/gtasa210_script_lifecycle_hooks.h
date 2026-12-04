#pragma once

#include "aml64_hook_backend.h"

struct CRunningScript;

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

class Gtasa210CleoScriptLoader;

class Gtasa210ScriptLifecycleHooks final {
public:
    Gtasa210ScriptLifecycleHooks() = default;
    Gtasa210ScriptLifecycleHooks(const Gtasa210ScriptLifecycleHooks&) = delete;
    Gtasa210ScriptLifecycleHooks& operator=(const Gtasa210ScriptLifecycleHooks&) = delete;

    bool Install(
        const Aml64HookBackend* backend,
        Gtasa210CleoScriptLoader* loader) noexcept;

    bool installed() const noexcept { return enabled_; }

private:
    using ScriptManagerFunction = void (*)();
    using ShutdownFunction = void (*)(CRunningScript*);

    static void InitThunk() noexcept;
    static void LoadThunk() noexcept;
    static void SaveThunk() noexcept;
    static void ShutdownThunk(CRunningScript* script) noexcept;

    static Gtasa210ScriptLifecycleHooks* active_;

    Gtasa210CleoScriptLoader* loader_ = nullptr;
    ScriptManagerFunction original_init_ = nullptr;
    ScriptManagerFunction original_load_ = nullptr;
    ScriptManagerFunction original_save_ = nullptr;
    ShutdownFunction original_shutdown_ = nullptr;
    bool loading_save_ = false;
    bool enabled_ = false;
};

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
