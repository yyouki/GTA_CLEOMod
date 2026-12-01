#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace cleomod {
namespace scm_vm {

enum class BytecodeReadStatus : uint8_t {
    kOk,
    kInvalidCursor,
    kInvalidOutput,
    kOutOfBounds,
    kUnexpectedMarker,
    kMissingTerminator
};

// A bounded, little-endian cursor over immutable SCM bytecode.
class BytecodeCursor {
public:
    BytecodeCursor(
        const uint8_t* data,
        std::size_t size,
        std::size_t initial_offset = 0) noexcept;

    bool valid() const noexcept;
    std::size_t position() const noexcept;
    std::size_t remaining() const noexcept;

    BytecodeReadStatus ReadU8(uint8_t* value);
    BytecodeReadStatus ReadU16(uint16_t* value);
    BytecodeReadStatus ReadU32(uint32_t* value);
    BytecodeReadStatus ReadI32(int32_t* value);
    BytecodeReadStatus ReadBytes(uint8_t* destination, std::size_t count);

    // Legacy CLEO fixed-string encoding: an 8-byte slot with a NUL terminator.
    BytecodeReadStatus ReadFixed8String(std::string* value);

    // VCS short-string encoding: marker, NUL-terminated bytes, then cursor end.
    BytecodeReadStatus ReadMarkedShortString(
        uint8_t marker,
        std::string* value);

    // Legacy long-string encoding: marker, uint8 length, then exactly length bytes.
    BytecodeReadStatus ReadLengthPrefixedString(
        uint8_t marker,
        std::string* value);

private:
    bool HasBytes(std::size_t count) const noexcept;

    const uint8_t* data_;
    std::size_t size_;
    std::size_t offset_;
    bool valid_;
};

}  // namespace scm_vm
}  // namespace cleomod
