#include "gtasa210_script_lifecycle_hooks.h"

#include "gtasa210_cleo_script_loader.h"

#include <aml-psdk/game_sa/engine/TheScripts.h>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

Gtasa210ScriptLifecycleHooks* Gtasa210ScriptLifecycleHooks::active_ = nullptr;

bool Gtasa210ScriptLifecycleHooks::Install(
    const Aml64HookBackend* backend,
    Gtasa210CleoScriptLoader* loader) noexcept {
    if (enabled_ || active_ != nullptr || backend == nullptr ||
        !backend->available() || loader == nullptr) {
        return false;
    }

    void* library = backend->get_library_handle("libGTASA.so");
    if (library == nullptr) return false;

    const uintptr_t init_target =
        backend->get_symbol(library, "_ZN11CTheScripts4InitEv");
    const uintptr_t load_target =
        backend->get_symbol(library, "_ZN11CTheScripts4LoadEv");
    const uintptr_t save_target =
        backend->get_symbol(library, "_ZN11CTheScripts4SaveEv");
    const uintptr_t shutdown_target =
        backend->get_symbol(library, "_ZN14CRunningScript18ShutdownThisScriptEv");
    if (init_target == 0U || load_target == 0U || save_target == 0U ||
        shutdown_target == 0U) {
        return false;
    }

    loader_ = loader;
    active_ = this;

    void* original = nullptr;
    if (!backend->install_function(
            reinterpret_cast<void*>(init_target),
            reinterpret_cast<void*>(&InitThunk), &original) ||
        original == nullptr) {
        return false;
    }
    original_init_ = reinterpret_cast<ScriptManagerFunction>(original);

    original = nullptr;
    if (!backend->install_function(
            reinterpret_cast<void*>(load_target),
            reinterpret_cast<void*>(&LoadThunk), &original) ||
        original == nullptr) {
        return false;
    }
    original_load_ = reinterpret_cast<ScriptManagerFunction>(original);

    original = nullptr;
    if (!backend->install_function(
            reinterpret_cast<void*>(save_target),
            reinterpret_cast<void*>(&SaveThunk), &original) ||
        original == nullptr) {
        return false;
    }
    original_save_ = reinterpret_cast<ScriptManagerFunction>(original);

    original = nullptr;
    if (!backend->install_function(
            reinterpret_cast<void*>(shutdown_target),
            reinterpret_cast<void*>(&ShutdownThunk), &original) ||
        original == nullptr) {
        return false;
    }
    original_shutdown_ = reinterpret_cast<ShutdownFunction>(original);

    enabled_ = true;
    return true;
}

void Gtasa210ScriptLifecycleHooks::InitThunk() noexcept {
    Gtasa210ScriptLifecycleHooks* hooks = active_;
    if (hooks == nullptr || hooks->original_init_ == nullptr) return;
    hooks->original_init_();
    if (!hooks->enabled_ || hooks->loading_save_ || hooks->loader_ == nullptr) {
        return;
    }
    hooks->loader_->ResetForScriptManagerInit();
    (void)hooks->loader_->LaunchPendingScripts();
}

void Gtasa210ScriptLifecycleHooks::LoadThunk() noexcept {
    Gtasa210ScriptLifecycleHooks* hooks = active_;
    if (hooks == nullptr || hooks->original_load_ == nullptr) return;
    const bool was_loading = hooks->loading_save_;
    hooks->loading_save_ = true;
    hooks->original_load_();
    hooks->loading_save_ = was_loading;
    if (!hooks->enabled_ || was_loading || hooks->loader_ == nullptr) return;
    hooks->loader_->ResetForScriptManagerInit();
    (void)hooks->loader_->LaunchPendingScripts();
}

void Gtasa210ScriptLifecycleHooks::SaveThunk() noexcept {
    Gtasa210ScriptLifecycleHooks* hooks = active_;
    if (hooks == nullptr || hooks->original_save_ == nullptr) return;
    if (!hooks->enabled_ || hooks->loader_ == nullptr) {
        hooks->original_save_();
        return;
    }
    (void)hooks->loader_->DetachOwnedScriptsForSave();
    hooks->original_save_();
    (void)hooks->loader_->ReattachOwnedScriptsAfterSave();
}

void Gtasa210ScriptLifecycleHooks::ShutdownThunk(
    CRunningScript* script) noexcept {
    Gtasa210ScriptLifecycleHooks* hooks = active_;
    if (hooks == nullptr || hooks->original_shutdown_ == nullptr) return;
    hooks->original_shutdown_(script);
    if (hooks->enabled_ && hooks->loader_ != nullptr) {
        hooks->loader_->OnScriptTerminated(script);
    }
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
