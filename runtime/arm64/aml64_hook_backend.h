#pragma once

#include <cstdint>

#if !defined(__aarch64__)
#error "AML64 hook backend is only available for AArch64 builds"
#endif

#if defined(AML32)
#error "AML32 was selected for an AArch64 build"
#endif

#include <aml.h>

namespace cleomod::arm64 {

// Thin, fail-closed adapter over the pinned AndroidModLoader AML64 API.
// It owns no hook lifetime: callers must explicitly disable/remove handles.
class Aml64HookBackend final {
public:
    explicit Aml64HookBackend(AML* aml) noexcept : aml_(aml) {}

    [[nodiscard]] bool available() const noexcept {
        return aml_ != nullptr;
    }

    [[nodiscard]] PHookHandle install_inline(
        void* target,
        HookWithRegistersFn callback,
        bool short_hook = false) const {
        if (aml_ == nullptr || target == nullptr || callback == nullptr) {
            return nullptr;
        }
        return aml_->HookInline(target, callback, short_hook);
    }

    [[nodiscard]] bool set_enabled(PHookHandle hook, bool enabled) const {
        if (aml_ == nullptr || hook == nullptr) {
            return false;
        }
        aml_->ToggleHook(hook, enabled);
        return true;
    }

    [[nodiscard]] bool remove(PHookHandle hook) const {
        if (aml_ == nullptr || hook == nullptr) {
            return false;
        }
        aml_->DeHook(hook);
        return true;
    }

    [[nodiscard]] bool redirect_register(
        uintptr_t address,
        uintptr_t destination,
        GlossRegisters::e_reg target_register,
        bool short_hook = false) const {
        if (aml_ == nullptr || address == 0 || destination == 0) {
            return false;
        }
        aml_->RedirectReg(address, destination, short_hook, target_register);
        return true;
    }

private:
    AML* aml_;
};

static_assert(sizeof(void*) == sizeof(uint64_t),
              "AML64 must use 64-bit native pointers");
static_assert(sizeof(GlossRegisters) == 66 * sizeof(uint64_t),
              "Unexpected AML64 Gloss register-context layout");
static_assert(GlossRegisters::X0 == 0);
static_assert(GlossRegisters::X30 == 62);
static_assert(GlossRegisters::PC == 64);

} // namespace cleomod::arm64
