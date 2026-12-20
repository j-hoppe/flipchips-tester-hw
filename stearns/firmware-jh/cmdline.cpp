// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "cmdline.h"

#include <cstdlib>
#include <cstring>

void CmdLine::usage(FILE *out, const char *prog)
{
    fprintf(out,
            "usage: %s [options]\n"
            "  -t DIR       directory of the test files (default: TESTS)\n"
            "  -l FILE      log file (default: tester.log)\n"
            "  -f NAME      load test file DIR/NAME at start (NAME is uppercased like the menu)\n"
            "  --delay N    initial test delay 0..100 (default: 0)\n"
            "  --run        with -f: initialize tester, run the test once, exit 0 = pass, 1 = fail\n"
            "  --check      with -f: parse the test file only (no hardware), exit 0 = ok, 1 = bad\n"
            "  --mock       simulate the tester hardware (no GPIO access)\n"
            "  -h, --help   this text\n"
            "without options the interactive main menu starts, as in firmware-vince.\n",
            prog);
}

bool CmdLine::parse(int argc, char *argv[], Options &options)
{
    for (int i = 1; i < argc; i++)
    {
        const char *arg = argv[i];
        auto need_value = [&](const char *name) -> const char *
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "%s: option %s needs a value\n", argv[0], name);
                return nullptr;
            }
            return argv[++i];
        };

        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0)
        {
            options.help = true;
        }
        else if (strcmp(arg, "-t") == 0)
        {
            const char *v = need_value(arg);
            if (v == nullptr) return false;
            options.test_dir = v;
        }
        else if (strcmp(arg, "-l") == 0)
        {
            const char *v = need_value(arg);
            if (v == nullptr) return false;
            options.log_file = v;
        }
        else if (strcmp(arg, "-f") == 0)
        {
            const char *v = need_value(arg);
            if (v == nullptr) return false;
            options.module_test = v;
        }
        else if (strcmp(arg, "--delay") == 0)
        {
            const char *v = need_value(arg);
            if (v == nullptr) return false;
            char *end = nullptr;
            unsigned long n = strtoul(v, &end, 10);
            if (*v == '\0' || *end != '\0' || n > 100)
            {
                fprintf(stderr, "%s: --delay must be 0 to 100\n", argv[0]);
                return false;
            }
            options.delay = static_cast<unsigned>(n);
        }
        else if (strcmp(arg, "--run") == 0)
        {
            options.run = true;
        }
        else if (strcmp(arg, "--check") == 0)
        {
            options.check = true;
        }
        else if (strcmp(arg, "--mock") == 0)
        {
            options.mock = true;
        }
        else
        {
            fprintf(stderr, "%s: unknown option '%s'\n", argv[0], arg);
            return false;
        }
    }
    if ((options.run || options.check) && options.module_test.empty())
    {
        fprintf(stderr, "%s: --run/--check need -f NAME\n", argv[0]);
        return false;
    }
    if (options.run && options.check)
    {
        fprintf(stderr, "%s: --run and --check exclude each other\n", argv[0]);
        return false;
    }
    return true;
}
