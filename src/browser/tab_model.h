#pragma once
#include <cstddef>
#include <utility>
#include <vector>

// Positions in the visible strip are independent of browser identifiers.
template<class Tab>
class TabModel {
public:
    static constexpr size_t slots = 5;
    size_t count() const { return items_.size(); }
    size_t active() const { return current_; }
    size_t first() const {
        if (count() <= slots || current_ < slots / 2) return 0;
        const size_t start = current_ - slots / 2;
        return start + slots > count() ? count() - slots : start;
    }
    Tab& operator[](size_t index) { return items_[index]; }
    void append(Tab item) {
        items_.push_back(std::move(item));
        current_ = count() - 1;
    }
    bool select(size_t index) {
        if (index >= count()) return false;
        current_ = index;
        return true;
    }
    void cycle(bool backwards) {
        if (count()) current_ = (current_ + (backwards ? count() - 1 : 1)) % count();
    }
    bool erase(size_t index) {
        if (index >= count()) return false;
        items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
        if (current_ > index || (current_ && current_ == count())) --current_;
        return true;
    }
    void clear() { items_.clear(); current_ = 0; }
private:
    std::vector<Tab> items_;
    size_t current_ = 0;
};
