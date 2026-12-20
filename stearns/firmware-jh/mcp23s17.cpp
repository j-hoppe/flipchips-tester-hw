// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "mcp23s17.h"

#include "console.h"
#include "spi_bus5.h"

Mcp23s17Bank::Mcp23s17Bank(SpiBus5 &spi, Console &con)
    : spi_(spi), con_(con)
{
}

const char *Mcp23s17Bank::reg_name(uint8_t reg)
{
    switch (reg & 0xFE)
    {
    case REG_IODIR:     return "IODIR  ";
    case REG_IOPOL:     return "IOPOL  ";
    case REG_GPINTEN:   return "GPINTEN";
    case REG_DEFVAL:    return "DEFVAL ";
    case REG_INTCON:    return "INTCON ";
    case REG_IOCON:     return "IOCON  ";
    case REG_GPPU:      return "GPPU   ";
    case REG_INTF:      return "INTF   ";
    case REG_INTCAP:    return "INTCAP ";
    case REG_GPIO:      return "GPIO   ";
    case REG_OLAT:      return "OLAT   ";
    default:            return "???????";
    }
}

void Mcp23s17Bank::reset()
{
    spi_.init();                /* initialize SPI signals */

    constexpr unsigned long RESET_LOOPS = 20000UL;  /* about 100ms on D610,WinXp,allowio */
    for (unsigned long i = 0; i < RESET_LOOPS; i++)
    {
        spi_.reset(true);       /* reset active   */
        spi_.output();
        spi_.input();
    }
    for (unsigned long i = 0; i < RESET_LOOPS; i++)
    {
        spi_.reset(false);      /* reset inactive */
        spi_.output();
        spi_.input();
    }
}

void Mcp23s17Bank::read(uint8_t reg, Regs80 &value)
{
    uint8_t rx[CHIPS];
    uint8_t tx[CHIPS];

    spi_.open();
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = 0x4F;      /* b0 = 1 read  */
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = reg;
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = 0x5A;
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) value[i] = rx[i];
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) value[i] |= static_cast<unsigned>(rx[i]) << 8;
    spi_.close();
}

void Mcp23s17Bank::write(uint8_t reg, const Regs80 &value)
{
    uint8_t rx[CHIPS];
    uint8_t tx[CHIPS];

    spi_.open();
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = 0x4E;      /* b0 = 0 write */
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = reg;
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = static_cast<uint8_t>(value[i]);
    spi_.txrx(tx, rx);
    for (unsigned i = 0; i < CHIPS; i++) tx[i] = static_cast<uint8_t>(value[i] >> 8);
    spi_.txrx(tx, rx);
    spi_.close();
}

unsigned Mcp23s17Bank::reset_and_verify()
{
    Regs80         data_in;
    unsigned short uTemp;

    reset();

    for (unsigned i = 0; i < CHIPS; i++) data_in[i] = 0;
    read(REG_IODIR, data_in);
    uTemp = 0xFFFF;
    for (unsigned i = 0; i < CHIPS; i++) uTemp &= data_in[i];   /* s/b FFFFs */
    read(REG_OLAT, data_in);
    uTemp = static_cast<unsigned short>(~uTemp);                /* s/b 0000  */
    for (unsigned i = 0; i < CHIPS; i++) uTemp |= data_in[i];   /* s/b 0000s */
    if (uTemp == 0x0000)
    {
        return 0;           /* no error */
    }
    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("***************************************************************************\r\n");
    con_.print("*  did not verify registers after initialize (chip reset).                *\r\n");
    con_.print("*  check that the tester is cabled to LPT port and that the power is on.  *\r\n");
    con_.print("***************************************************************************\r\n");
    con_.print("\r\n");
    con_.print("\r\n");
    return 1;               /* error */
}
