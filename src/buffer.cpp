#include "mljsonrepair/buffer.hpp"

#include <stdexcept>

namespace mljsonrepair {

void StreamBuffer::append(std::string_view chunk) {
    data_.append(chunk);
}

std::string_view StreamBuffer::view() const noexcept {
    return std::string_view(data_).substr(cursor_);
}

std::size_t StreamBuffer::size() const noexcept {
    return data_.size() - cursor_;
}

bool StreamBuffer::empty() const noexcept {
    return size() == 0;
}

void StreamBuffer::commit(std::size_t count) {
    if (count > size()) {
        throw std::out_of_range("StreamBuffer::commit: count exceeds available bytes");
    }
    cursor_ += count;
}

void StreamBuffer::compact() {
    if (cursor_ == 0) {
        return;
    }
    data_.erase(0, cursor_);
    cursor_ = 0;
}

void StreamBuffer::clear() noexcept {
    data_.clear();
    cursor_ = 0;
}

} // namespace mljsonrepair
