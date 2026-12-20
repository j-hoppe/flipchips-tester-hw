// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// SpiBus5: five-lane bit-banged SPI over the LPT port, one MOSI/MISO lane per
// MCP23S17 chip (A..E), shared /RESET, /CS and CLK.  Replaces the spi_*()
// functions and SPI_*_PIN_* macros of tester.c.
#pragma once

#include <cstdint>

class LptPort;

class SpiBus5
{
public:
    static constexpr unsigned LANES = 5;

    /* LPT data register bits (DB25 pins 2..9) */
    static constexpr unsigned DATA_BIT_RESET_N = 0;   /* pin 2 D0+ */
    static constexpr unsigned DATA_BIT_CS_N    = 1;   /* pin 3 D1+ */
    static constexpr unsigned DATA_BIT_CLK     = 2;   /* pin 4 D2+ */
    static constexpr unsigned DATA_BIT_SO_A    = 3;   /* pins 5..9 D3+..D7+ = lanes A..E */

    /* LPT status register bits (DB25 pins 15,13,12,10,11) */
    static constexpr unsigned STATUS_BIT_SI_A  = 3;   /* pin 15 S3+ -Error    */
    static constexpr unsigned STATUS_BIT_SI_B  = 4;   /* pin 13 S4+ +SelectIn */
    static constexpr unsigned STATUS_BIT_SI_C  = 5;   /* pin 12 S5+ +PaperEnd */
    static constexpr unsigned STATUS_BIT_SI_D  = 6;   /* pin 10 S6+ -Ack      */
    static constexpr unsigned STATUS_BIT_SI_E  = 7;   /* pin 11 S7- +Busy  (inverted) */

    explicit SpiBus5(LptPort &lpt);

    void init();        // spi_init(): lpt init + idle levels on all pins
    void attach();      // idle levels only, no read-back/re-output: /RESET never dips (fctpin R11)
    void open();        // assert /CS
    void close();       // release /CS
    void output();      // spi_output(): push staged data byte (also used as a delay)
    void input();       // spi_input():  latch status byte
    void reset(bool active);    // drive /RESET (active = low)

    // Exchange one byte on all five lanes, MSB first.
    void txrx(const uint8_t out[LANES], uint8_t in[LANES]);

    LptPort &lpt() { return lpt_; }

private:
    void idle();        // stage + output the idle pattern (shared by init/attach)
    void so(unsigned lane, bool hi);
    void clk(bool hi);
    void cs_n(bool hi);
    void reset_n(bool hi);
    unsigned si(unsigned lane) const;   // 1/0 as seen on the pin, from last status read

    LptPort &lpt_;
};
