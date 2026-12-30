// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-11-11; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
//
// fctpin.cpp - libfctpin-stearns26.so: the stearns26 backend of the
// tester-neutral fctpin pin-level API (fctpin.h; workflow.md backlog I1,
// decision 005).  Wraps the firmware-jh hardware stack
// (Bcm2835Gpio -> GpioLptIo/MockLptIo -> LptPort -> SpiBus5 -> Mcp23s17Bank)
// without touching it: the same objects main.cpp builds for the interactive
// tester, driven through the C ABI instead of menus.
//
// Exception policy (fctpin.h "Why a C API"): nothing C++ ever crosses the
// extern "C" surface - every entry point catches all exceptions and
// translates them to FCTPIN_E* codes.
//
// API v2 (2026-11-15, decision 011): the aux interface - string-named
// int32 items for the four software LEDs (as roles, R10), the four probe
// posts and the UUT power sense, plus an aux-only session kind that lets
// the launcher set the verdict after the test process exited without
// resetting the expanders (R11: a chip reset would clear the latches).
//
// API v3 (2026-12-13, decision 011 amendment / decision 027): sampled aux
// items (R13) - the probe levels and the power sense are bits of the very
// Regs80 word the exchange loop reads for the fingers, so enrolled items
// are copied out of that word, at the fingers' sample instant, for free.
//
// API v4 (R14): a clock and marker for an external observer. Keep the
// clock LOW in the shadow, even while a temporary high word is on the bus.

#include "fctpin.h"

#include "bcm2835_gpio.h"
#include "console.h"
#include "lpt_port.h"
#include "mcp23s17.h"
#include "mock_lpt_io.h"
#include "pin_map.h"
#include "spi_bus5.h"
#include "tester_hw.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{

// One declared pin, resolved from the caller's table at open().
struct Pin
{
    std::string location;   /* "AA1" as given                 */
    fctpin_role role;
    bool        pullup;
    unsigned    channel;    /* 0..71 tester channel            */
};

// fctpin_open() failure text when no session exists yet (R6).
std::string g_open_error = "fctpin_open() not called";

// ---- aux item table (R12: self-describing, static knowledge) ----------
//
// What the backend does for an item: which register bit of which channel.
enum class AuxKind
{
    Latch,        /* OLAT bit of a LED channel: indicators and raw.* LEDs  */
    ProbeLevel,   /* OLAT bit on set, sampled GPIO bit on get             */
    ProbeDir,     /* IODIR bit, inverted: item 1 = output = IODIR bit 0   */
    ProbePullup,  /* GPPU bit                                              */
    PowerOk       /* GPIO bit of the VPP sense line (read-only)            */
};

struct AuxItem
{
    fctpin_aux_desc desc;
    AuxKind         kind;
    unsigned        channel;
};

#define AUX_BOOL_RW(name, desc, portable, kind, ch) \
    { { name, "bool", desc, 1, 1, portable, 0, 1, 0 }, kind, ch }
// probe level: sampleable (R13) - the GPIO bit the exchange loop reads anyway
#define AUX_PROBE(n, ch) \
    { { "probe[" #n "].level", "bool", \
        "probe post PROBE" #n ": sampled pad level; set is effective " \
        "while dir = 1", 1, 1, 1, 0, 1, 1 }, AuxKind::ProbeLevel, ch }, \
    AUX_BOOL_RW("probe[" #n "].dir", \
                "probe post PROBE" #n ": 0 = input (default), 1 = output", \
                1, AuxKind::ProbeDir, ch), \
    AUX_BOOL_RW("probe[" #n "].pullup", \
                "probe post PROBE" #n ": input pull-up (default 1)", \
                1, AuxKind::ProbePullup, ch)

// Stearns26 mapping of the indicator roles (tester-aux-concept.md § 8):
// YELLOW busy (unused by the legacy firmware), GREEN pass, RED fail,
// RED2 attention.  The legacy `tester` binary keeps its own ad-hoc LED
// usage; the two never run concurrently (R8).
const AuxItem AUX_ITEMS[] =
{
    AUX_BOOL_RW(FCTPIN_AUX_BUSY, "a run is executing (stearns26: YELLOW LED)",
                1, AuxKind::Latch, PinMap::CH_LED_YELLOW),
    AUX_BOOL_RW(FCTPIN_AUX_PASS, "the last run passed (stearns26: GREEN LED)",
                1, AuxKind::Latch, PinMap::CH_LED_GREEN),
    AUX_BOOL_RW(FCTPIN_AUX_FAIL, "the last run failed (stearns26: RED LED)",
                1, AuxKind::Latch, PinMap::CH_LED_RED),
    AUX_BOOL_RW(FCTPIN_AUX_ATTENTION,
                "result not trustworthy, human needed (stearns26: RED2 LED)",
                1, AuxKind::Latch, PinMap::CH_LED_RED2),
    AUX_PROBE(1, PinMap::CH_PROBE_1),
    AUX_PROBE(2, PinMap::CH_PROBE_2),
    AUX_PROBE(3, PinMap::CH_PROBE_3),
    AUX_PROBE(4, PinMap::CH_PROBE_4),
    { { FCTPIN_AUX_POWER_UUT_OK, "bool",
        "UUT power switch sense (stearns26: VPP via R1 on the AA2 channel)",
        1, 0, 1, 0, 1, 1 }, AuxKind::PowerOk, PinMap::CH_POWER_AA2 },
    /* tester-specific escape hatch, not portable (R12) */
    AUX_BOOL_RW("raw.stearns26.led.green",  "software LED GREEN (IC5 GPB0)",
                0, AuxKind::Latch, PinMap::CH_LED_GREEN),
    AUX_BOOL_RW("raw.stearns26.led.red",    "software LED RED (IC5 GPB1)",
                0, AuxKind::Latch, PinMap::CH_LED_RED),
    AUX_BOOL_RW("raw.stearns26.led.yellow", "software LED YELLOW (IC5 GPB2)",
                0, AuxKind::Latch, PinMap::CH_LED_YELLOW),
    AUX_BOOL_RW("raw.stearns26.led.red2",   "software LED RED2 (IC5 GPB3)",
                0, AuxKind::Latch, PinMap::CH_LED_RED2),
};
#undef AUX_PROBE
#undef AUX_BOOL_RW

