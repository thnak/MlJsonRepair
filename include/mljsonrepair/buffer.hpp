#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace mljsonrepair {

// Growable byte buffer for streaming JSON input. Callers append chunks with
// append(), inspect the unconsumed region with view(), and advance the
// consumed cursor with commit() as they successfully process bytes.
// compact() reclaims storage for already-committed bytes.
class StreamBuffer {
public:
    void append(std::string_view chunk);

    // Bytes from the current commit cursor to the end of buffered data.
    [[nodiscard]] std::string_view view() const noexcept;

    // Bytes appended but not yet committed.
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;

    // Advances the commit cursor by `count` bytes. Throws std::out_of_range
    // if count exceeds size().
    void commit(std::size_t count);

    // Drops already-committed bytes from the front of the underlying storage.
    void compact();

    void clear() noexcept;

private:
    std::string data_;
    std::size_t cursor_ = 0;
};

} // namespace mljsonrepair
