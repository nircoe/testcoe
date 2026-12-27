#include <testcoe/terminal_utils.hpp>

#ifdef _WIN32
    #include <fcntl.h>
    #include <io.h>
    #include <windows.h>
    #ifdef _MSC_VER
        #include <share.h>
    #endif
#else
    #include <fcntl.h>
    #include <unistd.h>
    #ifdef __EMSCRIPTEN__
        #include <emscripten/em_asm.h>
    #endif
#endif
#include <cstdio>
#include <iostream>

namespace testcoe
{
    namespace terminal
    {
        namespace
        {
            int g_saved_stdout = -1;

            int stdout_descriptor()
            {
#ifdef _WIN32
                return _fileno(stdout);
#else
                return fileno(stdout);
#endif
            }

            int open_null_device()
            {
#ifdef _MSC_VER
                int descriptor = -1;
                if (_sopen_s(&descriptor, "NUL", _O_WRONLY, _SH_DENYNO, 0) != 0) return -1;
                return descriptor;
#elif defined(_WIN32)
                return _open("NUL", _O_WRONLY);
#else
                return open("/dev/null", O_WRONLY);
#endif
            }

            int duplicate_descriptor(int descriptor)
            {
#ifdef _WIN32
                return _dup(descriptor);
#else
                const int copy = dup(descriptor);
                if (copy != -1) fcntl(copy, F_SETFD, FD_CLOEXEC);
                return copy;
#endif
            }

            bool replace_descriptor(int source, int target)
            {
#ifdef _WIN32
                return _dup2(source, target) == 0;
#else
                return dup2(source, target) != -1;
#endif
            }

            void close_descriptor(int descriptor)
            {
#ifdef _WIN32
                _close(descriptor);
#else
                close(descriptor);
#endif
            }
        } // namespace

        // On Windows this also turns ANSI processing on for the console.
        bool is_ansi_enabled()
        {
#ifdef _WIN32
            HANDLE output_handle = GetStdHandle(STD_OUTPUT_HANDLE);
            DWORD mode = 0;

            if (output_handle == INVALID_HANDLE_VALUE || !GetConsoleMode(output_handle, &mode)) return false;

            return static_cast<bool>(SetConsoleMode(output_handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING));
#else
            return true;
#endif
        }

        void clear()
        {
#ifdef _WIN32
            if (!is_ansi_enabled())
            {
                HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
                COORD origin = {0, 0};
                DWORD chars_written;
                CONSOLE_SCREEN_BUFFER_INFO csbi;

                if (console == INVALID_HANDLE_VALUE || !GetConsoleScreenBufferInfo(console, &csbi))
                    return; // can't clear, leave the screen as it is

                DWORD console_size = csbi.dwSize.X * csbi.dwSize.Y;
                FillConsoleOutputCharacter(console, ' ', console_size, origin, &chars_written);
                SetConsoleCursorPosition(console, origin);
                return;
            }
#endif
            // \033[H moves cursor to top-left corner
            // \033[J clears the screen from cursor to end
            std::cout << "\033[H\033[J";
        }

        // Distinct from is_ansi_enabled(): TTY-ness, not ANSI capability. A pipe is never
        // interactive regardless of color support.
        bool is_interactive()
        {
#ifdef _WIN32
            return _isatty(_fileno(stdout)) != 0;
#elif defined(__EMSCRIPTEN__)
            // Emscripten's isatty() is true even for a pipe, so ask Node. A browser has no process.
            return MAIN_THREAD_EM_ASM_INT({
                       return typeof process != "undefined" && process.stdout && process.stdout.isTTY ? 1 : 0;
                   }) != 0;
#else
            return isatty(STDOUT_FILENO) != 0;
#endif
        }

        void hide_stdout()
        {
            if (g_saved_stdout != -1) return;

            std::cout.flush();
            std::fflush(stdout);

            // Negative when there is no stdout, and MSVC ends the process if _dup gets that
            const int target = stdout_descriptor();
            if (target < 0) return;

            const int saved = duplicate_descriptor(target);
            if (saved == -1) return;

            const int null_device = open_null_device();
            if (null_device != -1 && replace_descriptor(null_device, target))
                g_saved_stdout = saved;
            else
                close_descriptor(saved);

            if (null_device != -1) close_descriptor(null_device);
        }

        void show_stdout()
        {
            if (g_saved_stdout == -1) return;

            // Flush while still hidden, so buffered test output goes to the null device
            std::cout.flush();
            std::fflush(stdout);

            replace_descriptor(g_saved_stdout, stdout_descriptor());
            close_descriptor(g_saved_stdout);
            g_saved_stdout = -1;
        }
    } // namespace terminal
} // namespace testcoe
