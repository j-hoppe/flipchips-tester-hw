// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// Console: teed stdout + tester.log output, raw-mode keyboard input.
// Absorbs print()/print_timestamp()/print_bin8()/get_a_key() from tester.c
// and the termios _kbhit()/_getch()/_fgets() emulation from conio.c.
#pragma once

#include <cstdio>
#include <string>

class Console
{
public:
    static constexpr int KEY_ESCAPE       = 0x001B;
    static constexpr int KEY_CURSOR_UP    = 0x0148;
    static constexpr int KEY_CURSOR_LEFT  = 0x014B;
    static constexpr int KEY_CURSOR_RIGHT = 0x014D;
    static constexpr int KEY_CURSOR_DOWN  = 0x0150;

    static constexpr unsigned MAX_STRING = 120;   // line buffer size, as in tester.c

    static constexpr int EXIT_STDIN_CLOSED = 2;   // process exit code when stdin hits EOF

    explicit Console(const std::string &log_filename = "tester.log",
                     bool echo_stdout = true);
    ~Console();

    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    // Output: every byte goes to the log file (opened lazily) and, unless
    // the Console was built with echo_stdout = false (the fctpin backend
    // inside a host process - fctrun, Python - must not write to the host's
    // stdout; its evidence log is the file, R7), to stdout as well.
    void print(const char *text);
    void printf(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void print_timestamp();
    void print_bin8(unsigned char data);

    // Keyboard (termios raw mode, lazily enabled like conio.c).
    // All of these exit the program (EXIT_STDIN_CLOSED) when stdin is at EOF.
    int  kbhit();
    int  getch();
    int  get_key();           // get_a_key(): 0x01dd / 0xE0dd for extended keys
    int  get_key_upper();     // get_a_key_convert_to_upper()

    // Line input from stdin (canonical mode), CR/LF stripped.
    // Reads at most MAX_STRING-1 characters, like fgets(buffer, 120, stdin).
    void get_line(std::string &line);

    const std::string &log_filename() const { return log_filename_; }

private:
    void open_log();
    void init_terminal();
    void restore_terminal();
    [[noreturn]] void stdin_closed();
    static void atexit_restore();

    std::string log_filename_;
    FILE       *log_ = nullptr;
    bool        echo_stdout_ = true;
    bool        terminal_initialized_ = false;
    char        buffer_[1024];

    static Console *instance_;      // for atexit() restore, exit() is called from many places
};
