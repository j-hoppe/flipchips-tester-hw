// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
/************************************************************************/
/*                                                                      */
/*      main.cpp        DEC flipchip module tester                      */
/*                      (Stearns hardware, Raspberry Pi, firmware-jh)   */
/*                                                                      */
/*      firmware-jh: C++ port and extension of Vince Slyngstad's RPi    */
/*      port of the Stearns tester software (firmware-vince/tester.c).  */
/*                                                                      */
/************************************************************************/

#include "bcm2835_gpio.h"
#include "cmdline.h"
#include "console.h"
#include "lpt_port.h"
#include "mcp23s17.h"
#include "menus.h"
#include "mock_lpt_io.h"
#include "pin_map.h"
#include "spi_bus5.h"
#include "test_runner.h"
#include "module_test.h"
#include "tester_hw.h"
#include "tst_reader.h"

#include <memory>

#define VERSION_STRING  "firmware-jh C++ port of $Id: tester.c 5169 2021-12-17 02:37:20Z vrs $"

int main(int argc, char *argv[])
{
    Options options;
    if (!CmdLine::parse(argc, argv, options))
    {
        CmdLine::usage(stderr, argv[0]);
        return 1;
    }
    if (options.help)
    {
        CmdLine::usage(stdout, argv[0]);
        return 0;
    }

    Console con(options.log_file);

    con.print("\r\n");
    con.print("tester - DEC flipchip module tester (Stearns/RPi, firmware-jh)\r\n");
    con.print(VERSION_STRING "\r\n");
    con.print("\r\n");

    PinMap::self_check(con);

    /* hardware stack: GPIO -> LPT -> 5-lane SPI -> MCP23S17 bank -> tester */
    std::unique_ptr<Bcm2835Gpio> gpio;
    std::unique_ptr<ILptIo>      io;
    if (options.mock || options.check)
    {
        auto mock = std::make_unique<MockLptIo>();
        for (unsigned pin : { PinMap::CH_POWER_AA2, PinMap::CH_POWER_BA2 })
        {
            const ChannelBit &power = PinMap::bit(pin);
            mock->force_high(power.offset, power.mask);     /* UUT power present on both slots */
        }
        io = std::move(mock);
        if (options.mock) con.print("(simulated tester hardware)\r\n");
    }
    else
    {
        gpio = std::make_unique<Bcm2835Gpio>();
        io   = std::make_unique<GpioLptIo>(*gpio, LptPort::DEFAULT_BASE);
    }
    LptPort      lpt(*io, con);
    SpiBus5      spi(lpt);
    Mcp23s17Bank regs(spi, con);
    TesterHw     hw(regs, con);

    ModuleTest    test;
    TstReader reader(con);
    MainMenu      menu(hw, test, reader, options, con);
    menu.set_delay(options.delay);

    if (options.check)
    {
        bool ok = menu.load_module_test(options.module_test);
        if (ok) con.print("test file is okay\r\n");   /* loader already reports failures */
        return ok ? 0 : 1;
    }

    regs.reset();       /* initialize GPIO chip registers   */

    if (!options.module_test.empty())
    {
        bool ok = menu.load_module_test(options.module_test);
        if (options.run)
        {
            if (!ok) return 1;
            if (hw.init_and_verify_power()) return 1;   /* error already printed */
            TestRunner runner(hw, test, con);
            RunMenu    run_menu(runner, con);
            int failed_steps = run_menu.run_once(menu.trigger());
            con.print("exiting\r\n");
            return failed_steps ? 1 : 0;
        }
    }

    menu.run();
    return 0;
}
