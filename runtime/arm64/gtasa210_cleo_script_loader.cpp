#include "gtasa210_cleo_script_loader.h"
#include "script_label_address.h"

#include "gtasa210_external_script_regions.h"
#include "../scm_virtual_address_space.h"
#include "../cleo_vm/script_file_order.h"
#include "../cleo_vm/utility_opcode_execution.h"
#include "../cleo_vm/script_list_operations.h"

#include <aml-psdk/game_sa/engine/TheScripts.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <utility>
#include <vector>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {
namespace {

constexpr uint64_t kCleoScriptRegionOwner = 0x434C454F36345254ULL;

bool HasCsaExtension(const std::string& filename) {
    if (filename.size() < 4U) return false;
    std::string extension = filename.substr(filename.size() - 4U);
    std::transform(
        extension.begin(), extension.end(), extension.begin(),
        [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
    return extension == ".csa";
}

bool ReadScriptFile(
    const char* directory,
    const std::string& filename,
    uint8_t* destination,
    std::size_t capacity,
    std::size_t* bytes_read) {
    if (directory == nullptr || destination == nullptr ||
        bytes_read == nullptr) {
        return false;
    }

    char path[1024] = {};
    const int path_length = std::snprintf(
        path, sizeof(path), "%s/%s", directory, filename.c_str());
    if (path_length <= 0 ||
        static_cast<std::size_t>(path_length) >= sizeof(path)) {
        return false;
    }

    std::FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return false;

    bool success = false;
    if (std::fseek(file, 0, SEEK_END) == 0) {
        const long file_size = std::ftell(file);
        if (file_size > 0 &&
            static_cast<unsigned long>(file_size) <= capacity &&
            std::fseek(file, 0, SEEK_SET) == 0) {
            const std::size_t requested =
                static_cast<std::size_t>(file_size);
            const std::size_t actual =
                std::fread(destination, 1U, requested, file);
            if (actual == requested) {
                *bytes_read = actual;
                success = true;
            }
        }
    }

    std::fclose(file);
    return success;
}

}  // namespace

bool Gtasa210CleoScriptLoader::PreloadFromExternalStorage() noexcept {
    if (preloaded_) return true;

    try {
        const char* storage = std::getenv("EXTERNAL_STORAGE");
        if (storage == nullptr || storage[0] == '\0') {
            storage = "/sdcard";
        }

        char directory[512] = {};
        const int path_length = std::snprintf(
            directory, sizeof(directory), "%s/cleo/sa", storage);
        if (path_length <= 0 ||
            static_cast<std::size_t>(path_length) >= sizeof(directory)) {
            return false;
        }

        DIR* directory_handle = opendir(directory);
        if (directory_handle == nullptr) return false;

        std::vector<std::string> filenames;
        while (dirent* entry = readdir(directory_handle)) {
            if (entry->d_name[0] == '.') continue;
            std::string filename(entry->d_name);
            if (HasCsaExtension(filename)) {
                filenames.push_back(std::move(filename));
            }
        }
        closedir(directory_handle);
        // Match upstream CLEO's case-insensitive ordering so script start order
        // is the same. stable_sort keeps names that differ only by case in a
        // deterministic order for a given directory listing.
        std::stable_sort(
            filenames.begin(), filenames.end(),
            scm_vm::CompareScriptFileNames);

        for (const std::string& filename : filenames) {
            if (script_count_ >= kMaxScripts) break;

            const std::size_t aligned_offset =
                (used_bytes_ + 3U) & ~static_cast<std::size_t>(3U);
            if (aligned_offset > code_buffer_.size()) break;

            std::size_t code_size = 0U;
            if (!ReadScriptFile(
                    directory, filename,
                    code_buffer_.data() + aligned_offset,
                    code_buffer_.size() - aligned_offset,
                    &code_size)) {
                continue;
            }

            ScriptRecord& record = scripts_[script_count_];
            record.offset = aligned_offset;
            record.size = code_size;
            std::snprintf(
                record.name, sizeof(record.name), "%s", filename.c_str());
            used_bytes_ = aligned_offset + code_size;
            ++script_count_;
        }

        if (script_count_ == 0U) {
            preloaded_ = true;
            return true;
        }

        // Register exact bytecode regions, then assign each one a stable
        // 32-bit SCM alias for legacy label-address opcodes.
        const uintptr_t virtual_owner =
            reinterpret_cast<uintptr_t>(code_buffer_.data());
        for (std::size_t index = 0U; index < script_count_; ++index) {
            ScriptRecord& record = scripts_[index];
            const uint8_t* script_begin =
                code_buffer_.data() + record.offset;
            if (!RegisterExternalScriptBytecodeRegion(
                    script_begin, record.size, kCleoScriptRegionOwner)) {
                (void)UnregisterExternalScriptBytecodeRegions(
                    kCleoScriptRegionOwner);
                (void)::cleomod::abi::VirtualAddresses().UnmapOwned(
                    virtual_owner);
                scripts_ = {};
                script_count_ = 0U;
                used_bytes_ = 0U;
                return false;
            }
            if (!::cleomod::abi::VirtualAddresses().Map(
                    reinterpret_cast<uintptr_t>(script_begin),
                    record.size, record.scm_base, virtual_owner)) {
                (void)UnregisterExternalScriptBytecodeRegions(
                    kCleoScriptRegionOwner);
                (void)::cleomod::abi::VirtualAddresses().UnmapOwned(
                    virtual_owner);
                scripts_ = {};
                script_count_ = 0U;
                used_bytes_ = 0U;
                return false;
            }
        }

        preloaded_ = true;
        return true;
    } catch (...) {
        (void)UnregisterExternalScriptBytecodeRegions(
            kCleoScriptRegionOwner);
        (void)::cleomod::abi::VirtualAddresses().UnmapOwned(
            reinterpret_cast<uintptr_t>(code_buffer_.data()));
        scripts_ = {};
        script_count_ = 0U;
        used_bytes_ = 0U;
        return false;
    }
}

bool Gtasa210CleoScriptLoader::LaunchPendingScripts() noexcept {
    if (!preloaded_ || script_count_ == 0U) return true;

    if (started_count() == 0U) {
        scm_vm::ProcessMutexVariables().Clear();
    }

    bool all_started = true;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        if (record.started) continue;

        record.handle = CTheScripts::StartNewScript(
            code_buffer_.data() + record.offset);
        if (record.handle == nullptr) {
            all_started = false;
            continue;
        }
        record.started = true;
    }
    return all_started;
}


void Gtasa210CleoScriptLoader::ResetForScriptManagerInit() noexcept {
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        record.handle = nullptr;
        record.started = false;
        record.detached_for_save = false;
        record.register_context.fill(0U);
    }
    scm_vm::ProcessMutexVariables().Clear();
}

