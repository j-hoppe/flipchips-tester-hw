// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// MS-DOS compatibility helpers kept from dos.c.
#pragma once

#include <cctype>
#include <string>

// Convert a string (in place) to uppercase.  A kludge is added to uppercase
// the file names, to mimic the MS-DOS behavior.  '\' is also "uppercased" to
// '/' so that the result will be Linux compatible.
inline char *dos_strupr(char *str)
{
    for (char *p = str; *p; p++)
    {
        *p = static_cast<char>(toupper(static_cast<unsigned char>(*p)));
        if (*p == '\\') *p = '/';
    }
    return str;
}

inline std::string &dos_strupr(std::string &str)
{
    for (char &c : str)
    {
        c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        if (c == '\\') c = '/';
    }
    return str;
}
