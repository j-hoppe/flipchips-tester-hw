// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "pin_map.h"

#include "console.h"

#include <cstdlib>

namespace
{
    const ChannelBit mapping[PinMap::CHANNELS] =     /* 80 channels      */
    {
        { 0, (1U << 15)  },     /* AA1  */          /* CH   0   */
        { 0, (1U << 14)  },     /* AB1  */
        { 0, (1U << 13)  },     /* AC1  */
        { 0, (1U << 12)  },     /* AD1  */
        { 0, (1U << 11)  },     /* AE1  */
        { 0, (1U << 10)  },     /* AF1  */          /* CH   5   */
        { 0, (1U << 9)   },     /* AH1  */
        { 0, (1U << 8)   },     /* AJ1  */
        { 1, (1U << 15)  },     /* AK1  */
        { 1, (1U << 14)  },     /* AL1  */
        { 1, (1U << 13)  },     /* AM1  */          /* CH  10   */
        { 1, (1U << 12)  },     /* AN1  */
        { 1, (1U << 11)  },     /* AP1  */
        { 1, (1U << 10)  },     /* AR1  */
        { 1, (1U << 9)   },     /* AS1  */
        { 1, (1U << 8)   },     /* AT1  */          /* CH  15 is CH_GROUND_AT1 */
        { 2, (1U << 15)  },     /* AU1  */
        { 2, (1U << 14)  },     /* AV1  */

        { 0, (1U << 7)   },     /* AA2  */          /* CH  18 is CH_POWER_AA2  */
        { 0, (1U << 6)   },     /* AB2  */
        { 0, (1U << 5)   },     /* AC2  */          /* CH  20 is CH_GROUND_AC2 */
        { 0, (1U << 4)   },     /* AD2  */
        { 0, (1U << 3)   },     /* AE2  */
        { 0, (1U << 2)   },     /* AF2  */
        { 0, (1U << 1)   },     /* AH2  */
        { 0, (1U << 0)   },     /* AJ2  */          /* CH  25   */
        { 1, (1U << 0)   },     /* AK2  */
        { 1, (1U << 1)   },     /* AL2  */
        { 1, (1U << 2)   },     /* AM2  */
        { 1, (1U << 3)   },     /* AN2  */
        { 1, (1U << 4)   },     /* AP2  */          /* CH  30   */
        { 1, (1U << 5)   },     /* AR2  */
        { 1, (1U << 6)   },     /* AS2  */
        { 1, (1U << 7)   },     /* AT2  */
        { 2, (1U << 0)   },     /* AU2  */
        { 2, (1U << 1)   },     /* AV2  */          /* CH  35   */

        { 2, (1U << 13)  },     /* BA1  */          /* CH  36   */
        { 2, (1U << 12)  },     /* BB1  */
        { 2, (1U << 11)  },     /* BC1  */
        { 2, (1U << 10)  },     /* BD1  */
        { 2, (1U << 9)   },     /* BE1  */          /* CH  40   */
        { 2, (1U << 8)   },     /* BF1  */
        { 3, (1U << 15)  },     /* BH1  */
        { 3, (1U << 14)  },     /* BJ1  */
        { 3, (1U << 13)  },     /* BK1  */
        { 3, (1U << 12)  },     /* BL1  */          /* CH  45   */
        { 3, (1U << 11)  },     /* BM1  */
        { 3, (1U << 10)  },     /* BN1  */
        { 3, (1U << 9)   },     /* BP1  */
        { 3, (1U << 8)   },     /* BR1  */
        { 4, (1U << 15)  },     /* BS1  */          /* CH  50   */
        { 4, (1U << 14)  },     /* BT1  */          /* CH  51 is CH_GROUND_BT1 */
        { 4, (1U << 13)  },     /* BU1  */
        { 4, (1U << 12)  },     /* BV1  */

        { 2, (1U << 2)   },     /* BA2  */          /* CH  54 is CH_POWER_BA2 (IC3 GPA2 = pin 23) */
        { 2, (1U << 3)   },     /* BB2  */          /* CH  55   */
        { 2, (1U << 4)   },     /* BC2  */          /* CH  56 is CH_GROUND_BC2 */
        { 2, (1U << 5)   },     /* BD2  */
        { 2, (1U << 6)   },     /* BE2  */
        { 2, (1U << 7)   },     /* BF2  */
        { 3, (1U << 0)   },     /* BH2  */          /* CH  60   */
        { 3, (1U << 1)   },     /* BJ2  */
        { 3, (1U << 2)   },     /* BK2  */
        { 3, (1U << 3)   },     /* BL2  */
        { 3, (1U << 4)   },     /* BM2  */
        { 3, (1U << 5)   },     /* BN2  */          /* CH  65   */
        { 3, (1U << 6)   },     /* BP2  */
        { 3, (1U << 7)   },     /* BR2  */
        { 4, (1U << 0)   },     /* BS2  */
        { 4, (1U << 1)   },     /* BT2  */
        { 4, (1U << 2)   },     /* BU2  */          /* CH  70   */
        { 4, (1U << 3)   },     /* BV2  */

        { 4, (1U << 4)   },     /* PROBE_1      */  /* CH  72   */
        { 4, (1U << 5)   },     /* PROBE_2      */
        { 4, (1U << 6)   },     /* PROBE_3      */
        { 4, (1U << 7)   },     /* PROBE_4      */  /* CH  75   */
        { 4, (1U << 8)   },     /* GREEN  LED   */
        { 4, (1U << 9)   },     /* RED    LED   */
        { 4, (1U << 10)  },     /* YELLOW LED   */
        { 4, (1U << 11)  },     /* RED2   LED   */
    };