std::size_t Gtasa210CleoScriptLoader::DetachOwnedScriptsForSave() noexcept {
    CRunningScript*& active_head = CTheScripts::pActiveScripts;
    std::size_t detached = 0U;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        if (!record.started || record.handle == nullptr ||
            record.detached_for_save) {
            continue;
        }
        if (scm_vm::DetachScriptFromList(active_head, record.handle)) {
            record.detached_for_save = true;
            ++detached;
        }
    }
    return detached;
}

std::size_t Gtasa210CleoScriptLoader::ReattachOwnedScriptsAfterSave() noexcept {
    CRunningScript*& active_head = CTheScripts::pActiveScripts;
    std::size_t reattached = 0U;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        if (!record.started || record.handle == nullptr ||
            !record.detached_for_save) {
            continue;
        }
        if (scm_vm::AppendScriptToList(active_head, record.handle)) {
            record.detached_for_save = false;
            ++reattached;
        }
    }
    return reattached;
}

void Gtasa210CleoScriptLoader::OnScriptTerminated(
    CRunningScript* script) noexcept {
    if (script == nullptr) return;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        if (record.started && record.handle == script) {
            record.handle = nullptr;
            record.started = false;
            record.detached_for_save = false;
            record.register_context.fill(0U);
            return;
        }
    }
}

std::size_t Gtasa210CleoScriptLoader::started_count() const noexcept {
    std::size_t count = 0U;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        if (scripts_[index].started) ++count;
    }
    return count;
}

bool Gtasa210CleoScriptLoader::OwnsScript(
    CRunningScript* script) const noexcept {
    if (script == nullptr) return false;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        const ScriptRecord& record = scripts_[index];
        if (record.started && record.handle == script &&
            script->m_pBaseIP == code_buffer_.data() + record.offset) {
            return true;
        }
    }
    return false;
}

uint32_t* Gtasa210CleoScriptLoader::FindRegisterContext(
    CRunningScript* script) noexcept {
    if (script == nullptr) return nullptr;
    for (std::size_t index = 0U; index < script_count_; ++index) {
        ScriptRecord& record = scripts_[index];
        if (record.started && record.handle == script &&
            script->m_pBaseIP == code_buffer_.data() + record.offset) {
            return record.register_context.data();
        }
    }
    return nullptr;
}

bool Gtasa210CleoScriptLoader::EncodeScriptOffset(
    CRunningScript* script,
    int32_t offset,
    uint32_t* scm_address) const noexcept {
    if (script == nullptr || scm_address == nullptr) return false;

    for (std::size_t index = 0U; index < script_count_; ++index) {
        const ScriptRecord& record = scripts_[index];
        if (!record.started || record.handle != script ||
            script->m_pBaseIP != code_buffer_.data() + record.offset) {
            continue;
        }

        return EncodeBoundedScriptLabelAddress(
            record.scm_base,
            static_cast<uint32_t>(record.size),
            offset,
            scm_address);
    }
    return false;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
