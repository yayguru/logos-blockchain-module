#pragma once

#include <cstdint>

// Module diagnostics. Use module_log::print instead of fprintf(stderr, ...).
//
// print() never blocks on stderr. It formats the line, puts it on a bounded
// in-memory queue and returns; one logger thread writes the queue to stderr.
// The host reads this process's stderr through a pipe. If nobody drains that
// pipe, a direct fprintf(stderr) blocks, and the CRT's stderr lock then
// blocks every other thread that logs, including the host's dispatch thread.
// With this logger only the logger thread waits. While the queue is full,
// new lines are dropped and counted, and the count is reported once stderr
// drains again.
namespace module_log {

#if defined(__MINGW32__)
    __attribute__((format(gnu_printf, 1, 2)))
#elif defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    void print(const char* format, ...);

    // Lines dropped because the queue was full, since the process started.
    std::uint64_t dropped();

} // namespace module_log
