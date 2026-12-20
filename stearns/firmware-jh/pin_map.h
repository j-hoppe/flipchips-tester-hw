// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// PinMap: static knowledge of the Stearns tester board - the 80 channels
// (driver bits: 72 edge fingers, 4 probes, 4 LEDs), their MCP23S17 chip/bit,
// and the fixed-function channels (ground, power, LEDs, probes).  Replaces
// mapping[], edge_pins[], the *_pin[] tables and set_default_*()/
// verify_power()/stage_pin()/verify_mapping() of tester.c.
// Vocabulary (organization/glossary.md): finger = module contact, location =
// slot + row + side (AA1), channel = tester driver bit 0..79; channels 0..71
// are the fingers in location order.
#pragma once

#include "mcp23s17.h"

class Console;

struct ChannelBit
{
    unsigned offset;    /* chip index 0..4 */
    unsigned mask;      /* one of 16 bits  */
};

class PinMap
{
public:
    static constexpr unsigned CHANNELS = 80;   /* driver bits: fingers + probes + LEDs */
    static constexpr unsigned FINGERS  = 72;   /* edge fingers: 2 slots x 2 sides x 18 rows */
    static constexpr const char *ROW_LETTERS = "ABCDEFHJKLMNPRSTUV";   /* DEC row letters, no G I O Q */

    enum : unsigned
    {
        CH_GROUND_AT1    = 15,
        CH_POWER_AA2     = 18,
        CH_GROUND_AC2    = 20,
        CH_GROUND_BT1    = 51,
        CH_POWER_BA2     = 54,     /* slot-B +5 V, sensed via R15 100k (pcb/errata.md E1, quirks Q31) */
        CH_GROUND_BC2    = 56,
        CH_PROBE_1       = 72,
        CH_PROBE_2       = 73,
        CH_PROBE_3       = 74,
        CH_PROBE_4       = 75,
        CH_LED_GREEN     = 76,
        CH_LED_RED       = 77,
        CH_LED_YELLOW    = 78,
        CH_LED_RED2      = 79,
    };

    static const ChannelBit &bit(unsigned channel);

    // Finger location -> channel index.  row = index into ROW_LETTERS,
    // side = 0/1 for "1"/"2", slot = 0/1 for A/B.
    static unsigned finger_index(unsigned slot, unsigned row, unsigned side)
    {
        return row + (side * 18) + (slot * 36);
    }

    static char channel_type_char(unsigned channel);    // ' ', 'G', 'P', 'T'

    static void default_directions(Regs80 &out);   /* all inputs + fixed outputs */
    static void default_outputs(Regs80 &out);      /* all outputs lo */
    static void default_pullups(Regs80 &out);      /* test input pullups */
    static void default_fixed_function(Regs80 &fixed_function); /* fixed-function channels, not available for test */
    static bool verify_power(const Regs80 &in);    /* ground channels lo, power channels hi */
    static void stage_channel(unsigned channel, bool flag, Regs80 &out);

    static void self_check(Console &con);           // verify_mapping(): exits on error
};
