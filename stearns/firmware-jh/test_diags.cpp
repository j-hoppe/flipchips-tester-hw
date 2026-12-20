// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, fusion selection).
// License: see LICENSE in the flipchiptester repo root. Created 2026-12-07; change history: git.
// Scripted-console regression for the real diagnostics over MockLptIo.
// Linked instead of console.cpp so each keyboard poll can inspect the pads
// and apply the next ground touch, without threads or physical GPIO access.
#include "console.h"
#include "menus.h"
#include "mock_lpt_io.h"
#include "pin_map.h"
#include "spi_bus5.h"
#include "tester_hw.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace
{
    std::string output;
    std::string keys;
    unsigned key_index;
    unsigned polls;
    bool stopped;
    std::function<bool()> on_poll;

    void require(bool condition, const char *message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "FAIL: %s (poll %u)\n", message, polls);
            std::exit(1);
        }
    }

    bool level(const Regs80 &regs, unsigned channel)
    {
        const auto &bit = PinMap::bit(channel);
        return (regs[bit.offset] & bit.mask) != 0;
    }

    struct Board
    {
        Console con;
        MockLptIo io;
        LptPort lpt{io, con};
        SpiBus5 spi{lpt};
        Mcp23s17Bank regs{spi, con};
        TesterHw hw{regs, con};

        Board()
        {
            for (unsigned ch : { PinMap::CH_POWER_AA2, PinMap::CH_POWER_BA2 })
            {
                const auto &bit = PinMap::bit(ch);
                io.force_high(bit.offset, bit.mask);
            }
            regs.reset();
        }

        void ground(unsigned ch)
        {
            const auto &bit = PinMap::bit(ch);
            io.force_low(bit.offset, bit.mask);
        }

        void run(char diagnostic, const std::function<bool()> &poll)
        {
            output.clear();
            keys = std::string(1, diagnostic) + "x9";
            key_index = polls = 0;
            stopped = false;
            on_poll = poll;
            DiagsMenu(hw, con).run();
            on_poll = {};
            require(key_index == keys.size(), "diagnostic returns to its menu");
        }
    };

    void check_header()
    {
        require(output.find(
            "<----------------SLOT A-------------> <----------------SLOT B-------------> <PROBE>\r\n")
            != std::string::npos, "slot/probe heading");
        const std::string labels =
            "AAAAAAAAAAAAAAAAAA AAAAAAAAAAAAAAAAAA BBBBBBBBBBBBBBBBBB BBBBBBBBBBBBBBBBBB  PPPP\r\n"
            "ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV ABCDEFHJKLMNPRSTUV  1234\r\n"
            "111111111111111111 222222222222222222 111111111111111111 222222222222222222  ::::\r\n";
        require(output.find(labels) != std::string::npos, "vertical labels and spacing");
        std::string types(75, ' ');
        for (unsigned column : { 15u, 21u, 53u, 59u }) types[column] = 'G';
        for (unsigned column : { 19u, 57u }) types[column] = 'P';
        require(output.find("\r\n" + types + "\r\n" + labels) != std::string::npos,
                "ground/power markers unchanged and probes unmarked");
        Regs80 fixed;
        PinMap::default_fixed_function(fixed);
        for (unsigned ch = PinMap::CH_PROBE_1; ch <= PinMap::CH_PROBE_4; ch++)
            require(level(fixed, ch), "global probe classification unchanged");
    }

    std::vector<std::string> data_rows()
    {
        std::vector<std::string> rows;
        for (std::size_t start = 0, end; (end = output.find("\r\n", start)) != std::string::npos;
             start = end + 2)
        {
            auto row = output.substr(start, end - start);
            if (row.size() == 81 && row.find_first_not_of("HL. ") == std::string::npos)
                rows.push_back(row);
        }
        return rows;
    }

    void check_restored(Board &board)
    {
        Regs80 dir, expected, pullups, latch;
        board.regs.read(Mcp23s17Bank::REG_IODIR, dir);
        PinMap::default_directions(expected);
        require(dir == expected, "default directions restored");
        board.regs.read(Mcp23s17Bank::REG_GPPU, pullups);
        board.regs.read(Mcp23s17Bank::REG_OLAT, latch);
        for (unsigned ch = PinMap::CH_PROBE_1; ch <= PinMap::CH_PROBE_4; ch++)
        {
            require(level(pullups, ch), "probe pull-up restored");
            require(!level(latch, ch), "probe latch parked low");
        }
    }

    void input_test(unsigned probe)
    {
        Board board;
        board.run('1', [&]()
        {
            Regs80 dir, latch, pads;
            board.regs.read(Mcp23s17Bank::REG_IODIR, dir);
            board.regs.read(Mcp23s17Bank::REG_OLAT, latch);
            board.regs.read(Mcp23s17Bank::REG_GPIO, pads);
            for (unsigned ch = 0; ch <= PinMap::CH_PROBE_4; ch++)
                require(level(dir, ch), "input test never drives fingers or probes");
            require(level(latch, PinMap::CH_LED_RED2) == (polls == 1),
                    "RED2 counts probes and fingers together");
            require(level(pads, probe) == (polls == 0), "ground touch reaches probe pad");
            if (polls == 0) board.ground(probe);
            if (polls == 1) board.ground(0);   // a second low must extinguish RED2
            return ++polls == 3;
        });
        check_header();
        const auto rows = data_rows();
        require(rows.size() == 3, "three aligned input snapshots");
        require(rows[0].substr(77) == "HHHH", "all probes initially pulled high");
        require(rows[1][77 + probe - PinMap::CH_PROBE_1] == 'L', "probe L column");
        require(rows[2].substr(77) == "....", "unchanged probe columns");
        check_restored(board);
    }

    void output_test(bool faults)
    {
        Board board;
        Regs80 fixed;
        PinMap::default_fixed_function(fixed);
        std::vector<unsigned> walk;
        for (unsigned ch = 0; ch <= PinMap::CH_PROBE_4; ch++)
            if (ch >= PinMap::CH_PROBE_1 || !level(fixed, ch)) walk.push_back(ch);
        if (faults)
            for (unsigned ch = PinMap::CH_PROBE_1; ch <= PinMap::CH_PROBE_4; ch++)
                board.ground(ch);
        bool previous_ok = false;
        board.run('2', [&]()
        {
            Regs80 dir, latch;
            board.regs.read(Mcp23s17Bank::REG_IODIR, dir);
            board.regs.read(Mcp23s17Bank::REG_OLAT, latch);
            unsigned active = walk[polls % walk.size()];
            for (unsigned ch = 0; ch <= PinMap::CH_PROBE_4; ch++)
            {
                bool test_point = ch >= PinMap::CH_PROBE_1 || !level(fixed, ch);
                require(level(dir, ch) == !test_point, "only test points become outputs");
                if (test_point)
                    require(level(latch, ch) == (ch == active), "70-position walking one");
            }
            require(level(latch, PinMap::CH_LED_RED) == previous_ok,
                    "pass LED follows previous pad verdict");
            previous_ok = !(faults && active >= PinMap::CH_PROBE_1);
            return ++polls == walk.size() + 1;   // include wrap and final probe's verdict
        });
        check_header();
        const auto rows = data_rows();
        require(rows.size() == 71, "71 aligned output snapshots including wrap");
        if (!faults)
        {
            require(output.find("0 steps with pattern mismatch\r\n") != std::string::npos,
                    "clean sweep passes");
            for (unsigned i = 0; i < 4; i++)
                require(rows[66 + i][77 + i] == 'H', "probe walking high is displayed");
            require(rows[70][80] == 'L', "P4 falls on wrap");
        }
        else
        {
            require(output.find("4 steps with pattern mismatch\r\n") != std::string::npos,
                    "each grounded probe causes one failing step");
            for (unsigned i = 0; i < 4; i++)
            {
                std::string marker(81, ' ');
                marker[77 + i] = 'E';
                require(output.find(marker + " <- pattern mismatch\r\n") != std::string::npos,
                        "E marker aligned with failed probe");
            }
        }
        check_restored(board);
    }
}

// Console test double: capture real rendering, replace only terminal I/O.
Console::Console(const std::string &, bool) {}
Console::~Console() = default;
void Console::print(const char *text) { output += text; }
void Console::printf(const char *format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    print(buffer);
}
int Console::kbhit()
{
    if (!stopped) stopped = on_poll();
    return stopped;
}
int Console::get_key()
{
    require(key_index < keys.size(), "unexpected key read");
    return keys[key_index++];
}
int Console::get_key_upper() { return get_key(); }
int Console::getch() { return get_key(); }
void Console::print_bin8(unsigned char value)
{
    for (int bit = 7; bit >= 0; bit--) print((value & (1u << bit)) ? "1" : "0");
}
void Console::print_timestamp() {}
void Console::get_line(std::string &) { require(false, "unexpected line input"); }

int main()
{
    for (unsigned ch = PinMap::CH_PROBE_1; ch <= PinMap::CH_PROBE_4; ch++) input_test(ch);
    output_test(false);
    output_test(true);
    std::puts("PASS: probe input counting, 70-step output walk, faults, layout and restoration");
}