constexpr int AUX_COUNT = static_cast<int>(sizeof AUX_ITEMS / sizeof AUX_ITEMS[0]);

const AuxItem *find_aux(const char *name)
{
    if (!name) return nullptr;
    for (const AuxItem &it : AUX_ITEMS)
        if (std::strcmp(it.desc.name, name) == 0) return &it;
    return nullptr;
}

// Parse "AA1" -> channel 0..71; nullptr-safe.  Returns -1 on bad syntax.
int location_to_channel(const char *loc)
{
    if (!loc || std::strlen(loc) != 3) return -1;
    unsigned slot;
    switch (loc[0])
    {
    case 'A': slot = 0; break;
    case 'B': slot = 1; break;
    default:  return -1;
    }
    const char *row_pos = std::strchr(PinMap::ROW_LETTERS, loc[1]);
    if (!row_pos || !loc[1]) return -1;
    unsigned row = static_cast<unsigned>(row_pos - PinMap::ROW_LETTERS);
    unsigned side;
    switch (loc[2])
    {
    case '1': side = 0; break;
    case '2': side = 1; break;
    default:  return -1;
    }
    return static_cast<int>(PinMap::finger_index(slot, row, side));
}

bool channel_bit(const Regs80 &regs, unsigned channel)
{
    const ChannelBit &b = PinMap::bit(channel);
    return (regs[b.offset] & b.mask) != 0;
}

}   // namespace

// The opaque session (fctpin.h: "an opaque struct holding the backend's
// C++ objects").  Owns the complete hardware stack, RAII throughout.
struct fctpin_session
{
    std::vector<Pin> pins;
    uint32_t         settle_us = 0;
    bool             mock      = false;
    bool             aux_only  = false;     /* R11: no pins, nothing parked */

    // hardware stack, construction order = main.cpp's
    std::unique_ptr<Console>      con;
    std::unique_ptr<Bcm2835Gpio>  gpio;
    std::unique_ptr<ILptIo>       io;
    MockLptIo                   *mock_io = nullptr;  /* borrowed from io in mock mode */
    std::unique_ptr<LptPort>      lpt;
    std::unique_ptr<SpiBus5>      spi;
    std::unique_ptr<Mcp23s17Bank> regs;
    std::unique_ptr<TesterHw>     hw;

    Regs80 olat_shadow{};           /* what is latched on the pins now    */
    bool   olat_valid = false;      /* false until the first write        */
    Regs80 iodir_shadow{};          /* directions as written (aux probes) */
    Regs80 gppu_shadow{};           /* pull-ups as written (aux probes)   */

    /* R13: enrolled sampleable items - channel bits copied out of the
     * exchange loop's own GPIO sample; names kept for the log only. */
    std::vector<unsigned>    sample_ch;
    std::vector<std::string> sample_names;

    const AuxItem *strobe = nullptr, *marker = nullptr;   /* R14 pair, or neither */
    bool sync_fault = false;
    size_t sync_vectors = 0;

    /* Reporting a failed transaction must work even after std::bad_alloc. */
    char last_error[512] = "no error";

    /* Every declared GROUND finger must read low (module view of the
     * rails, fctpin.h fctpin_verify_power).  Complements PinMap::
     * verify_power(), which knows only the board-wired channels. */
    bool grounds_low(const Regs80 &in) const
    {
        for (const Pin &p : pins)
            if (p.role == FCTPIN_GROUND && channel_bit(in, p.channel))
                return false;
        return true;
    }

