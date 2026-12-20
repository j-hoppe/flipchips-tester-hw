// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// TstReader: parser for the classic Stearns '.TST' module test format
// (PINS table, direction line, steps, END) into a ModuleTest.
// Replaces read_test() of tester.c; the printed listing is identical.
// A FctestReader for '.fctest' (module_tests/format/) goes next to it.
#pragma once

#include <cstdio>

class Console;
class ModuleTest;

class TstReader
{
public:
    explicit TstReader(Console &con);

    // Returns 0 if no error.  On error the ModuleTest is reset to <none>.
    int read(FILE *file, ModuleTest &test);

private:
    bool store_line(const char *buffer, ModuleTest &test);  // false = "too long"

    Console &con_;
};
