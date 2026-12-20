// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "bcm2835_gpio.h"

#include "bcm2835.h"

#include <cstdio>
#include <cstdlib>

Bcm2835Gpio::Bcm2835Gpio()
{
    if (!bcm2835_init())
    {
        // Vince's dos_bcm2835() ignored the result and would then crash on the
        // first register access; a message is friendlier (see quirks.md).
        fprintf(stderr, "FATAL ERROR: bcm2835_init() failed (need /dev/gpiomem access, group gpio)\r\n");
        exit(1);
    }
    level_reg_ = bcm2835_gpio + BCM2835_GPLEV0 / 4;
}

Bcm2835Gpio::~Bcm2835Gpio()
{
    bcm2835_close();
}

void Bcm2835Gpio::set_function(unsigned pin, Function f)
{
    bcm2835_gpio_fsel(static_cast<uint8_t>(pin),
                      f == Function::Output ? BCM2835_GPIO_FSEL_OUTP : BCM2835_GPIO_FSEL_INPT);
}

void Bcm2835Gpio::set_pull(unsigned pin, Pull p)
{
    uint8_t pud = BCM2835_GPIO_PUD_OFF;
    if (p == Pull::Down) pud = BCM2835_GPIO_PUD_DOWN;
    if (p == Pull::Up)   pud = BCM2835_GPIO_PUD_UP;
    bcm2835_gpio_set_pud(static_cast<uint8_t>(pin), pud);
}

uint32_t Bcm2835Gpio::read_levels() const
{
    return *level_reg_;
}

void Bcm2835Gpio::write_mask(uint32_t value, uint32_t mask)
{
    bcm2835_gpio_write_mask(value, mask);
}