    void log(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    int fail(int code, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

    // Build the hardware stack (mock or real) exactly as main.cpp does.
    void build_stack(const fctpin_config *config)
    {
        // quiet Console: the backend lives inside a host process (fctrun,
        // Python ctypes) - the evidence log is the file (R7), never the
        // host's stdout (2026-11-19, found by fctrun's first --batch run)
        con = std::make_unique<Console>(
            config->log_path ? config->log_path : "/dev/null", false);
        if (mock)
        {
            auto m = std::make_unique<MockLptIo>();
            mock_io = m.get();
            for (unsigned ch : { PinMap::CH_POWER_AA2, PinMap::CH_POWER_BA2 })
            {
                const ChannelBit &b = PinMap::bit(ch);
                m->force_high(b.offset, b.mask);        /* UUT power present */
            }
            io = std::move(m);
        }
        else
        {
            gpio = std::make_unique<Bcm2835Gpio>();
            io   = std::make_unique<GpioLptIo>(*gpio, LptPort::DEFAULT_BASE);
        }
        lpt  = std::make_unique<LptPort>(*io, *con);
        spi  = std::make_unique<SpiBus5>(*lpt);
        regs = std::make_unique<Mcp23s17Bank>(*spi, *con);
        hw   = std::make_unique<TesterHw>(*regs, *con);
    }
};

void fctpin_session::log(const char *fmt, ...)
{
    if (!con) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    con->print_timestamp();
    con->printf(" fctpin: %s\r\n", buf);
}

int fctpin_session::fail(int code, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_error, sizeof last_error, fmt, ap);
    va_end(ap);
    if (con) con->printf("fctpin: ERROR %d: %s\r\n", code, last_error);
    return code;
}

/* ---- ABI ---------------------------------------------------------------- */

int fctpin_api_version(void)
{
    return FCTPIN_API_VERSION;
}

const char *fctpin_tester_name(void)
{
    return "stearns26 (firmware-jh)";
}

// Aux-only open (R11): verify the expanders WITHOUT a reset so latched
// indicators survive; fall back to a reset only if the chips are not in
// the state fctpin_close() / the full open leave behind.  The bus is
// joined with SpiBus5::attach(), not init(): init() re-outputs the
// (inverted) read-back of the data register and thereby pulses RESET_N
// low - found 2026-11-15 on the real board, where the first version of
// this function lost the lamps on every aux-only open.
static int open_aux_only(const fctpin_config *config, fctpin_session **out)
{
    auto s = std::make_unique<fctpin_session>();
    s->aux_only = true;
    s->mock     = config->mock != 0;
    s->build_stack(config);
    s->log("open: %s%s, AUX-ONLY session, api v%d", fctpin_tester_name(),
           s->mock ? " MOCK" : "", FCTPIN_API_VERSION);

    Regs80 expect_iodir{}, in{};
    PinMap::default_directions(expect_iodir);
    s->regs->spi().attach();                /* idle levels, RESET_N never dips */
    s->regs->read(Mcp23s17Bank::REG_IODIR, in);
    if (in == expect_iodir)
    {
        /* chips alive and in the known default state: adopt their latches */
        s->regs->read(Mcp23s17Bank::REG_OLAT, s->olat_shadow);
        s->regs->read(Mcp23s17Bank::REG_GPPU, s->gppu_shadow);
        s->iodir_shadow = in;
        s->olat_valid   = true;
        s->log("open: expanders verified without reset, indicator state preserved");
    }
    else
    {
        /* fresh power-up, legacy tester state, or dead chips: the only
         * way to tell is the destructive verify */
        if (s->regs->reset_and_verify() != 0)
        {
            g_open_error = "port expander register verify failed - tester "
                           "powered? cabled? (details on stdout/log)";
            return FCTPIN_E_HARDWARE;
        }
        Regs80 olat{}, gppu{};
        PinMap::default_outputs(olat);
        PinMap::default_pullups(gppu);
        s->regs->write(Mcp23s17Bank::REG_OLAT,  olat);
        s->regs->write(Mcp23s17Bank::REG_GPPU,  gppu);
        s->regs->write(Mcp23s17Bank::REG_IODIR, expect_iodir);
        s->olat_shadow  = olat;
        s->gppu_shadow  = gppu;
        s->iodir_shadow = expect_iodir;
        s->olat_valid   = true;
        s->log("open: expanders were not in the default state - reset, "
               "previous indicator state LOST");
    }
    g_open_error = "no error";
    *out = s.release();
    return FCTPIN_OK;
}

int fctpin_open(const fctpin_config *config, fctpin_session **out)
{
    if (out) *out = nullptr;
    if (!config || !out)
    {
        g_open_error = "bad config (NULL)";
        return FCTPIN_E_ARG;
    }
    if (config->aux_only)
    {
        try
        {
            return open_aux_only(config, out);
        }
        catch (const std::exception &e)
        {
            g_open_error = std::string("exception: ") + e.what();
            return FCTPIN_E_HARDWARE;
        }
        catch (...)
        {
            g_open_error = "unknown exception in fctpin_open (aux-only)";
            return FCTPIN_E_HARDWARE;
        }
    }
    if (!config->pins || config->pin_count == 0)
    {
        g_open_error = "bad config (empty pin table; aux_only = 1 for a "
                       "session without pins)";
        return FCTPIN_E_ARG;
    }

    try
    {
        auto s = std::make_unique<fctpin_session>();
        s->settle_us = config->settle_us;
        s->mock      = config->mock != 0;

        /* -- validate the pin table against board knowledge (R3) -- */
        Regs80 fixed{};
        PinMap::default_fixed_function(fixed);
        Regs80 seen{};                              /* duplicate detection */
        for (size_t i = 0; i < config->pin_count; i++)
        {
            const fctpin_pin &p = config->pins[i];
            int ch = location_to_channel(p.location);
            std::string loc = p.location ? p.location : "(null)";
            if (ch < 0)
            {
                g_open_error = "bad location '" + loc + "' (want e.g. \"AA1\": "
                               "slot A/B + row A..V no GIOQ + side 1/2)";
                return FCTPIN_E_LOCATION;
            }
            unsigned channel = static_cast<unsigned>(ch);
            if (channel_bit(seen, channel))
            {
                g_open_error = "duplicate location '" + loc + "'";
                return FCTPIN_E_ARG;
            }
            PinMap::stage_channel(channel, true, seen);

            bool is_fixed = channel_bit(fixed, channel);
            switch (p.role)
            {
            case FCTPIN_DRIVE:
            case FCTPIN_SENSE:
                if (is_fixed)
                {
                    /* the Q31/E1 lesson: never drive (or claim) a
                     * power/ground/fixed-function location */
                    g_open_error = "location '" + loc + "' is a fixed-function "
                                   "channel on stearns26 (power/ground), not "
                                   "usable as DRIVE/SENSE";
                    return FCTPIN_E_CONFLICT;
                }
                if (p.pullup && p.role != FCTPIN_SENSE)
                {
                    g_open_error = "pullup requested on DRIVE pin '" + loc
                                   + "' (allowed on SENSE only)";
                    return FCTPIN_E_ARG;
                }
                break;
            case FCTPIN_POWER:
                if (channel != PinMap::CH_POWER_AA2
                    && channel != PinMap::CH_POWER_BA2)
                {
                    g_open_error = "declared POWER at '" + loc + "' but "
                                   "stearns26 has +5V only on AA2/BA2";
                    return FCTPIN_E_CONFLICT;
                }
                break;
            case FCTPIN_GROUND:
                /* A module may ground ANY finger (M-series modules tie
                 * spare fingers to GND, e.g. M611B: C1/M2/N2 besides
                 * C2/T1).  Such a pin stays a plain input, never driven,
                 * and reads the module's ground - harmless.  Until
                 * 2026-12-12 only the four board-wired GND channels were
                 * accepted; that mirrored verify_power()'s fixed table,
                 * not an electrical constraint.  Declared grounds are
                 * now verified individually (grounds_low() below).  The
                 * one real contradiction remains: GND on a +5 V finger. */
                if (channel == PinMap::CH_POWER_AA2
                    || channel == PinMap::CH_POWER_BA2)
                {
                    g_open_error = "declared GROUND at '" + loc + "' but "
                                   "stearns26 has +5V on AA2/BA2";
                    return FCTPIN_E_CONFLICT;
                }
                break;
            default:
                g_open_error = "bad role " + std::to_string(p.role)
                               + " at '" + loc + "'";
                return FCTPIN_E_ARG;
            }
            s->pins.push_back(Pin{loc, p.role, p.pullup != 0, channel});
        }

        /* -- build the hardware stack (mock or real, as main.cpp) -- */
        s->build_stack(config);

        s->log("open: %s%s, %zu pins, settle %u us, api v%d",
               fctpin_tester_name(), s->mock ? " MOCK" : "",
               s->pins.size(), s->settle_us, FCTPIN_API_VERSION);
        for (const Pin &p : s->pins)
        {
            static const char *role_name[] = { "DRIVE", "SENSE", "POWER", "GROUND" };
            s->log("pin table: %s ch%02u %s%s", p.location.c_str(), p.channel,
                   role_name[p.role], p.pullup ? " pullup" : "");
        }

        /* -- initialize: reset + register verify -- */
        if (s->regs->reset_and_verify() != 0)
        {
            g_open_error = "port expander register verify failed - tester "
                           "powered? cabled? (details on stdout/log)";
            return FCTPIN_E_HARDWARE;
        }

        /* -- apply the pin table --
         * order: OLAT (park levels) before IODIR, so driven pins switch on
         * already carrying their park level 1 (fctpin.h: floating-TTL
         * convention), never a glitch through 0.  default_outputs() also
         * clears the four indicator latches and default_directions()/
         * default_pullups() reset the probes - rule R11 for a full open. */
        Regs80 olat{}, iodir{}, gppu{};
        PinMap::default_outputs(olat);          /* all latches lo          */
        PinMap::default_directions(iodir);      /* all in + fixed outputs  */
        PinMap::default_pullups(gppu);          /* probe pullups only      */
        for (const Pin &p : s->pins)
        {
            if (p.role == FCTPIN_DRIVE)
            {
                PinMap::stage_channel(p.channel, true,  olat);   /* park 1   */
                PinMap::stage_channel(p.channel, false, iodir);  /* 0 = out  */
            }
            else if (p.role == FCTPIN_SENSE && p.pullup)
            {
                PinMap::stage_channel(p.channel, true, gppu);
            }
        }
        s->regs->write(Mcp23s17Bank::REG_OLAT,  olat);
        s->regs->write(Mcp23s17Bank::REG_GPPU,  gppu);
        s->regs->write(Mcp23s17Bank::REG_IODIR, iodir);
        s->olat_shadow  = olat;
        s->olat_valid   = true;
        s->iodir_shadow = iodir;
        s->gppu_shadow  = gppu;
        s->log("open: indicators cleared, probes at defaults (R11)");

        /* -- UUT power check: the board-fixed channels (declared POWER
         * maps onto exactly AA2/BA2 per the conflict rules above) plus
         * every declared GROUND finger, wherever the module puts it -- */
        Regs80 in{};
        s->regs->read(Mcp23s17Bank::REG_GPIO, in);
        if (!PinMap::verify_power(in) || !s->grounds_low(in))
        {
            /* undo the pin table: nothing stays driven into an unpowered
             * module, and the chips are left in the default state a close
             * leaves - so the launcher's aux-only open (R11) can still read
             * and set the indicators without a reset (the indicators were
             * cleared above; ATTENTION is lit by the caller, dut.py) */
            Regs80 d_iodir{}, d_gppu{};
            PinMap::default_directions(d_iodir);
            PinMap::default_pullups(d_gppu);
            s->regs->write(Mcp23s17Bank::REG_IODIR, d_iodir);
            s->regs->write(Mcp23s17Bank::REG_GPPU,  d_gppu);
            g_open_error = "UUT power check failed - power switch on? "
                           "(AA2/BA2 must read high, AT1/AC2/BT1/BC2 and "
                           "every declared GROUND finger low)";
            s->log("open FAILED: %s; pin table undone, defaults restored",
                   g_open_error.c_str());
            return FCTPIN_E_POWER;
        }

        s->log("open: expanders verified, pins configured, UUT power ok");
        g_open_error = "no error";
        *out = s.release();
        return FCTPIN_OK;
    }
    catch (const std::exception &e)
    {
        g_open_error = std::string("exception: ") + e.what();
        return FCTPIN_E_HARDWARE;
    }
    catch (...)
    {
        g_open_error = "unknown exception in fctpin_open";
        return FCTPIN_E_HARDWARE;
    }
}

int fctpin_verify_power(fctpin_session *s)
{
    if (!s) return FCTPIN_E_ARG;
    if (s->aux_only)
        return s->fail(FCTPIN_E_STATE, "verify_power on an aux-only session "
                                       "(no declared rails; use power.uut.ok)");
    try
    {
        Regs80 in{};
        s->regs->read(Mcp23s17Bank::REG_GPIO, in);
        if (!PinMap::verify_power(in))
            return s->fail(FCTPIN_E_POWER, "UUT power check failed");
        if (!s->grounds_low(in))
            return s->fail(FCTPIN_E_POWER, "UUT power check failed: a declared "
                                           "GROUND finger reads high");
        return FCTPIN_OK;
    }
    catch (...)
    {
        return s->fail(FCTPIN_E_HARDWARE, "exception in verify_power");
    }
}

int fctpin_set_settle_us(fctpin_session *s, uint32_t settle_us)
{
    if (!s) return FCTPIN_E_ARG;
    s->settle_us = settle_us;
    s->log("settle time -> %u us", settle_us);
    return FCTPIN_OK;
}

/* A failed write may have reached the chip. End any partial transaction
 * and make one best-effort low write, never retry the pulse. Retain the
 * reservation until the observer can be stopped and the posts released. */
static void abort_sync(fctpin_session *s)
{
    s->sync_fault = true;
    s->olat_valid = false;
    try
    {
        s->spi->close();
        s->regs->write(Mcp23s17Bank::REG_OLAT, s->olat_shadow);
        s->olat_valid = true;
    }
    catch (...)
    {
        s->log("ERROR: could not return the strobe low after a sync fault");
    }
}

int fctpin_sync(fctpin_session *s, const char *strobe, const char *marker)
{
    if (!s) return FCTPIN_E_ARG;
    if (s->aux_only)
        return s->fail(FCTPIN_E_STATE, "sync on an aux-only session");
    if ((strobe == nullptr) != (marker == nullptr))
        return s->fail(FCTPIN_E_ARG, "sync needs both strobe and marker");
    const bool enable = strobe != nullptr;
    if (enable)
    {
        if (s->strobe)
            return s->fail(FCTPIN_E_STATE, "release the current sync pair first");
        const AuxItem *a = find_aux(strobe), *b = find_aux(marker);
        if (!a || !b || a->kind != AuxKind::ProbeLevel || b->kind != AuxKind::ProbeLevel)
            return s->fail(FCTPIN_E_CAPABILITY, "sync requires two probe[n].level outputs");
        if (a == b)
            return s->fail(FCTPIN_E_ARG, "strobe and marker must be different posts");
        if (!channel_bit(s->iodir_shadow, a->channel) || !channel_bit(s->iodir_shadow, b->channel))
            return s->fail(FCTPIN_E_CONFLICT, "sync post already driven");
        s->strobe = a;
        s->marker = b;
        s->sync_vectors = 0;
        if (s->mock_io)
        {
            const ChannelBit &clk = PinMap::bit(a->channel);
            s->mock_io->watch_clock(clk.offset, clk.mask, PinMap::bit(b->channel).mask);
        }
    }
    else if (!s->strobe) return FCTPIN_OK;

    try
    {
        /* An input can have a stale high latch. Clear only the two bits,
         * before enabling either driver; keep all other pins and lamps. */
        Regs80 dir = s->iodir_shadow;
        for (const AuxItem *post : {s->strobe, s->marker})
        {
            PinMap::stage_channel(post->channel, false, s->olat_shadow);
            PinMap::stage_channel(post->channel, !enable, dir);
        }
        s->regs->write(Mcp23s17Bank::REG_OLAT, s->olat_shadow);
        s->olat_valid = true;
        s->regs->write(Mcp23s17Bank::REG_IODIR, dir);
        s->iodir_shadow = dir;
        if (enable)
            s->log("sync: strobe %s, marker %s, both low", strobe, marker);
        else
        {
            if (s->mock_io) s->mock_io->watch_clock(0, 0, 0);
            s->log("sync: released after %zu vectors%s", s->sync_vectors,
                   s->sync_fault ? " (aborted)" : "");
            s->strobe = s->marker = nullptr;
            s->sync_fault = false;
        }
        return FCTPIN_OK;
    }
    catch (...)
    {
        abort_sync(s);
        return s->fail(FCTPIN_E_HARDWARE, enable ? "cannot enable sync outputs"
                                                : "cannot release sync outputs");
    }
}

int fctpin_exchange(fctpin_session *s,
                    size_t count,
                    const uint8_t *drive,
                    uint8_t *readback,
                    size_t *done)
{
    /* the v1/v2 entry point: the sampled transaction without aux and stamps */
    return fctpin_exchange_sampled(s, count, drive, readback, nullptr, nullptr, done);
}

namespace
{
inline uint64_t mono_ns()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000000000ull
         + static_cast<uint64_t>(ts.tv_nsec);
}
}

