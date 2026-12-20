// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// Bcm2835Gpio: thin RAII wrapper around Mike McCauley's bcm2835 C library.
// This is the only module that includes bcm2835.h.
#pragma once

#include <cstdint>

class Bcm2835Gpio
{
public:
    enum class Function { Input, Output };
    enum class Pull { Off, Down, Up };

    Bcm2835Gpio();              // bcm2835_init(); exits with a message on failure
    ~Bcm2835Gpio();             // bcm2835_close()

    Bcm2835Gpio(const Bcm2835Gpio &) = delete;
    Bcm2835Gpio &operator=(const Bcm2835Gpio &) = delete;

    void     set_function(unsigned pin, Function f);
    void     set_pull(unsigned pin, Pull p);
    uint32_t read_levels() const;                       // GPLEV0: GPIO 0..31
    void     write_mask(uint32_t value, uint32_t mask); // set/clear the masked bits

private:
    volatile uint32_t *level_reg_ = nullptr;
};
