#pragma once

#include <cstddef>
#include <cstdint>

namespace bf6io {

class MemoryBackend {
public:
    virtual ~MemoryBackend() = default;

    virtual bool read(std::uint64_t address, void* buffer, std::size_t size) = 0;
    virtual bool write(std::uint64_t address, const void* buffer, std::size_t size) = 0;
    virtual std::uint64_t module_base() const = 0;
    virtual bool alive() const = 0;

    template <typename T>
    bool read_object(std::uint64_t address, T& out) {
        return read(address, &out, sizeof(T));
    }

    template <typename T>
    bool write_object(std::uint64_t address, const T& value) {
        return write(address, &value, sizeof(T));
    }
};

}  // namespace bf6io
