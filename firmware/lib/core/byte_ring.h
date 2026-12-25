#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Ring buffer over memory that somebody else owns. One task only: no locks.
class ByteRing {
public:
    ByteRing(uint8_t* mem, size_t capacity) : mem_(mem), capacity_(capacity) {}
    size_t size() const { return size_; }
    size_t space() const { return capacity_ - size_; }
    void clear() { head_ = size_ = 0; }

    size_t write(const uint8_t* data, size_t n) {  // returns how much fitted
        if (n > space()) n = space();
        const size_t at = (head_ + size_) % capacity_;
        const size_t first = n < capacity_ - at ? n : capacity_ - at;
        memcpy(mem_ + at, data, first);
        memcpy(mem_, data + first, n - first);
        size_ += n;
        return n;
    }
    const uint8_t* front(size_t& n) const {  // oldest bytes, up to where the memory wraps
        n = size_ < capacity_ - head_ ? size_ : capacity_ - head_;
        return mem_ + head_;
    }
    void drop(size_t n) {
        if (n > size_) n = size_;
        head_ = (head_ + n) % capacity_;
        size_ -= n;
    }

private:
    uint8_t* mem_;
    size_t capacity_, head_ = 0, size_ = 0;
};
