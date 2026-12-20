// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "spi_bus5.h"

#include "lpt_port.h"

SpiBus5::SpiBus5(LptPort &lpt)
    : lpt_(lpt)
{
}

/* ------------------------------------------------------------ pin helpers */

void SpiBus5::so(unsigned lane, bool hi)
{
    if (hi) lpt_.set_data_bit(DATA_BIT_SO_A + lane);
    else    lpt_.clr_data_bit(DATA_BIT_SO_A + lane);
}

void SpiBus5::clk(bool hi)
{
    if (hi) lpt_.set_data_bit(DATA_BIT_CLK);
    else    lpt_.clr_data_bit(DATA_BIT_CLK);
}

void SpiBus5::cs_n(bool hi)
{
    if (hi) lpt_.set_data_bit(DATA_BIT_CS_N);
    else    lpt_.clr_data_bit(DATA_BIT_CS_N);
}

void SpiBus5::reset_n(bool hi)
{
    if (hi) lpt_.set_data_bit(DATA_BIT_RESET_N);
    else    lpt_.clr_data_bit(DATA_BIT_RESET_N);
}

unsigned SpiBus5::si(unsigned lane) const
{
    const uint8_t status = lpt_.status_last_read();
    switch (lane)
    {
    case 0:  return (status & (1u << STATUS_BIT_SI_A)) ? 1 : 0;
    case 1:  return (status & (1u << STATUS_BIT_SI_B)) ? 1 : 0;
    case 2:  return (status & (1u << STATUS_BIT_SI_C)) ? 1 : 0;
    case 3:  return (status & (1u << STATUS_BIT_SI_D)) ? 1 : 0;
    default: return (status & (1u << STATUS_BIT_SI_E)) ? 0 : 1;   /* S7- is inverted */
    }
}

/* -------------------------------------------------------------- protocol */

void SpiBus5::output()     { lpt_.output_data(); }
void SpiBus5::input()      { lpt_.input_status(); }

void SpiBus5::init()
{
    lpt_.init();
    idle();
}

// Join a bus whose expanders must KEEP their state (fctpin aux-only open,
// fctpin.h R11: the latched verdict lamps).  init() is not usable for that:
// LptPort::init() reads the data register back and re-outputs it, but
// GpioLptIo::inp() returns the data byte INVERTED (Vince's dos.c LS06
// compensation applies to the data port too), so every output flips for a
// moment - a /RESET low pulse that clears the chips (measured 2026-11-15:
// an aux-only open after a clean close found IODIR = power-on defaults).
// Here the idle pattern goes into fresh shadows and out ONCE; with the bus
// left idle by the previous process /RESET, /CS and CLK go 1 -> 1 and only
// the SO lanes may change, which no chip sees while /CS is high.
void SpiBus5::attach()
{
    idle();
}

void SpiBus5::idle()
{
    lpt_.set_control_bit(0);    /* SPI_SPARE_PIN_1_LO   spare lo  (pin  1 C0-) */
    reset_n(true);              /* reset-n hi           */
    cs_n(true);                 /* remove chip select   */
    clk(true);                  /* clock hi             */
    for (unsigned lane = 0; lane < LANES; lane++) so(lane, false);  /* data out lo */
    /* SI pins 10..13, 15 are inputs: nothing to stage */
    lpt_.set_control_bit(1);    /* SPI_SPARE_PIN_14_LO  spare lo  (pin 14 C1-) */
    lpt_.clr_control_bit(2);    /* SPI_SPARE_PIN_16_LO  spare lo  (pin 16 C2+) */
    lpt_.set_control_bit(3);    /* SPI_SPARE_PIN_17_LO  spare lo  (pin 17 C3-) */
    output();
}

void SpiBus5::open()
{
    cs_n(false);                /* apply chip select    */
    output();
}

void SpiBus5::close()
{
    cs_n(true);                 /* remove chip select   */
    output();
}

void SpiBus5::reset(bool active)
{
    reset_n(!active);
}

void SpiBus5::txrx(const uint8_t out[LANES], uint8_t in[LANES])
{
    for (unsigned i = 0; i < LANES; i++) in[i] = 0;     /* zero input array */
    uint8_t mask = 0x80;                                /* MSB first */
    do
    {
        for (unsigned lane = 0; lane < LANES; lane++) so(lane, (out[lane] & mask) != 0);
        clk(false);
        output();

        clk(true);                                      /* rising edge */
        output();
        input();

        for (unsigned lane = 0; lane < LANES; lane++)
        {
            if (si(lane) == 0) in[lane] |= mask;
        }
        mask >>= 1;
    } while (mask);
}