enum class Exchange { Normal, Strobed, Framing };

static int exchange(fctpin_session *s, Exchange mode, size_t count,
                    const uint8_t *drive, uint8_t *readback,
                    uint8_t *aux_readback, uint64_t *stamps_ns,
                    const uint8_t *markers, uint64_t *strobe_ns, size_t *done)
{
    if (done) *done = 0;
    if (!s) return FCTPIN_E_ARG;
    if (s->aux_only)
        return s->fail(FCTPIN_E_STATE, "exchange on an aux-only session (no pins)");
    const bool clocked = mode != Exchange::Normal;
    const bool framing = mode == Exchange::Framing;
    if (s->sync_fault)
        return s->fail(FCTPIN_E_STATE, "sync fault: abandon the capture and release the posts");
    if (clocked != (s->strobe != nullptr))
        return s->fail(FCTPIN_E_STATE, clocked ? "no sync outputs reserved"
                                              : "sync active: use exchange_strobed");
    const size_t pc = framing ? 0 : s->pins.size();  /* framing never stages a finger */
    const size_t ac = s->sample_ch.size();      /* enrolled items (R13) */
    if (count == 0) return FCTPIN_OK;
    if (!framing && !drive) return s->fail(FCTPIN_E_ARG, "drive array is NULL");
    if (clocked && !markers) return s->fail(FCTPIN_E_ARG, "marker array is NULL");
    /* phase 3 happens for either consumer; an aux array without enrolled
     * items is simply left untouched (documented in fctpin.h) */
    const bool sample = readback != nullptr || (aux_readback != nullptr && ac > 0);

    try
    {
        /* Reject the entire batch before touching hardware, even if only
         * the last marker is bad. A prefix would shift the whole capture. */
        for (size_t v = 0; v < count; v++)
        {
            if (clocked && markers[v] > 1)
                return s->fail(FCTPIN_E_ARG, "marker byte != 0/1 at index %zu", v);
            for (size_t i = 0; i < pc; i++)
                if (s->pins[i].role == FCTPIN_DRIVE && drive[v * pc + i] > 1)
                    return s->fail(FCTPIN_E_ARG, "drive byte != 0/1 at vector %zu pin %s",
                                   v, s->pins[i].location.c_str());
        }

        for (size_t v = 0; v < count; v++)
        {
            /* 1. drive: stage this vector's levels over the shadow */
            if (stamps_ns) { stamps_ns[2 * v] = mono_ns(); stamps_ns[2 * v + 1] = 0; }
            Regs80 olat = s->olat_shadow;
            for (size_t i = 0; i < pc; i++)
                if (s->pins[i].role == FCTPIN_DRIVE)
                    PinMap::stage_channel(s->pins[i].channel,
                                          drive[v * pc + i] != 0, olat);
            if (clocked) PinMap::stage_channel(s->marker->channel, markers[v] != 0, olat);
            /* Only the setup write can disappear on identical vectors. */
            if (!s->olat_valid || olat != s->olat_shadow)
            {
                s->regs->write(Mcp23s17Bank::REG_OLAT, olat);
                s->olat_shadow = olat;
                s->olat_valid  = true;
            }

            /* 2. No new UUT stimulus to settle on a framing clock.
             * SIGINT during a traced pass must not shorten marker setup. */
            if (!framing && s->settle_us)
            {
                if (!clocked) usleep(s->settle_us);
                else
                {
                    timespec left{static_cast<time_t>(s->settle_us / 1000000),
                                  static_cast<long>(s->settle_us % 1000000) * 1000};
                    while (nanosleep(&left, &left) != 0)
                        if (errno != EINTR)
                        {
                            abort_sync(s);
                            return s->fail(FCTPIN_E_IO, "sync settle wait failed");
                        }
                }
            }
            if (clocked)
            {
                PinMap::stage_channel(s->strobe->channel, true, olat);
                if (strobe_ns) strobe_ns[v] = mono_ns();
                s->regs->write(Mcp23s17Bank::REG_OLAT, olat);
            }

            /* 3. read: ONE 80-bit sample serves the pins and the enrolled
             *    aux items alike (R13) - skipped for drive-only batches */
            if (sample)
            {
                Regs80 in{};
                if (stamps_ns) stamps_ns[2 * v + 1] = mono_ns();
                s->regs->read(Mcp23s17Bank::REG_GPIO, in);
                if (readback)
                    for (size_t i = 0; i < pc; i++)
                        readback[v * pc + i] =
                            channel_bit(in, s->pins[i].channel) ? 1 : 0;
                if (aux_readback)
                    for (size_t j = 0; j < ac; j++)
                        aux_readback[v * ac + j] =
                            channel_bit(in, s->sample_ch[j]) ? 1 : 0;
            }

            if (clocked)
            {
                s->regs->write(Mcp23s17Bank::REG_OLAT, s->olat_shadow);
                if (s->mock_io && !s->mock_io->saw_pulse(markers[v] != 0))
                {
                    abort_sync(s);
                    return s->fail(FCTPIN_E_HARDWARE, "mock expander: missing/extra clock or unstable marker");
                }
                if (!framing) ++s->sync_vectors;
            }
            if (done) *done = v + 1;
        }
        if (framing) s->log("sync: %zu framing clocks", count);
        return FCTPIN_OK;
    }
    catch (const std::exception &e)
    {
        if (clocked) abort_sync(s);
        return s->fail(FCTPIN_E_HARDWARE, "exception in exchange: %s", e.what());
    }
    catch (...)
    {
        if (clocked) abort_sync(s);
        return s->fail(FCTPIN_E_HARDWARE, "unknown exception in exchange");
    }
}

