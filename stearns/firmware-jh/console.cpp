// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "console.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

Console *Console::instance_ = nullptr;

namespace
{
    const int STDIN_FD = 0;
}

Console::Console(const std::string &log_filename, bool echo_stdout)
    : log_filename_(log_filename), echo_stdout_(echo_stdout)
{
    instance_ = this;
}

Console::~Console()
{
    restore_terminal();
    if (log_ != nullptr) fclose(log_);
    if (instance_ == this) instance_ = nullptr;
}

/* ---------------------------------------------------------------- output */

void Console::open_log()
{
    log_ = fopen(log_filename_.c_str(), "a+");  /* append to existing file (we will only write) */
    if (log_ == nullptr)
    {
        ::printf("FATAL ERROR: could not open 'log file': %s\r\n", log_filename_.c_str());
        exit(1);
    }
    /* line buffered: the evidence log (fctpin.h R7) must be complete up to
     * the last record even if the process is killed (a cocotb run's vvp
     * killed mid-run, 2026-11-15); every record ends in \r\n. */
    setvbuf(log_, nullptr, _IOLBF, 0);
}

void Console::print(const char *text)
{
    if (log_ == nullptr) open_log();
    if (echo_stdout_) ::printf("%s", text);
    fprintf(log_, "%s", text);
}

void Console::printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buffer_, sizeof(buffer_), fmt, ap);
    va_end(ap);
    print(buffer_);
}

void Console::print_timestamp()
{
    time_t now;
    char   time_buffer[26];

    time(&now);
    strcpy(time_buffer, ctime(&now));   /* ctime() returns pointer to static 26 character string */
    char *ptr = strchr(time_buffer, '\n');
    if (ptr != nullptr) *ptr = '\0';
    print(time_buffer);
}

void Console::print_bin8(unsigned char data)
{
    unsigned char mask = 0x80;
    do
    {
        printf("%1d", (data & mask) ? 1 : 0);
        mask >>= 1;
    } while (mask);
}

/* -------------------------------------------------------------- keyboard */
/* termios idiom after Morgan McGuire's Linux _kbhit() snippet (as used in
   Vince's conio.c): disable ICANON, poll with ioctl(FIONREAD). */

void Console::init_terminal()
{
    if (terminal_initialized_) return;
    struct termios term;
    tcgetattr(STDIN_FD, &term);         // turn off line buffering (echo stays on, as conio.c)
    term.c_lflag &= ~ICANON;
    tcsetattr(STDIN_FD, TCSANOW, &term);
    setbuf(stdin, nullptr);
    atexit(atexit_restore);
    terminal_initialized_ = true;
}

void Console::restore_terminal()
{
    if (!terminal_initialized_) return;
    struct termios term;
    tcgetattr(STDIN_FD, &term);
    term.c_lflag |= ICANON;
    term.c_lflag |= ECHO;
    tcsetattr(STDIN_FD, TCSANOW, &term);
    terminal_initialized_ = false;
}

void Console::atexit_restore()
{
    if (instance_ != nullptr) instance_->restore_terminal();
}

int Console::kbhit()
{
    init_terminal();
    int bytes_waiting = 0;
    ioctl(STDIN_FD, FIONREAD, &bytes_waiting);
    return bytes_waiting;
}

int Console::getch()
{
    init_terminal();
    struct termios term;
    tcgetattr(STDIN_FD, &term);
    term.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FD, TCSANOW, &term);
    int ch = getchar();
    tcgetattr(STDIN_FD, &term);
    term.c_lflag |= ECHO;
    tcsetattr(STDIN_FD, TCSANOW, &term);
    if (ch == EOF) stdin_closed();
    return ch;
}

int Console::get_key()
{
    int key = getch();
    if ((key == 0) || (key == 0xE0))
    {
        key = (key << 8) | 0x0100 | getch();    /* key is 0x01dd or 0xE0dd */
    }
    return key;
}

// Every menu loops until it gets a key it knows; with stdin at EOF that
// loop never ends (quirks.md Q32: tester.c filled the log with
// "key is 0xFFFF").  No operator can be left on a closed stdin, so leave.
void Console::stdin_closed()
{
    print("\r\nstdin closed, exiting\r\n");
    exit(EXIT_STDIN_CLOSED);
}

int Console::get_key_upper()
{
    int key = get_key();
    if ((key >= 'a') && (key <= 'z')) key += 'A' - 'a';
    return key;
}

void Console::get_line(std::string &line)
{
    char buffer[MAX_STRING];

    init_terminal();
    struct termios term;
    tcgetattr(STDIN_FD, &term);
    term.c_lflag |= ICANON;
    tcsetattr(STDIN_FD, TCSANOW, &term);
    char *result = fgets(buffer, sizeof(buffer), stdin);
    tcgetattr(STDIN_FD, &term);
    term.c_lflag &= ~ICANON;
    tcsetattr(STDIN_FD, TCSANOW, &term);

    if (result == nullptr)
    {
        line.clear();
        stdin_closed();
    }
    char *ptr = strchr(buffer, '\n');
    if (ptr != nullptr) *ptr = '\0';
    ptr = strchr(buffer, '\r');
    if (ptr != nullptr) *ptr = '\0';
    line = buffer;
}
