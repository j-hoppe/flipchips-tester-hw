// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// TesterHw: facade over the MCP23S17 bank + PinMap - what the test runner
// and menus talk to.  Replaces tester_init_and_uut_power_verify() of tester.c.
#pragma once

#include "mcp23s17.h"

class Console;

class TesterHw
{
public:
    TesterHw(Mcp23s17Bank &regs, Console &con);

    // reg_init_and_verify() + default directions/pullups + power check.
    // Returns 0 if no error (prints the diagnostics itself).
    unsigned init_and_verify_power();

    void set_directions(const Regs80 &dir)   { regs_.write(Mcp23s17Bank::REG_IODIR, dir); }
    void set_pullups(const Regs80 &pu)       { regs_.write(Mcp23s17Bank::REG_GPPU,  pu);  }
    void drive(const Regs80 &out)            { regs_.write(Mcp23s17Bank::REG_OLAT,  out); }
    void sample(Regs80 &in)                  { regs_.read (Mcp23s17Bank::REG_GPIO,  in);  }

    Mcp23s17Bank &regs() { return regs_; }

private:
    Mcp23s17Bank &regs_;
    Console      &con_;
};
