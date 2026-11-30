#include "scm_native_handle_table.h"

namespace cleomod {
namespace abi {

bool ScmNativeHandleTable::IsValidKind(NativeHandleKind kind) {
    const uint8_t value = static_cast<uint8_t>(kind);
    return value >= static_cast<uint8_t>(NativeHandleKind::kFile) &&
           value <= static_cast<uint8_t>(NativeHandleKind::kDirectoryScan);
}

int32_t ScmNativeHandleTable::Encode(NativeHandleKind kind,
                                     uint16_t generation,
                                     uint16_t index) {
    const uint32_t encoded_kind =
        static_cast<uint32_t>(static_cast<uint8_t>(kind)) << 28;
    const uint32_t encoded_generation =
        static_cast<uint32_t>(generation) << 16;
    const uint32_t encoded_index = static_cast<uint32_t>(index) + 1U;

    return static_cast<int32_t>(encoded_kind | encoded_generation | encoded_index);
}

bool ScmNativeHandleTable::Decode(int32_t scm_value,
                                  NativeHandleKind& kind,
                                  uint16_t& generation,
                                  uint16_t& index) {
    if (scm_value <= 0) {
        return false;
    }

    const uint32_t raw = static_cast<uint32_t>(scm_value);
    const uint8_t kind_value = static_cast<uint8_t>((raw >> 28) & 0x7U);
    const uint16_t decoded_generation =
        static_cast<uint16_t>((raw >> 16) & 0x0FFFU);
    const uint16_t encoded_index = static_cast<uint16_t>(raw & 0xFFFFU);

    if (kind_value == 0 || kind_value > 7 ||
        decoded_generation == 0 || encoded_index == 0) {
        return false;
    }

    kind = static_cast<NativeHandleKind>(kind_value);
    generation = decoded_generation;
    index = static_cast<uint16_t>(encoded_index - 1U);
    return true;
}

bool ScmNativeHandleTable::Insert(NativeHandleKind kind,
                                  uintptr_t native_value,
                                  int32_t& scm_value,
                                  uintptr_t owner_native_value) {
    if (!IsValidKind(kind) || native_value == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    uint16_t index = 0;
    bool found_slot = false;

    while (!free_slots_.empty()) {
        index = free_slots_.back();
        free_slots_.pop_back();

        if (index < slots_.size()) {
            Slot& slot = slots_[index];
            if (!slot.retired && slot.native_value == 0 &&
                slot.kind == NativeHandleKind::kInvalid &&
                slot.generation != 0) {
                found_slot = true;
                break;
            }
        }
    }

    if (!found_slot) {
        if (slots_.size() >= kMaxSlots) {
            return false;
        }

        slots_.push_back(Slot{});

        index = static_cast<uint16_t>(slots_.size() - 1U);
    }

    Slot& slot = slots_[index];
    slot.native_value = native_value;
    slot.owner_native_value = owner_native_value;
    slot.kind = kind;
    slot.retired = false;
    scm_value = Encode(kind, slot.generation, index);
    ++active_count_;
    return true;
}

bool ScmNativeHandleTable::Resolve(int32_t scm_value,
                                   NativeHandleKind expected_kind,
                                   uintptr_t& native_value) const {
    NativeHandleKind kind = NativeHandleKind::kInvalid;
    uint16_t generation = 0;
    uint16_t index = 0;

    if (!IsValidKind(expected_kind) ||
        !Decode(scm_value, kind, generation, index) ||
        kind != expected_kind) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (index >= slots_.size()) {
        return false;
    }

    const Slot& slot = slots_[index];
    if (slot.retired || slot.kind != expected_kind ||
        slot.generation != generation || slot.native_value == 0) {
        return false;
    }

    native_value = slot.native_value;
    return true;
}

bool ScmNativeHandleTable::ResolveAny(int32_t scm_value,
                                      uintptr_t& native_value) const {
    NativeHandleKind kind = NativeHandleKind::kInvalid;
    uint16_t generation = 0;
    uint16_t index = 0;

    if (!Decode(scm_value, kind, generation, index) || !IsValidKind(kind)) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (index >= slots_.size()) {
        return false;
    }

    const Slot& slot = slots_[index];
    if (slot.retired || slot.kind != kind ||
        slot.generation != generation || slot.native_value == 0) {
        return false;
    }

    native_value = slot.native_value;
    return true;
}

bool ScmNativeHandleTable::Erase(int32_t scm_value,
                                 NativeHandleKind expected_kind,
                                 uintptr_t* native_value) {
    NativeHandleKind kind = NativeHandleKind::kInvalid;
    uint16_t generation = 0;
    uint16_t index = 0;

    if (!IsValidKind(expected_kind) ||
        !Decode(scm_value, kind, generation, index) ||
        kind != expected_kind) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (index >= slots_.size()) {
        return false;
    }

    Slot& slot = slots_[index];
    if (slot.retired || slot.kind != expected_kind ||
        slot.generation != generation || slot.native_value == 0) {
        return false;
    }

    if (native_value != nullptr) {
        *native_value = slot.native_value;
    }

    slot.native_value = 0;
    slot.owner_native_value = 0;
    slot.kind = NativeHandleKind::kInvalid;
    --active_count_;

    if (slot.generation == kMaxGeneration) {
        // Do not recycle a slot if doing so could revive an old token.
        slot.retired = true;
        return true;
    }

    ++slot.generation;
    free_slots_.push_back(index);

    return true;
}

size_t ScmNativeHandleTable::EraseNative(NativeHandleKind kind,
                                                      uintptr_t native_value) {
    if (!IsValidKind(kind) || native_value == 0) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    size_t matching_count = 0;
    for (const Slot& slot : slots_) {
        if (!slot.retired && slot.kind == kind &&
            slot.native_value == native_value) {
            ++matching_count;
        }
    }

    // Reserve before invalidating slots so allocation failure leaves all
    // handles intact rather than leaving an inconsistent free list.
    free_slots_.reserve(free_slots_.size() + matching_count);
    size_t invalidated = 0;

    for (size_t i = 0; i < slots_.size(); ++i) {
        Slot& slot = slots_[i];
        if (slot.retired || slot.kind != kind ||
            slot.native_value != native_value) {
            continue;
        }

        slot.native_value = 0;
        slot.owner_native_value = 0;
        slot.kind = NativeHandleKind::kInvalid;
        --active_count_;
        ++invalidated;

        if (slot.generation == kMaxGeneration) {
            slot.retired = true;
        } else {
            ++slot.generation;
            free_slots_.push_back(static_cast<uint16_t>(i));
        }
    }

    return invalidated;
}

size_t ScmNativeHandleTable::EraseOwned(NativeHandleKind kind,
                                                    uintptr_t owner_native_value) {
    if (!IsValidKind(kind) || owner_native_value == 0) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    size_t matching_count = 0;
    for (const Slot& slot : slots_) {
        if (!slot.retired && slot.kind == kind &&
            slot.owner_native_value == owner_native_value &&
            slot.native_value != 0) {
            ++matching_count;
        }
    }

    free_slots_.reserve(free_slots_.size() + matching_count);
    size_t invalidated = 0;

    for (size_t i = 0; i < slots_.size(); ++i) {
        Slot& slot = slots_[i];
        if (slot.retired || slot.kind != kind ||
            slot.owner_native_value != owner_native_value ||
            slot.native_value == 0) {
            continue;
        }

        slot.native_value = 0;
        slot.owner_native_value = 0;
        slot.kind = NativeHandleKind::kInvalid;
        --active_count_;
        ++invalidated;

        if (slot.generation == kMaxGeneration) {
            slot.retired = true;
        } else {
            ++slot.generation;
            free_slots_.push_back(static_cast<uint16_t>(i));
        }
    }

    return invalidated;
}

size_t ScmNativeHandleTable::InvalidateKind(NativeHandleKind kind) {
    if (!IsValidKind(kind)) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    size_t invalidated = 0;

    for (size_t i = 0; i < slots_.size(); ++i) {
        Slot& slot = slots_[i];
        if (slot.retired || slot.kind != kind || slot.native_value == 0) {
            continue;
        }

        slot.native_value = 0;
        slot.owner_native_value = 0;
        slot.kind = NativeHandleKind::kInvalid;
        --active_count_;
        ++invalidated;

        if (slot.generation == kMaxGeneration) {
            slot.retired = true;
        } else {
            ++slot.generation;
            free_slots_.push_back(static_cast<uint16_t>(i));
        }
    }

    return invalidated;
}

std::vector<uintptr_t> ScmNativeHandleTable::TakeKind(NativeHandleKind kind) {
    std::vector<uintptr_t> native_values;
    if (!IsValidKind(kind)) {
        return native_values;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    size_t matching_count = 0;
    for (const Slot& slot : slots_) {
        if (!slot.retired && slot.kind == kind && slot.native_value != 0) {
            ++matching_count;
        }
    }

    // Reserve before mutating slots so allocation failure leaves the table intact.
    native_values.reserve(matching_count);
    free_slots_.reserve(free_slots_.size() + matching_count);

    for (size_t i = 0; i < slots_.size(); ++i) {
        Slot& slot = slots_[i];
        if (slot.retired || slot.kind != kind || slot.native_value == 0) {
            continue;
        }

        native_values.push_back(slot.native_value);
        slot.native_value = 0;
        slot.owner_native_value = 0;
        slot.kind = NativeHandleKind::kInvalid;
        --active_count_;

        if (slot.generation == kMaxGeneration) {
            slot.retired = true;
        } else {
            ++slot.generation;
            free_slots_.push_back(static_cast<uint16_t>(i));
        }
    }

    return native_values;
}

size_t ScmNativeHandleTable::ActiveCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_count_;
}

}  // namespace abi
}  // namespace cleo