int fctpin_exchange_sampled(fctpin_session *s, size_t count,
                            const uint8_t *drive, uint8_t *readback,
                            uint8_t *aux_readback, uint64_t *stamps_ns, size_t *done)
{
    return exchange(s, Exchange::Normal, count, drive, readback, aux_readback,
                    stamps_ns, nullptr, nullptr, done);
}

int fctpin_exchange_strobed(fctpin_session *s, size_t count,
                            const uint8_t *drive, uint8_t *readback,
                            uint8_t *aux_readback, uint64_t *stamps_ns,
                            const uint8_t *markers, uint64_t *strobe_ns, size_t *done)
{
    return exchange(s, Exchange::Strobed, count, drive, readback, aux_readback,
                    stamps_ns, markers, strobe_ns, done);
}

int fctpin_sync_clocks(fctpin_session *s, size_t count,
                       const uint8_t *markers, size_t *done)
{
    return exchange(s, Exchange::Framing, count, nullptr, nullptr, nullptr,
                    nullptr, markers, nullptr, done);
}

/* ---- aux interface (R10-R12) ------------------------------------------- */

int fctpin_aux_count(fctpin_session *)
{
    return AUX_COUNT;
}

int fctpin_aux_describe(fctpin_session *s, int index, fctpin_aux_desc *out)
{
    if (!out || index < 0 || index >= AUX_COUNT)
        return s ? s->fail(FCTPIN_E_ARG, "aux_describe: bad index or NULL out")
                 : FCTPIN_E_ARG;
    *out = AUX_ITEMS[index].desc;
    return FCTPIN_OK;
}

