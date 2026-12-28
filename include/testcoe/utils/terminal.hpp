#pragma once

namespace testcoe
{
    namespace terminal
    {
        void clear();
        bool is_ansi_enabled();
        bool is_interactive();
        void hide_stdout();
        void show_stdout();
    } // namespace terminal
} // namespace testcoe
