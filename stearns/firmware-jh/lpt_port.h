// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// LPT (printer port) layer.
//
//  ILptIo   - raw byte access to the three LPT registers (data/status/control).
//  GpioLptIo- Vince's dos.c: LPT emulated on RPi GPIO 8..15 (out) / 16..23 (in),
//             including the inversion that compensates the removed LS06 (IC6).
//  LptPort  - the lpt_* shadow registers and bit staging from tester.c.
#pragma once

#include <cstdint>

class Console;
class Bcm2835Gpio;

class ILptIo
{
public:
    virtual ~ILptIo() = default;
    virtual uint8_t inp(uint16_t port) = 0;
    virtual void    outp(uint16_t port, uint8_t value) = 0;
};

class GpioLptIo : public ILptIo
{
public:
    static constexpr unsigned GPIO_DATA_FIRST   = 8;    // GPIO 8..15  = D0..D7 (outputs)
    static constexpr unsigned GPIO_STATUS_FIRST = 16;   // GPIO 16..23 = S0..S7 (inputs, pullup)

    GpioLptIo(Bcm2835Gpio &gpio, uint16_t base);

    uint8_t inp(uint16_t port) override;
    void    outp(uint16_t port, uint8_t value) override;

private:
    Bcm2835Gpio &gpio_;
    uint16_t     base_;
};

class LptPort
{
public:
    static constexpr uint16_t DEFAULT_BASE = 0x378;     /* LPT1 on Dell D610 */

    LptPort(ILptIo &io, Console &con, uint16_t base = DEFAULT_BASE);

    void input_data();
    void input_status();
    void input_control();
    void output_data();
    void output_control();
    void init();                        // lpt_init(): read back, then re-output

    /* routines that stage next output or use last input */
    void set_data_bit(unsigned bit);
    void clr_data_bit(unsigned bit);
    void set_control_bit(unsigned bit);
    void clr_control_bit(unsigned bit);
    void toggle_data_bit(unsigned bit);
    void toggle_control_bit(unsigned bit);

    uint8_t last_data_out() const     { return last_data_out_; }
    uint8_t last_control_out() const  { return last_control_out_; }
    uint8_t status_last_read() const  { return status_last_read_; }
    uint8_t data_last_read() const    { return data_last_read_; }
    uint8_t control_last_read() const { return control_last_read_; }

private:
    void check_bit(unsigned bit);

    ILptIo  &io_;
    Console &con_;
    uint16_t base_;

    uint8_t last_data_out_     = 0;
    uint8_t last_control_out_  = 0;
    uint8_t new_data_          = 0;
    uint8_t new_control_       = 0;
    uint8_t status_last_read_  = 0;
    uint8_t data_last_read_    = 0;
    uint8_t control_last_read_ = 0;
};
