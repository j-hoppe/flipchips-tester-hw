// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "lpt_port.h"

#include "bcm2835_gpio.h"
#include "console.h"

#include <cstdlib>

/* ------------------------------------------------------------- GpioLptIo */

namespace
{
    // This is overkill for just one status bit! (Control bits are unused after
    // initialization.)  Tricky inverted inversion here compensates for the
    // removed LS06 inverter chip.
    const uint8_t lp_invert[3] = { 0x0, 0x80, 0xB };
}

GpioLptIo::GpioLptIo(Bcm2835Gpio &gpio, uint16_t base)
    : gpio_(gpio), base_(base)
{
    // Set I/O direction for each GPIO we intend to access.  Also, disable
    // pull-ups for output pins, but enable them for input pins.
    for (unsigned i = GPIO_DATA_FIRST; i < GPIO_DATA_FIRST + 8; i++)
    {
        gpio_.set_function(i, Bcm2835Gpio::Function::Output);
        gpio_.set_pull(i, Bcm2835Gpio::Pull::Off);
    }
    for (unsigned i = GPIO_STATUS_FIRST; i < GPIO_STATUS_FIRST + 8; i++)
    {
        gpio_.set_function(i, Bcm2835Gpio::Function::Input);
        gpio_.set_pull(i, Bcm2835Gpio::Pull::Up);
    }
}

uint8_t GpioLptIo::inp(uint16_t port)
{
    int      i   = port - base_;
    uint32_t val = gpio_.read_levels();
    val >>= 8 * (i + 1);            // data = GPIO 8..15, status = 16..23, control = 24..31
    val ^= ~static_cast<uint32_t>(lp_invert[i]);
    return static_cast<uint8_t>(val & 0xFF);
}

void GpioLptIo::outp(uint16_t port, uint8_t value)
{
    int i = port - base_;
    if (i) return;                  // Ignore writes to everything except the data port.
    unsigned shift = 8 * (i + 1);
    uint32_t v     = static_cast<uint32_t>(value) << shift;
    uint32_t mask  = 0xFFu << shift;
    gpio_.write_mask(v, mask);      // Set and clear the bits of the relevant byte.
    gpio_.write_mask(v, mask);      // Slow down just a hair.
}

/* --------------------------------------------------------------- LptPort */

LptPort::LptPort(ILptIo &io, Console &con, uint16_t base)
    : io_(io), con_(con), base_(base)
{
}

void LptPort::input_data()     { data_last_read_    = io_.inp(base_ + 0); }
void LptPort::input_status()   { status_last_read_  = io_.inp(base_ + 1); }
void LptPort::input_control()  { control_last_read_ = io_.inp(base_ + 2); }

void LptPort::output_data()
{
    last_data_out_ = new_data_;
    io_.outp(base_ + 0, last_data_out_);
}

void LptPort::output_control()
{
    last_control_out_ = new_control_;
    io_.outp(base_ + 2, last_control_out_);
}

void LptPort::init()
{
    input_data();
    input_control();
    input_status();

    new_data_    = data_last_read_;
    new_control_ = control_last_read_;

    output_data();
    output_control();
}

void LptPort::check_bit(unsigned bit)
{
    if (bit > 7)
    {
        con_.print("ERROR: broken software\r\n");
        exit(1);
    }
}

void LptPort::set_data_bit(unsigned bit)       { check_bit(bit); new_data_    |=  (1u << bit); }
void LptPort::clr_data_bit(unsigned bit)       { check_bit(bit); new_data_    &= ~(1u << bit); }
void LptPort::set_control_bit(unsigned bit)    { check_bit(bit); new_control_ |=  (1u << bit); }
void LptPort::clr_control_bit(unsigned bit)    { check_bit(bit); new_control_ &= ~(1u << bit); }
void LptPort::toggle_data_bit(unsigned bit)    { check_bit(bit); new_data_    ^=  (1u << bit); }
void LptPort::toggle_control_bit(unsigned bit) { check_bit(bit); new_control_ ^=  (1u << bit); }
