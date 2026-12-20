// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// ModuleTest: one loaded module test (glossary: ../../../organization/glossary.md)
// - pin table, direction/pullup masks, steps with their vectors, and the
// source lines (for the 'C' comment printout).  Pure data from the file;
// replaces the anonymous 'test' and 'raw_test' structs of tester.c.
#pragma once

#include "mcp23s17.h"
#include "pin_map.h"

#include <array>
#include <string>
#include <vector>

// Pin table entry.  '.TST' is positional, hence "column".  Location =
// slot + row + side (glossary); channel = tester driver bit of that finger.
struct PinColumn
{
    unsigned char slot      = 0;    /* 'A' / 'B'          */
    unsigned char row       = 0;    /* 'A'..'V'           */
    unsigned char side      = 0;    /* '1' / '2'          */
    unsigned char direction = 0;    /* 'I' / 'O' / 'P'    */
    unsigned channel        = 0;    /* channel 0..71      */
    unsigned offset         = 0;    /* chip               */
    unsigned mask           = 0;    /* bit                */
    std::string source_text;        /* the PINS line, uppercased */
    std::array<unsigned char, PinMap::FINGERS> failure_mode{};   /* run result, filled by TestRunner */
};

// The flat pin pattern a static tester applies and samples in one cycle
// (glossary: *vector*, execution level).  For '.TST' every step IS one
// vector, so it lives inside Step; with FctestReader, Step becomes
// source-level stimulus+checks and Vector moves to the runner as the
// resolved form.  One bit array serves as drive level (I columns) and
// expected level (O/P columns); the module test's direction mask tells
// which is which.
struct Vector
{
    Regs80 levels{};
    Regs80 dont_care{};
};

struct Step
{
    unsigned source_line = 0;       /* index into ModuleTest::source_lines */
    Vector   vector;
};

class ModuleTest
{
public:
    static constexpr const char *FILENAME_NONE = "<none>";
    static constexpr unsigned MAX_LINES = 30000;    /* limits kept from tester.c */
    static constexpr unsigned MAX_STEPS = 10000;

    std::string              filename = FILENAME_NONE;
    std::vector<PinColumn>   pins;
    std::vector<Step>        steps;                 /* '.TST': one anonymous test case */
    unsigned                 source_line_pins      = 0;   /* line count up to and including 'PINS' */
    unsigned                 source_line_direction = 0;   /* index of the direction line */
    Regs80                   direction{};
    Regs80                   pullup{};
    std::vector<std::string> source_lines;

    unsigned pin_count() const  { return static_cast<unsigned>(pins.size()); }
    unsigned step_count() const { return static_cast<unsigned>(steps.size()); }
    bool     is_loaded() const  { return filename != FILENAME_NONE; }

    // Reset to "no module test loaded" (filename <none>, no pins/steps).
    void clear()
    {
        filename = FILENAME_NONE;
        pins.clear();
        steps.clear();
    }
};
