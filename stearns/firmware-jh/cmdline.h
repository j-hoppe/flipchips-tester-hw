// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// Command line options (new in firmware-jh; Vince's tester.c accepted none).
#pragma once

#include <cstdio>
#include <string>

struct Options
{
    std::string test_dir    = "TESTS";      // -t DIR     directory of the module tests
    std::string log_file    = "tester.log"; // -l FILE    log file
    std::string module_test;                // -f NAME    load this module test at start
    bool        run         = false;        // --run      run it once, then exit (needs -f)
    bool        check       = false;        // --check    parse -f only, no hardware, then exit
    bool        mock        = false;        // --mock     simulated tester hardware
    unsigned    delay       = 0;            // --delay N  initial run delay (0..100)
    bool        help        = false;        // -h
};

class CmdLine
{
public:
    // Returns false on a usage error (message already printed to stderr).
    static bool parse(int argc, char *argv[], Options &options);
    static void usage(FILE *out, const char *prog);
};