    const unsigned ground_channel[] =
    {
        PinMap::CH_GROUND_AT1,
        PinMap::CH_GROUND_AC2,
        PinMap::CH_GROUND_BT1,
        PinMap::CH_GROUND_BC2,
    };

    // Both module power fingers are read back through 100 k (R1, R15; nets
    // VPP_SENSE_A/B, Vince's labels AA2J/BA2J - not finger channels, see
    // pcb/eco.md E1): inputs that must read high when UUT power is on.
    // tester.c drove BA2's channel as an output low ("no connect") - on
    // Vince's PCB that expander pad is tied to VPP, see quirks.md Q31 / pcb/errata.md E1.
    const unsigned power_channel[] =
    {
        PinMap::CH_POWER_AA2,
        PinMap::CH_POWER_BA2,
    };

    const unsigned tester_output_lo[] =
    {
        PinMap::CH_LED_GREEN,
        PinMap::CH_LED_RED,
        PinMap::CH_LED_YELLOW,
        PinMap::CH_LED_RED2,
    };

    const unsigned tester_input_w_pullup[] =
    {
        PinMap::CH_PROBE_1,
        PinMap::CH_PROBE_2,
        PinMap::CH_PROBE_3,
        PinMap::CH_PROBE_4,
    };
}

const ChannelBit &PinMap::bit(unsigned channel)
{
    return mapping[channel];
}

char PinMap::channel_type_char(unsigned channel)
{
    char result = ' ';
    for (unsigned c : ground_channel)        if (channel == c) result = 'G';
    for (unsigned c : power_channel)         if (channel == c) result = 'P';
    for (unsigned c : tester_output_lo)      if (channel == c) result = 'T';
    for (unsigned c : tester_input_w_pullup) if (channel == c) result = 'T';
    return result;
}

void PinMap::default_directions(Regs80 &out)
{
    for (unsigned i = 0; i < 5; i++) out[i] = 0xFFFF;           /* all inputs */
    for (unsigned ch : tester_output_lo)
    {
        out[mapping[ch].offset] &= ~mapping[ch].mask;
    }
}

void PinMap::default_outputs(Regs80 &out)
{
    for (unsigned i = 0; i < 5; i++) out[i] = 0;                /* all outputs lo */
}

void PinMap::default_pullups(Regs80 &out)
{
    for (unsigned i = 0; i < 5; i++) out[i] = 0;                /* all pullups off */
    for (unsigned ch : tester_input_w_pullup)
    {
        // Q1 fix (2026-11-08): tester.c had '&=' here - a no-op on the zeroed
        // array, so the four probe pullups were never enabled. '|=' is the
        // evident intent (see quirks.md Q1).
        out[mapping[ch].offset] |= mapping[ch].mask;
    }
}

bool PinMap::verify_power(const Regs80 &in)
{
    bool result = true;     /* assume okay */
    for (unsigned ch : ground_channel)
    {
        if ((in[mapping[ch].offset] & mapping[ch].mask) != 0) result = false;
    }
    for (unsigned ch : power_channel)
    {
        if ((in[mapping[ch].offset] & mapping[ch].mask) == 0) result = false;
    }
    return result;
}

void PinMap::default_fixed_function(Regs80 &fixed_function)
{
    for (unsigned i = 0; i < 5; i++) fixed_function[i] = 0x0000;
    for (unsigned ch : ground_channel)        fixed_function[mapping[ch].offset] |= mapping[ch].mask;
    for (unsigned ch : power_channel)         fixed_function[mapping[ch].offset] |= mapping[ch].mask;
    for (unsigned ch : tester_output_lo)      fixed_function[mapping[ch].offset] |= mapping[ch].mask;
    for (unsigned ch : tester_input_w_pullup) fixed_function[mapping[ch].offset] |= mapping[ch].mask;
}

void PinMap::stage_channel(unsigned channel, bool flag, Regs80 &out)
{
    if (flag) out[mapping[channel].offset] |=  mapping[channel].mask;
    else      out[mapping[channel].offset] &= ~mapping[channel].mask;
}

void PinMap::self_check(Console &con)
{
    unsigned temp[5] = { 0, 0, 0, 0, 0 };

    for (unsigned i = 0; i < CHANNELS; i++)
    {
        unsigned offset = mapping[i].offset;
        if (offset > 4)
        {
            con.printf("broken software: mapping[%u].offset is bad\r\n", i);
            exit(1);
        }
        /* expect one and only one bit in the mask */
        unsigned mask = mapping[i].mask;
        mask = mask & static_cast<unsigned>(-static_cast<int>(mask));   /* keeps lowest bit that is set */
        if ((mask == 0) || (mask != mapping[i].mask))                   /* no bits or more than one bit? */
        {
            con.printf("broken software: mapping[%u].mask is bad\r\n", i);
            exit(1);
        }
        if (temp[offset] & mask)        /* mask already used? */
        {
            con.printf("broken software: mapping[%u] is bad (already used)\r\n", i);
            exit(1);
        }
        temp[offset] |= mask;
    }
    con.print("\r\n");
    for (unsigned i = 0; i < 5; i++)
    {
        if (temp[i] != 0xFFFF)
        {
            con.print("broken software: mapping[] does not define all 80 bits\r\n");
            exit(1);
        }
    }
    con.print("mapping[] is verified\r\n");
}