int fctpin_aux_get(fctpin_session *s, const char *name, int32_t *value)
{
    if (!s) return FCTPIN_E_ARG;
    if (!value) return s->fail(FCTPIN_E_ARG, "aux_get: NULL value");
    const AuxItem *it = find_aux(name);
    if (!it)
        return s->fail(FCTPIN_E_CAPABILITY, "aux item '%s' not provided by %s",
                       name ? name : "(null)", fctpin_tester_name());
    if (!it->desc.readable)
        return s->fail(FCTPIN_E_ARG, "aux item '%s' is write-only", name);
    try
    {
        Regs80 in{};
        switch (it->kind)
        {
        case AuxKind::Latch:
            *value = channel_bit(s->olat_shadow, it->channel) ? 1 : 0;
            break;
        case AuxKind::ProbeDir:         /* IODIR 1 = input; item 1 = output */
            *value = channel_bit(s->iodir_shadow, it->channel) ? 0 : 1;
            break;
        case AuxKind::ProbePullup:
            *value = channel_bit(s->gppu_shadow, it->channel) ? 1 : 0;
            break;
        case AuxKind::ProbeLevel:       /* the sampled pad, R5 */
        case AuxKind::PowerOk:
            s->regs->read(Mcp23s17Bank::REG_GPIO, in);
            *value = channel_bit(in, it->channel) ? 1 : 0;
            break;
        }
        s->log("aux get %s = %d", name, static_cast<int>(*value));
        return FCTPIN_OK;
    }
    catch (...)
    {
        return s->fail(FCTPIN_E_HARDWARE, "exception in aux_get %s", name);
    }
}

