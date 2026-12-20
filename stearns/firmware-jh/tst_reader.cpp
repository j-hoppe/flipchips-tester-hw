// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "tst_reader.h"

#include "console.h"
#include "dos_compat.h"
#include "pin_map.h"
#include "module_test.h"

#include <cstring>

namespace
{
    constexpr unsigned MAX_STRING = Console::MAX_STRING;

    void strip_eol(char *buffer)
    {
        char *ptr = strchr(buffer, '\n');
        if (ptr != nullptr) *ptr = '\0';
        ptr = strchr(buffer, '\r');
        if (ptr != nullptr) *ptr = '\0';
    }
}

TstReader::TstReader(Console &con)
    : con_(con)
{
}

bool TstReader::store_line(const char *buffer, ModuleTest &test)
{
    if (test.source_lines.size() >= ModuleTest::MAX_LINES)
    {
        con_.printf("error: test file is too long\r\n");
        return false;
    }
    test.source_lines.emplace_back(buffer);
    return true;
}

int TstReader::read(FILE *file_test, ModuleTest &test)
{
    int           result;
    unsigned      i;
    unsigned      j;
    unsigned      uTemp;
    unsigned      offset;
    unsigned      mask;
    Regs80        pin_used;
    char          buffer[MAX_STRING];
    char          character;
    char          dir_character = 0;
    char          string[MAX_STRING] = "";
    unsigned      length;
    unsigned      number_UUT_inputs;
    unsigned      number_UUT_outputs;
    char          previous[MAX_STRING] = "";
    unsigned      pin_slot;
    unsigned      pin_row;
    unsigned      pin_side;
    unsigned      scanned_column = 0;
    unsigned      pending_source_line = 0;

    /* free any mallocs from previous test  */
    test.source_lines.clear();

    result = 0;     /* assume success   */

    number_UUT_inputs  = 0;
    number_UUT_outputs = 0;

    /* initialize test struct   */
    test.pins.clear();
    test.steps.clear();
    test.source_line_pins      = 0;
    test.source_line_direction = 0;
    PinMap::default_directions(test.direction);     /* all inputs + fixed outputs   */
    PinMap::default_pullups(test.pullup);           /* test input pullups           */

    PinMap::default_fixed_function(pin_used);       /* fixed-function channels: not available for test  */
    for (;;)        /* will break on error or success   */
    {
        /* print comments until 'PINS'  */
        while (!feof(file_test))
        {
            if (fgets(buffer, sizeof(buffer), file_test) == nullptr) buffer[0] = '\0';
            if (feof(file_test)) break;

            strip_eol(buffer);

            if (!store_line(buffer, test))
            {
                result = 1;
                break;              /* break on error   */
            }
            const std::string &raw = test.source_lines.back();

            dos_strupr(buffer);
            if (strcmp("PINS", buffer) != 0)
            {
                con_.printf("  comment: %s\r\n", raw.c_str());
            }
            else
            {
                test.source_line_pins = static_cast<unsigned>(test.source_lines.size());
                con_.printf("     pins: %s\r\n", raw.c_str());      /* show file contents  */
                break;
            }
        }
        if (feof(file_test))
        {
            con_.print("error: did not find 'PINS' line\r\n");
            result = 1;         /* error    */
        }
        if (result == 1) break;          /* break on error   */

        /* process 'PINS'   */
        while (!feof(file_test))
        {
            if (fgets(buffer, sizeof(buffer), file_test) == nullptr) buffer[0] = '\0';
            if (feof(file_test)) break;

            strip_eol(buffer);

            if (!store_line(buffer, test))
            {
                result = 1;
                break;              /* break on error   */
            }

            dos_strupr(buffer);
            con_.printf("     pins: %s\r\n", buffer);             /* show file contents  */
            if (strlen(buffer) == 0) break;           /* blank line ends PINS */

            if ((strlen(buffer) + 1) >= MAX_STRING)
            {
                con_.print("error: line is too long\r\n");
                result = 1;
                break;
            }
            PinColumn column;
            column.source_text = buffer;

            int scanned = sscanf(buffer, " %u %c %80s", &scanned_column, &dir_character, string);   /* MAX_STRING   */
            /* Q25 fix (2026-11-08): tester.c never checked the sscanf result -
               on a malformed line the previous column's values were silently
               reused and a wrong test could load. Reject the line instead. */
            if (scanned != 3)
            {
                con_.printf("error: expected 'COLUMN DIRECTION LOCATION' (ex: %u I AA2): %s\r\n", test.pin_count() + 1, buffer);
                result = 1;
                break;
            }
            if (scanned_column != (test.pin_count() + 1))
            {
                con_.printf("error: expected column %d: %s\r\n", test.pin_count() + 1, buffer);
                result = 1;
                break;
            }
            if (test.pin_count() >= PinMap::FINGERS)
            {
                con_.print("error: too many columns\r\n");
                result = 1;
                break;
            }
            if ((dir_character != 'I') && (dir_character != 'O') && (dir_character != 'P'))
            {
                con_.print("error: expected 'I' (input) or 'O' (output) or 'P' (open drain output + pullup)\r\n");
                result = 1;
                break;
            }
            if (strlen(string) < 3)
            {
                con_.print("error: expected pin location (ex: BV2)\r\n");
                result = 1;
                break;
            }

            /* get pin location */
            /* process SLOT */
            character = string[0];
            if ((character != 'A') && (character != 'B'))
            {
                con_.print("error: expected SLOT 'A' or 'B'\r\n");
                result = 1;
                break;
            }
            pin_slot    = character - 'A';
            column.slot = character;

            character = string[1];
            const char *ptr = strchr(PinMap::ROW_LETTERS, character);
            if (ptr == nullptr)
            {
                con_.printf("error: expected EDGE CONNECTOR PIN: %s\r\n", PinMap::ROW_LETTERS);
                result = 1;
                break;          /* error    */
            }
            pin_row    = static_cast<unsigned>(ptr - PinMap::ROW_LETTERS);  /* row index    */
            column.row = character;

            character = string[2];
            if ((character != '1') && (character != '2'))
            {
                con_.print("error: expected EDGE CONNECTOR PIN, side 1 or 2\r\n");
                result = 1;
                break;          /* error    */
            }
            pin_side    = character - '1';
            column.side = character;

            /* calculate mapping index  */
            uTemp = PinMap::finger_index(pin_slot, pin_row, pin_side);

            offset = PinMap::bit(uTemp).offset;
            mask   = PinMap::bit(uTemp).mask;

            column.channel = uTemp;
            column.offset        = offset;
            column.mask          = mask;

            column.direction = dir_character;
            if (dir_character == 'I')           /* UUT input is tester output   */
            {
                /* setup tester output  */
                test.direction[offset] &= (~mask);
            }

            if (dir_character == 'P')           /* UUT open drain output is tester input w/pullup   */
            {
                /* setup tester pullup  */
                test.pullup[offset] |= (mask);
            }

            if (pin_used[offset] & mask)    /* already used?    */
            {
                con_.print("error: PIN is already used\r\n");
                con_.printf("column %u is not a unique pin (another column uses it)\r\n", test.pin_count() + 1);
                result = 1;
                break;          /* error    */
            }
            pin_used[offset] |= mask;   /* mark as used */

            test.pins.push_back(column);
        }
        if (feof(file_test))
        {
            con_.print("error: did not find blank line following 'PINS'");
            result = 1;         /* error    */
            break;
        }
        if (test.pin_count() == 0)
        {
            con_.print("error: no PINS columns\r\n");
            result = 1;
            break;
        }

        /* process direction line   */
        while (!feof(file_test))
        {
            if (fgets(buffer, sizeof(buffer), file_test) == nullptr) buffer[0] = '\0';
            if (feof(file_test)) break;

            dos_strupr(buffer);
            strip_eol(buffer);

            if (!store_line(buffer, test))
            {
                result = 1;
                break;              /* break on error   */
            }
            test.source_line_direction = static_cast<unsigned>(test.source_lines.size() - 1);

            con_.printf("direction: %s\r\n", buffer);         /* show file contents  */
            length = static_cast<unsigned>(strlen(buffer));
            if (length != test.pin_count())
            {
                con_.printf("expected 'direction' (%d columns of 'I' or 'O' or 'P')\r\n", test.pin_count());
                result = 1;     /* error    */
                break;
            }
            for (i = 0; i < length; i++)
            {
                offset = test.pins[i].offset;
                mask   = test.pins[i].mask;
                character = buffer[i];
                if (test.direction[offset] & mask)
                {
                    dir_character = 'O';    /* tester input; UUT output */
                    if (test.pullup[offset] & mask)
                    {
                        dir_character = 'P';    /* tester input w/pullup; UUT output    */
                    }
                }
                else
                {
                    dir_character = 'I';    /* tester output; UUT input */
                }
                if (character != dir_character)
                {
                    con_.print("error: direction did not match PIN line\r\n");
                    result = 1;
                    break;
                }

                if (character == 'I')
                {
                    /* UUT is an input                  */
                    number_UUT_inputs++;
                }
                else if ((character == 'O') || (character == 'P'))
                {
                    /* UUT is an output                 */
                    number_UUT_outputs++;
                }
                else
                {
                    con_.print("error: expected 'I' or 'O' or 'P' for pin direction\r\n");
                    result = 1;     /* error    */
                    break;
                }
            }
            strcpy(previous, buffer);     /* use direction line (correct length)    */
            break;
        }
        if (result) break;      /* break on error   */

        /* process test steps */

        while (!feof(file_test))
        {
            if (fgets(buffer, sizeof(buffer), file_test) == nullptr) buffer[0] = '\0';
            if (feof(file_test)) break;

            strip_eol(buffer);

            if (!store_line(buffer, test))
            {
                result = 1;
                break;              /* break on error   */
            }
            pending_source_line = static_cast<unsigned>(test.source_lines.size() - 1);

            if ((buffer[0] == ';') || (buffer[0] == 0))
            {
                con_.printf("  comment: %s\r\n", buffer);    /* show file contents  */
                continue;
            }

            if (strcmp("END", buffer) == 0)
            {
                con_.printf("      end: %s\r\n", buffer);    /* show file contents  */
                break;
            }
            else
            {
                con_.printf("test %4u: %s\r\n", test.step_count() + 1, buffer);  /* show file contents  */
            }
            length = static_cast<unsigned>(strlen(buffer));
            if (length > test.pin_count())
            {
                con_.print("'test step' is too long\r\n");
                con_.printf("expected 'test step' (%d columns of '0','1','X', or ' ')\r\n", test.pin_count());
                result = 1;     /* error    */
                break;
            }
            if (length < test.pin_count())
            {
                if (test.step_count() == 0)
                {
                    con_.print("error: the first 'test step' is too short\r\n");
                    con_.print("error: it must set EVERY column\r\n");
                    con_.printf("expected 'test step' (%d columns of '0','1','X', or ' ')\r\n", test.pin_count());
                    result = 1;     /* error    */
                    break;
                }
                while (strlen(buffer) < test.pin_count()) strcat(buffer, " ");
                length = static_cast<unsigned>(strlen(buffer));
            }
            if (test.step_count() >= ModuleTest::MAX_STEPS)
            {
                con_.printf("error: too many test steps: %u\r\n", test.step_count());
                result = 1;
                break;      /* error    */
            }
            /* initial the test step entry  */
            /* a '.TST' line is literally one vector, so the parser fills Step::vector directly */
            Step step;
            step.source_line = pending_source_line;
            for (i = 0; i < 5; i++)
            {
                step.vector.dont_care[i] = 0x0000;
                step.vector.levels[i]  = 0x0000;
            }

            /* decode the test step */
            for (i = 0; i < length; i++)
            {
                character = buffer[i];
                if (character == ' ')
                {
                    buffer[i] = previous[i];    /* use previous value   */
                }

                character = buffer[i];
                previous[i] = character;        /* store in previous    */

                offset = test.pins[i].offset;
                mask   = test.pins[i].mask;

                if (character == '0')
                {
                    step.vector.levels[offset] &= ~mask;
                }
                else if (character == '1')
                {
                    step.vector.levels[offset] |= mask;
                }
                else if (character == 'X')
                {
                    step.vector.dont_care[offset] |= mask;
                }
                else
                {
                    con_.printf("error: unexpect character: 0x%02X %c\r\n", character, character);
                    con_.print("error: expected '0', '1', or 'X' for test step\r\n");
                    result = 1;     /* error    */
                    break;
                }
            }
            // tester.c counted the step even when the decode loop failed; the
            // error path below discards the whole test anyway.
            test.steps.push_back(step);
        }
        if (result) break;      /* break on error   */
        if (feof(file_test))
        {
            con_.print("error: did not find 'END' following 'test steps'\r\n");
            result = 1;         /* error    */
        }
        if (test.step_count() == 0)
        {
            con_.print("error: no TEST STEPs\r\n");
            result = 1;
        }
        if (result) break;      /* break on error   */

        con_.print("\r\n");
        con_.print("\r\n");
        con_.print("summary\r\n");
        con_.print("\r\n");
        for (i = 0; i < test.pin_count(); i++)
        {
            con_.printf("column %2u: offset %u, mask 0x%04X\r\n",
                        i + 1,
                        test.pins[i].offset,
                        test.pins[i].mask);
        }
        con_.print("\r\n");
        con_.print("direction bits (1=input)\r\n");
        con_.printf("   0x%04X 0x%04X 0x%04X 0x%04X 0x%04X\r\n",
                    test.direction[0],
                    test.direction[1],
                    test.direction[2],
                    test.direction[3],
                    test.direction[4]);
        con_.print("\r\n");
        con_.print("pullup bits (1=pullup)\r\n");
        con_.printf("   0x%04X 0x%04X 0x%04X 0x%04X 0x%04X\r\n",
                    test.pullup[0],
                    test.pullup[1],
                    test.pullup[2],
                    test.pullup[3],
                    test.pullup[4]);
        con_.print("\r\n");
        con_.print("test step    out_data                     dont care\r\n");
        for (i = 0; i < test.step_count(); i++)
        {
            con_.printf("%4u:", i + 1);
            uTemp = 0;
            for (j = 0; j < 5; j++)
            {
                con_.printf(" 0x%04X", test.steps[i].vector.levels[j]);
                uTemp |= test.steps[i].vector.dont_care[j];
            }
            if (uTemp)
            {
                con_.print(" ");
                for (j = 0; j < 5; j++)
                {
                    con_.printf(" 0x%04X", test.steps[i].vector.dont_care[j]);
                }
            }
            con_.print("\r\n");
        }

        /* print stats  */
        con_.print("\r\n");
        con_.print("PINs used (in edge connector order) (G=ground,P=power)\r\n");
        con_.print("SLOT   ");
        for (i = 0; i < PinMap::FINGERS; i++)
        {
            con_.printf("%c", (i / 36) + 'A');
        }
        con_.print("\r\n");
        con_.print("LETTER ");
        for (i = 0; i < PinMap::FINGERS; i++)
        {
            con_.printf("%c", PinMap::ROW_LETTERS[i % 18]);
        }
        con_.print("\r\n");
        con_.print("SIDE   ");
        for (i = 0; i < PinMap::FINGERS; i++)
        {
            con_.printf("%u", 1 + ((i / 18) % 2));
        }
        con_.print("\r\n");
        con_.print("USAGE  ");
        for (i = 0; i < PinMap::FINGERS; i++)
        {
            offset = PinMap::bit(i).offset;
            mask   = PinMap::bit(i).mask;
            if ((i == PinMap::CH_GROUND_AT1) ||
                (i == PinMap::CH_GROUND_AC2) ||
                (i == PinMap::CH_GROUND_BT1) ||
                (i == PinMap::CH_GROUND_BC2))
            {
                con_.print("G");
            }
            else if ((i == PinMap::CH_POWER_AA2) ||
                     (i == PinMap::CH_POWER_BA2))
            {
                con_.print("P");
            }
            else if (pin_used[offset] & mask)
            {
                if (test.direction[offset] & mask)
                {
                    if (test.pullup[offset] & mask)
                    {
                        con_.print("P");
                    }
                    else
                    {
                        con_.print("O");
                    }
                }
                else
                {
                    con_.print("I");
                }
            }
            else
            {
                con_.print(" ");
            }
        }
        con_.print("\r\n");

        ::printf("\r\n");       /* tester.c: stdout only, not in the log */
        con_.printf("UUT inputs:  %2u\r\n", number_UUT_inputs);
        con_.printf("UUT outputs: %2u\r\n", number_UUT_outputs);

        con_.printf("pins used:   %2u\r\n", test.pin_count());
        con_.printf(" not used:   %2u\r\n", 66 - test.pin_count());
        con_.printf("%4u 'test steps'\r\n", test.step_count());
        con_.printf("%4u lines\r\n", static_cast<unsigned>(test.source_lines.size()));

        con_.printf("\r\n");

        for (i = 0; i < test.source_line_pins; i++)
        {
            con_.printf("%s\r\n", test.source_lines[i].c_str());
        }

        result = 0;     /* good file    */
        break;
    }
    if (result)     /* failed?  */
    {
        test.clear();
    }
    return result;
}
