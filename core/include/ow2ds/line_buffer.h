#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

// Splits the pipe's byte stream into protocol lines. A client can send any
// bytes at all, so a line longer than max_line is dropped whole instead of
// growing the buffer, and reading resumes after its newline.
class LineBuffer {
public:
    static constexpr std::size_t kDefaultMaxLine = 1024;

    explicit LineBuffer(std::size_t max_line = kDefaultMaxLine);

    // Returns the lines completed by these bytes, without '\n' and without a
    // trailing '\r'. Never throws on input; only allocation can fail.
    std::vector<std::string> feed(std::string_view bytes);

    // Overlong lines dropped since the last call; resets the count.
    std::size_t take_dropped();

    // Forgets a partial line, as when a client disconnects mid-line.
    void clear();

private:
    std::size_t max_line_;
    std::string partial_;
    bool discarding_ = false;
    std::size_t dropped_ = 0;
};

}  // namespace ow2ds
