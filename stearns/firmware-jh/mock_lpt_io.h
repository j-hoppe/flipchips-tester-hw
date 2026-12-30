// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// MockLptIo: software stand-in for the GPIO LPT port, with a behavioural model
// of the five MCP23S17 chips behind it.  Lets the program run without tester
// hardware (--mock): register init/verify passes, ground pins read low, power
// pins read high, other inputs read their pullup, outputs read back their latch.
#pragma once

#include "lpt_port.h"
#include "mcp23s17.h"

#include <cstdint>

class MockLptIo : public ILptIo
{
public:
    explicit MockLptIo(uint16_t base = LptPort::DEFAULT_BASE);

    uint8_t inp(uint16_t port) override;
    void    outp(uint16_t port, uint8_t value) override;

    // External world as seen by the chips: bits forced high / low regardless
    // of pullups (e.g. UUT power pin high, ground fingers low).
    void force_high(unsigned chip, unsigned mask) { ext_high_[chip] |= mask; }
    void force_low(unsigned chip, unsigned mask)  { ext_low_[chip]  |= mask; }

    // Observe two outputs on one expander, independently of the driver's
    // latch shadow. A zero clock mask disconnects the observer.
    void watch_clock(unsigned chip, unsigned clock, unsigned marker);
    bool saw_pulse(bool marker);

private:
    struct Chip
    {
        uint8_t  regs[22];
        unsigned bits_in;       // bits clocked in the current byte
        uint8_t  shift_in;
        unsigned byte_count;    // 0 = opcode, 1 = address, 2.. = data
        bool     is_read;
        uint8_t  addr;
        uint8_t  out_byte;
        unsigned miso;          // bit presented after the last rising edge

        void power_on_reset();
        void cs_fall();
        void clock_rise(unsigned mosi, const MockLptIo &io, unsigned chip);
        uint16_t pins(const MockLptIo &io, unsigned chip) const;
        uint8_t  read_reg(uint8_t a, const MockLptIo &io, unsigned chip) const;
        void     write_reg(uint8_t a, uint8_t v);
    };

    uint16_t base_;
    uint8_t  data_      = 0xFF;
    uint8_t  control_   = 0;
    Chip     chips_[Mcp23s17Bank::CHIPS];
    unsigned ext_high_[Mcp23s17Bank::CHIPS] = { 0, 0, 0, 0, 0 };
    unsigned ext_low_[Mcp23s17Bank::CHIPS]  = { 0, 0, 0, 0, 0 };
    unsigned watched_chip_ = 0, clock_ = 0, marker_ = 0;
    unsigned previous_ = 0, rising_ = 0, edges_ = 0;
    bool setup_ = false;
};
