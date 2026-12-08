#include "module_log.h"

#include <condition_variable>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <dlfcn.h>
#include <unistd.h>
#endif

namespace module_log {
    namespace {

        constexpr std::size_t kMaxQueuedLines = 4096;
        constexpr std::size_t kMaxQueuedBytes = std::size_t(4) << 20;
        // Block JSON can be large (inscriptions); longer lines are cut.
        constexpr std::size_t kMaxLineBytes = std::size_t(16) << 10;
        constexpr std::size_t kMaxWriteBytes = std::size_t(64) << 10;

        struct State {
            std::mutex mutex;
            std::condition_variable wake;
            std::deque<std::string> queue;
            std::size_t queued_bytes = 0;
            std::uint64_t dropped = 0;
            std::uint64_t unreported = 0;
            bool started = false;
            bool running = false;
        };

        // Never destroyed: the logger thread can still be inside a blocked write when
        // the module is unloaded or the process exits.
        State& state() {
            static State* s = new State;
            return *s;
        }

        // Writes straight to the stderr handle, not through the CRT FILE, so a
        // blocked write never holds the CRT stderr lock.
        void write_all(const char* data, std::size_t size) {
#ifdef _WIN32
            const HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
            if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
                return;
            while (size > 0) {
                DWORD written = 0;
                if (!WriteFile(handle, data, static_cast<DWORD>(size), &written, nullptr) || written == 0)
                    return;
                data += written;
                size -= written;
            }
#else
            while (size > 0) {
                const ssize_t written = ::write(STDERR_FILENO, data, size);
                if (written < 0 && errno == EINTR)
                    continue;
                if (written <= 0)
                    return;
                data += written;
                size -= static_cast<std::size_t>(written);
            }
#endif
        }

        void run() {
            State& s = state();
            std::unique_lock<std::mutex> lock(s.mutex);
            for (;;) {
                s.wake.wait(lock, [&] { return !s.queue.empty() || s.unreported > 0; });
                std::string text;
                if (s.unreported > 0) {
                    text = "module_log: dropped " + std::to_string(s.unreported) +
                           " line(s) while stderr was not being read\n";
                    s.unreported = 0;
                }
                while (!s.queue.empty() && text.size() < kMaxWriteBytes) {
                    s.queued_bytes -= s.queue.front().size();
                    text += s.queue.front();
                    s.queue.pop_front();
                }
                lock.unlock();
                write_all(text.data(), text.size());
                lock.lock();
            }
        }

        // Keeps this library loaded for the life of the process, because the logger
        // thread runs its code and never exits.
        void pin_library() {
#ifdef _WIN32
            HMODULE self = nullptr;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&run),
                &self
            );
#else
            Dl_info info{};
            if (dladdr(reinterpret_cast<void*>(&run), &info) && info.dli_fname)
                (void)dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);
#endif
        }

        // Called with the state lock held.
        void start(State& s) {
            s.started = true;
            try {
                std::thread(run).detach();
                pin_library();
                s.running = true;
            } catch (...) {
                // No logger thread: every line is dropped and counted.
            }
        }

    } // namespace

    void print(const char* format, ...) {
        char buffer[1024];
        std::va_list args;
        va_start(args, format);
        std::va_list again;
        va_copy(again, args);
        const int length = std::vsnprintf(buffer, sizeof buffer, format, args);
        va_end(args);
        std::string line;
        if (length >= 0 && static_cast<std::size_t>(length) < sizeof buffer) {
            line.assign(buffer, static_cast<std::size_t>(length));
        } else if (length >= 0) {
            line.resize(static_cast<std::size_t>(length));
            std::vsnprintf(line.data(), line.size() + 1, format, again);
        }
        va_end(again);
        if (length < 0)
            return;
        if (line.size() > kMaxLineBytes) {
            line.resize(kMaxLineBytes);
            line += " ... [line cut]\n";
        }

        State& s = state();
        std::lock_guard<std::mutex> lock(s.mutex);
        if (!s.started)
            start(s);
        if (!s.running || s.queue.size() >= kMaxQueuedLines || s.queued_bytes + line.size() > kMaxQueuedBytes) {
            ++s.dropped;
            ++s.unreported;
            return;
        }
        s.queued_bytes += line.size();
        s.queue.push_back(std::move(line));
        s.wake.notify_one();
    }

    std::uint64_t dropped() {
        State& s = state();
        std::lock_guard<std::mutex> lock(s.mutex);
        return s.dropped;
    }

} // namespace module_log
