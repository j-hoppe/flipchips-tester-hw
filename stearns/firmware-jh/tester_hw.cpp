// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "tester_hw.h"

#include "console.h"
#include "pin_map.h"

TesterHw::TesterHw(Mcp23s17Bank &regs, Console &con)
    : regs_(regs), con_(con)
{
}

unsigned TesterHw::init_and_verify_power()
{
    Regs80 data_in;
    Regs80 data_out;

    unsigned result = regs_.reset_and_verify();     /* leaves all pins inputs; output latches = 0 */
    if (result == 0)            /* success? */
    {
        /* set I/O directions   */
        PinMap::default_directions(data_out);       /* all inputs + fixed outputs */
        set_directions(data_out);

        /* set pullups          */
        PinMap::default_pullups(data_out);
        set_pullups(data_out);

        /* verify power pins    */
        sample(data_in);
        bool power_valid = PinMap::verify_power(data_in);

        /* set up outputs   */
        PinMap::default_outputs(data_out);
        if (power_valid)
        {
            con_.print("\r\n");
            con_.print("UUT power is okay    ");  con_.print_timestamp();  con_.print("\r\n");
            con_.print("\r\n");
            PinMap::stage_channel(PinMap::CH_LED_RED, true, data_out);
        }
        else
        {
            result = 1;         /* error    */
            con_.print("\r\n");
            con_.print("\r\n");
            con_.print("*****************************\r\n");
            con_.print("  UUT power is OFF          *\r\n");
            con_.print("*****************************\r\n");
            con_.print("\r\n");
            con_.print("\r\n");
        }
        drive(data_out);
    }
    return result;
}
