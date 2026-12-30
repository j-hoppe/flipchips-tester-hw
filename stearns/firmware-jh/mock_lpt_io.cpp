// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "mock_lpt_io.h"

#include "spi_bus5.h"

#include <cstring>

/* ------------------------------------------------------------ chip model */
/* BANK=0 register map: xxxA at even, xxxB at odd addresses, auto-increment. */

void MockLptIo::Chip::power_on_reset()
{
    memset(regs, 0, sizeof(regs));
    regs[0x00] = 0xFF;      /* IODIRA */
    regs[0x01] = 0xFF;      /* IODIRB */
    cs_fall();
    miso = 0;
}

void MockLptIo::Chip::cs_fall()
{
    bits_in    = 0;
    shift_in   = 0;
    byte_count = 0;
    is_read    = false;
    addr       = 0;
    out_byte   = 0;
}

uint16_t MockLptIo::Chip::pins(const MockLptIo &io, unsigned chip) const
{
    uint16_t iodir = regs[0x00] | (regs[0x01] << 8);
    uint16_t gppu  = regs[0x0C] | (regs[0x0D] << 8);
    uint16_t olat  = regs[0x14] | (regs[0x15] << 8);
    uint16_t value = (olat & ~iodir) | (gppu & iodir);  /* inputs float to their pullup */
    value |= static_cast<uint16_t>(io.ext_high_[chip]);
    value &= static_cast<uint16_t>(~io.ext_low_[chip]);
    return value;
}

uint8_t MockLptIo::Chip::read_reg(uint8_t a, const MockLptIo &io, unsigned chip) const
{
    if (a == 0x12) return static_cast<uint8_t>(pins(io, chip));         /* GPIOA */
    if (a == 0x13) return static_cast<uint8_t>(pins(io, chip) >> 8);    /* GPIOB */
    return regs[a];
}

void MockLptIo::Chip::write_reg(uint8_t a, uint8_t v)
{
    if (a == 0x12) a = 0x14;    /* writing GPIO writes OLAT */
    if (a == 0x13) a = 0x15;
    regs[a] = v;
}

void MockLptIo::Chip::clock_rise(unsigned mosi, const MockLptIo &io, unsigned chip)
{
    shift_in = static_cast<uint8_t>((shift_in << 1) | (mosi & 1));
    bits_in++;
    miso = (out_byte >> (8 - bits_in)) & 1;
    if (bits_in < 8) return;

    bits_in = 0;
    uint8_t byte = shift_in;
    shift_in = 0;
    if (byte_count == 0)
    {
        is_read  = (byte & 0x01) != 0;      /* 0x4F read / 0x4E write */
        out_byte = 0;
    }
    else if (byte_count == 1)
    {
        addr     = byte % 22;
        out_byte = is_read ? read_reg(addr, io, chip) : 0;
    }
    else
    {
        if (!is_read) write_reg(addr, byte);
        addr     = static_cast<uint8_t>((addr + 1) % 22);
        out_byte = is_read ? read_reg(addr, io, chip) : 0;
    }
    byte_count++;
}

/* -------------------------------------------------------------- LPT side */

MockLptIo::MockLptIo(uint16_t base)
    : base_(base)
{
    for (Chip &c : chips_) c.power_on_reset();
}

void MockLptIo::watch_clock(unsigned chip, unsigned clock, unsigned marker)
{
    watched_chip_ = chip;
    clock_ = clock;
    marker_ = marker;
    previous_ = edges_ = 0;
}

bool MockLptIo::saw_pulse(bool marker)
{
    bool ok = edges_ == 1 && setup_ && !(previous_ & clock_)
              && ((rising_ & marker_) != 0) == marker
              && !((rising_ ^ previous_) & marker_);
    edges_ = 0;
    return ok;
}

void MockLptIo::outp(uint16_t port, uint8_t value)
{
    int i = port - base_;
    if (i == 2) { control_ = value; return; }
    if (i != 0) return;

    uint8_t old = data_;
    data_ = value;

    const uint8_t reset_n = 1u << SpiBus5::DATA_BIT_RESET_N;
    const uint8_t cs_n    = 1u << SpiBus5::DATA_BIT_CS_N;
    const uint8_t clk     = 1u << SpiBus5::DATA_BIT_CLK;

    if ((value & reset_n) == 0)
    {
        for (Chip &c : chips_) c.power_on_reset();
        return;
    }
    if ((old & cs_n) && !(value & cs_n))
    {
        for (Chip &c : chips_) c.cs_fall();
    }
    // At /CS release the model has decoded the whole transaction. All
    // four posts share port A. Count driven edges, not input pull-ups;
    // setting marker and clock in the same write is too late for setup.
    if (clock_ && !(old & cs_n) && (value & cs_n))
    {
        const Chip &c = chips_[watched_chip_];
        unsigned inputs = c.regs[0] | (c.regs[1] << 8);
        unsigned now = c.pins(*this, watched_chip_) & ~inputs;
        if ((now & clock_) && !(previous_ & clock_))
        {
            ++edges_;
            rising_ = now;
            setup_ = !(inputs & marker_) && !((now ^ previous_) & marker_);
        }
        previous_ = now;
    }
    if (!(value & cs_n) && !(old & clk) && (value & clk))
    {
        for (unsigned lane = 0; lane < Mcp23s17Bank::CHIPS; lane++)
        {
            unsigned mosi = (value >> (SpiBus5::DATA_BIT_SO_A + lane)) & 1;
            chips_[lane].clock_rise(mosi, *this, lane);
        }
    }
}

uint8_t MockLptIo::inp(uint16_t port)
{
    int i = port - base_;
    if (i == 0) return data_;
    if (i == 2) return control_;

    // Status byte as SpiBus5::si() expects it: S3..S6 = lanes A..D (1 = high),
    // S7 = lane E inverted.  SpiBus5::txrx() records a '1' when si() == 0,
    // so a MISO '1' must appear as si() == 0.
    uint8_t status = 0;
    const unsigned bits[4] = { SpiBus5::STATUS_BIT_SI_A, SpiBus5::STATUS_BIT_SI_B,
                               SpiBus5::STATUS_BIT_SI_C, SpiBus5::STATUS_BIT_SI_D };
    for (unsigned lane = 0; lane < 4; lane++)
    {
        if (chips_[lane].miso == 0) status |= 1u << bits[lane];
    }
    if (chips_[4].miso != 0) status |= 1u << SpiBus5::STATUS_BIT_SI_E;
    return status;
}