int fctpin_aux_set(fctpin_session *s, const char *name, int32_t value)
{
    if (!s) return FCTPIN_E_ARG;
    const AuxItem *it = find_aux(name);
    if (!it)
        return s->fail(FCTPIN_E_CAPABILITY, "aux item '%s' not provided by %s",
                       name ? name : "(null)", fctpin_tester_name());
    if (!it->desc.writable)
        return s->fail(FCTPIN_E_ARG, "aux item '%s' is read-only", name);
    if (s->strobe && (it->channel == s->strobe->channel || it->channel == s->marker->channel))
        return s->fail(FCTPIN_E_CONFLICT, "sync owns %s", name);
    if (value < it->desc.min || value > it->desc.max)
        return s->fail(FCTPIN_E_ARG, "aux item '%s': value %d outside [%d, %d]",
                       name, value, it->desc.min, it->desc.max);
    try
    {
        const bool on = value != 0;
        switch (it->kind)
        {
        case AuxKind::Latch:
        case AuxKind::ProbeLevel:
            /* one OLAT write carrying the current finger shadow: unobservable
             * at the fingers, the levels persist (R12) */
            PinMap::stage_channel(it->channel, on, s->olat_shadow);
            s->regs->write(Mcp23s17Bank::REG_OLAT, s->olat_shadow);
            s->olat_valid = true;
            break;
        case AuxKind::ProbeDir:         /* item 1 = output = IODIR bit 0 */
            PinMap::stage_channel(it->channel, !on, s->iodir_shadow);
            s->regs->write(Mcp23s17Bank::REG_IODIR, s->iodir_shadow);
            break;
        case AuxKind::ProbePullup:
            PinMap::stage_channel(it->channel, on, s->gppu_shadow);
            s->regs->write(Mcp23s17Bank::REG_GPPU, s->gppu_shadow);
            break;
        case AuxKind::PowerOk:          /* read-only, refused above */
            break;
        }
        s->log("aux set %s = %d", name, static_cast<int>(value));
        return FCTPIN_OK;
    }
    catch (...)
    {
        return s->fail(FCTPIN_E_HARDWARE, "exception in aux_set %s", name);
    }
}

