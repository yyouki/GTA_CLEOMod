#include "bytecode_cursor.h"

#include <cstring>

namespace cleomod {
namespace scm_vm {

BytecodeCursor::BytecodeCursor(
    const uint8_t* data,
    std::size_t size,
    std::size_t initial_offset) noexcept
    : data_(data),
      size_(size),
      offset_(initial_offset),
      valid_(data != nullptr && initial_offset <= size) {}

bool BytecodeCursor::valid() const noexcept {
    return valid_;
}

std::size_t BytecodeCursor::position() const noexcept {
    return offset_;
}

std::size_t BytecodeCursor::remaining() const noexcept {
    return valid_ && offset_ <= size_ ? size_ - offset_ : 0U;
}

bool BytecodeCursor::HasBytes(std::size_t count) const noexcept {
    return valid_ && offset_ <= size_ && count <= size_ - offset_;
}

BytecodeReadStatus BytecodeCursor::ReadU8(uint8_t* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(1U)) return BytecodeReadStatus::kOutOfBounds;

    const uint8_t decoded = data_[offset_];
    *value = decoded;
    ++offset_;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadU16(uint16_t* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(2U)) return BytecodeReadStatus::kOutOfBounds;

    const uint16_t decoded =
        static_cast<uint16_t>(data_[offset_]) |
        static_cast<uint16_t>(
            static_cast<uint16_t>(data_[offset_ + 1U]) << 8U);
    *value = decoded;
    offset_ += 2U;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadU32(uint32_t* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(4U)) return BytecodeReadStatus::kOutOfBounds;

    const uint32_t decoded =
        static_cast<uint32_t>(data_[offset_]) |
        (static_cast<uint32_t>(data_[offset_ + 1U]) << 8U) |
        (static_cast<uint32_t>(data_[offset_ + 2U]) << 16U) |
        (static_cast<uint32_t>(data_[offset_ + 3U]) << 24U);
    *value = decoded;
    offset_ += 4U;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadBytes(
    uint8_t* destination,
    std::size_t count) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (count > 0U && destination == nullptr) {
        return BytecodeReadStatus::kInvalidOutput;
    }
    if (!HasBytes(count)) return BytecodeReadStatus::kOutOfBounds;

    if (count > 0U) {
        std::memcpy(destination, data_ + offset_, count);
    }
    offset_ += count;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadI32(int32_t* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;

    uint32_t raw_value = 0;
    const BytecodeReadStatus status = ReadU32(&raw_value);
    if (status != BytecodeReadStatus::kOk) return status;

    int32_t decoded = 0;
    static_assert(sizeof(decoded) == sizeof(raw_value),
                  "SCM signed operands must be 32 bits.");
    std::memcpy(&decoded, &raw_value, sizeof(decoded));
    *value = decoded;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadFixed8String(std::string* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(8U)) return BytecodeReadStatus::kOutOfBounds;

    const void* terminator = std::memchr(data_ + offset_, 0, 8U);
    if (terminator == nullptr) {
        return BytecodeReadStatus::kMissingTerminator;
    }

    const std::size_t length =
        static_cast<const uint8_t*>(terminator) - (data_ + offset_);
    std::string decoded(
        reinterpret_cast<const char*>(data_ + offset_), length);
    *value = decoded;
    offset_ += 8U;
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadMarkedShortString(
    uint8_t marker,
    std::string* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(1U)) return BytecodeReadStatus::kOutOfBounds;
    if (data_[offset_] != marker) {
        return BytecodeReadStatus::kUnexpectedMarker;
    }
    if (!HasBytes(2U)) return BytecodeReadStatus::kOutOfBounds;

    const std::size_t available = remaining() - 1U;
    const void* terminator =
        std::memchr(data_ + offset_ + 1U, 0, available);
    if (terminator == nullptr) {
        return BytecodeReadStatus::kMissingTerminator;
    }

    const std::size_t length =
        static_cast<const uint8_t*>(terminator) - (data_ + offset_ + 1U);
    std::string decoded(
        reinterpret_cast<const char*>(data_ + offset_ + 1U), length);
    *value = decoded;
    offset_ += length + 2U;  // marker + characters + terminating NUL.
    return BytecodeReadStatus::kOk;
}

BytecodeReadStatus BytecodeCursor::ReadLengthPrefixedString(
    uint8_t marker,
    std::string* value) {
    if (!valid_) return BytecodeReadStatus::kInvalidCursor;
    if (value == nullptr) return BytecodeReadStatus::kInvalidOutput;
    if (!HasBytes(1U)) return BytecodeReadStatus::kOutOfBounds;
    if (data_[offset_] != marker) {
        return BytecodeReadStatus::kUnexpectedMarker;
    }
    if (!HasBytes(2U)) return BytecodeReadStatus::kOutOfBounds;

    const std::size_t length = data_[offset_ + 1U];
    if (!HasBytes(length + 2U)) {
        return BytecodeReadStatus::kOutOfBounds;
    }

    std::string decoded(
        reinterpret_cast<const char*>(data_ + offset_ + 2U), length);
    *value = decoded;
    offset_ += length + 2U;
    return BytecodeReadStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
