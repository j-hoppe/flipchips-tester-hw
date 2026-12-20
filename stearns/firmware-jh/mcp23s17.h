// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// Mcp23s17Bank: five ganged MCP23S17 16-bit port expanders (chips A..E),
// seen as one 80-bit register file.  Replaces reg_*() of tester.c.
#pragma once

#include <array>
#include <cstdint>

class SpiBus5;
class Console;

// One 16-bit value per chip; kept as unsigned int like tester.c so that
// expressions such as ~x behave (and print) identically.
using Regs80 = std::array<unsigned int, 5>;

class Mcp23s17Bank
{
public:
    static constexpr unsigned CHIPS = 5;

    enum Reg : uint8_t
    {
        REG_IODIR   = 0x00,     /* I/O direction (1=in) */
        REG_IOPOL   = 0x02,     /* I/O polarity         */
        REG_GPINTEN = 0x04,     /* interrupt enables    */
        REG_DEFVAL  = 0x06,     /* default values       */
        REG_INTCON  = 0x08,     /* interrupt config     */
        REG_IOCON   = 0x0A,     /* I/O config           */
        REG_GPPU    = 0x0C,     /* pullup enables       */
        REG_INTF    = 0x0E,     /* interrupt flag       */
        REG_INTCAP  = 0x10,     /* interrupt capture    */
        REG_GPIO    = 0x12,     /* input/output         */
        REG_OLAT    = 0x14,     /* output latches       */
    };

    Mcp23s17Bank(SpiBus5 &spi, Console &con);

    void     reset();                   // reg_init(): SPI init + hardware reset pulse
    unsigned reset_and_verify();        // reg_init_and_verify(): 0 if okay
    void     read(uint8_t reg, Regs80 &value);
    void     write(uint8_t reg, const Regs80 &value);

    static const char *reg_name(uint8_t reg);   // 7 characters, padded

    SpiBus5 &spi() { return spi_; }

private:
    SpiBus5 &spi_;
    Console &con_;
};