/* ---- sampled aux items (API v3, R13) ----------------------------------- */

int fctpin_sample_aux(fctpin_session *s, const char *const *names, size_t count)
{
    if (!s) return FCTPIN_E_ARG;
    if (s->aux_only)
        return s->fail(FCTPIN_E_STATE, "sample_aux on an aux-only session (no exchange)");
    if (count > FCTPIN_SAMPLE_MAX)
        return s->fail(FCTPIN_E_ARG, "sample_aux: more than FCTPIN_SAMPLE_MAX items");
    if (count && !names)
        return s->fail(FCTPIN_E_ARG, "sample_aux: names is NULL");

    /* resolve everything first - the set changes only when all are valid */
    std::vector<unsigned>    ch;
    std::vector<std::string> nm;
    for (size_t i = 0; i < count; i++)
    {
        const AuxItem *it = find_aux(names[i]);
        if (!it)
            return s->fail(FCTPIN_E_CAPABILITY, "aux item '%s' not provided by %s",
                           names[i] ? names[i] : "(null)", fctpin_tester_name());
        if (!it->desc.sampleable)
            return s->fail(FCTPIN_E_CAPABILITY, "aux item '%s' is not part of the vector sample (R13)",
                           names[i]);
        for (const std::string &seen : nm)
            if (seen == names[i])
                return s->fail(FCTPIN_E_ARG, "sample_aux: duplicate item '%s'", names[i]);
        ch.push_back(it->channel);
        nm.emplace_back(names[i]);
    }
    s->sample_ch    = std::move(ch);
    s->sample_names = std::move(nm);

    std::string list;
    for (const std::string &n : s->sample_names) list += (list.empty() ? "" : ", ") + n;
    s->log("sample_aux: %zu item(s)%s%s", s->sample_names.size(),
           list.empty() ? "" : ": ", list.c_str());
    return FCTPIN_OK;
}

int fctpin_sample_count(fctpin_session *s)
{
    if (!s) return FCTPIN_E_ARG;
    return static_cast<int>(s->sample_ch.size());
}

const char *fctpin_error(const fctpin_session *s)
{
    if (!s) return g_open_error.c_str();
    return s->last_error;
}

void fctpin_close(fctpin_session *s)
{
    if (!s) return;
    try
    {
        if (s->aux_only)
        {
            s->log("close: aux-only session, hardware untouched");
        }
        else
        {
            if (s->strobe && fctpin_sync(s, nullptr, nullptr) != FCTPIN_OK)
                s->log("ERROR: sync release failed at close: %s", fctpin_error(s));
            /* park driven pins at 1, then back to default directions (all
             * fingers inputs) and probe defaults - leave the board as the
             * firmware finds it.  The indicator bits ride along in the
             * shadow and stay latched (R11). */
            Regs80 olat = s->olat_shadow;
            for (const Pin &p : s->pins)
                if (p.role == FCTPIN_DRIVE)
                    PinMap::stage_channel(p.channel, true, olat);
            s->regs->write(Mcp23s17Bank::REG_OLAT, olat);
            Regs80 iodir{}, gppu{};
            PinMap::default_directions(iodir);
            PinMap::default_pullups(gppu);
            s->regs->write(Mcp23s17Bank::REG_IODIR, iodir);
            s->regs->write(Mcp23s17Bank::REG_GPPU,  gppu);
            s->log("close: pins parked, defaults restored, indicators latched "
                   "(busy=%d pass=%d fail=%d attention=%d)",
                   channel_bit(olat, PinMap::CH_LED_YELLOW) ? 1 : 0,
                   channel_bit(olat, PinMap::CH_LED_GREEN)  ? 1 : 0,
                   channel_bit(olat, PinMap::CH_LED_RED)    ? 1 : 0,
                   channel_bit(olat, PinMap::CH_LED_RED2)   ? 1 : 0);
        }
    }
    catch (...)
    {
        s->log("ERROR: could not restore tester defaults at close");
    }
    delete s;
}
