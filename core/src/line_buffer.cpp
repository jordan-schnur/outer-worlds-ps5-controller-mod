#include "ow2ds/line_buffer.h"

namespace ow2ds {

LineBuffer::LineBuffer(std::size_t max_line) : max_line_(max_line) {}

std::vector<std::string> LineBuffer::feed(std::string_view bytes) {
    std::vector<std::string> lines;
    for (const char ch : bytes) {
        if (ch == '\n') {
            if (!partial_.empty() && partial_.back() == '\r') partial_.pop_back();
            if (discarding_ || partial_.size() > max_line_) {
                ++dropped_;
            } else {
                lines.push_back(partial_);
            }
            partial_.clear();
            discarding_ = false;
            continue;
        }
        if (discarding_) continue;
        partial_.push_back(ch);
        // One byte of slack so a line of exactly max_line followed by "\r\n"
        // is still accepted.
        if (partial_.size() > max_line_ + 1) {
            discarding_ = true;
            partial_.clear();
        }
    }
    return lines;
}

std::size_t LineBuffer::take_dropped() {
    const std::size_t n = dropped_;
    dropped_ = 0;
    return n;
}

void LineBuffer::clear() {
    partial_.clear();
    discarding_ = false;
}

}  // namespace ow2ds
