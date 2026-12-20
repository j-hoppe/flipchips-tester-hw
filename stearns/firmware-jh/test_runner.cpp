// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-30; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
#include "test_runner.h"

#include "console.h"
#include "pin_map.h"
#include "module_test.h"
#include "tester_hw.h"

TestRunner::TestRunner(TesterHw &hw, ModuleTest &test, Console &con)
    : hw_(hw), test_(test), con_(con)
{
}

/* ------------------------------------------------------------- headings */

void TestRunner::print_pin_heading()
{
    con_.print("SLOT      ");
    for (const PinColumn &c : test_.pins) con_.printf("%c", c.slot);
    con_.print("\r\n");

    con_.print("LETTER    ");
    for (const PinColumn &c : test_.pins) con_.printf("%c", c.row);
    con_.print("\r\n");

    con_.print("SIDE      ");
    for (const PinColumn &c : test_.pins) con_.printf("%c", c.side);
    con_.print("\r\n");
}

void TestRunner::print_direction_heading()
{
    con_.print("DIRECTION ");
    for (const PinColumn &c : test_.pins) con_.printf("%c", c.direction);
    con_.print("\r\n");
}

void TestRunner::print_pin_and_direction_heading()
{
    print_pin_heading();
    print_direction_heading();
}

/* ----------------------------------------------------------- step engine */

void TestRunner::begin()
{
    blank_string_.assign(test_.pin_count(), ' ');
    all_runs_fail_string_ = blank_string_;
    lo_string_       = blank_string_;
    hi_string_       = blank_string_;
    rising_string_   = blank_string_;
    falling_string_  = blank_string_;
    run_fail_string_ = blank_string_;
    input_string_    = blank_string_;
    error_string_    = blank_string_;
    change_string_   = blank_string_;
    for (PinColumn &c : test_.pins) c.failure_mode.fill(0);

    runs_  = 0UL;
    runs_passed_ = 0UL;
    runs_failed_ = 0UL;
    first_flag_ = true;     /* first time   */
    scope_cols_left_ = 79;
    step_ = 0;
    failed_steps_in_run_ = 0;
    error_flag_ = false;
    all_pins_flag_ = false;
}

bool TestRunner::execute_step(unsigned trigger)
{
    const unsigned n = test_.pin_count();

    if (step_ == 0)
    {
        failed_steps_in_run_  = 0;
        run_fail_string_ = blank_string_;
        hw_.set_directions(test_.direction);
        hw_.set_pullups(test_.pullup);
    }

    /* do one step of a test    */
    all_pins_flag_ = false;
    const Vector &vec = resolve(test_.steps[step_]);
    data_out_ = vec.levels;
    if ((step_ + 1) == trigger) PinMap::stage_channel(PinMap::CH_LED_RED2, true, data_out_);
    hw_.drive(data_out_);
    hw_.sample(data_in_);
    if (first_flag_)
    {
        data_in_old_ = data_in_;
        first_flag_ = false;
    }

    /* process the test columns     */
    error_string_  = blank_string_;
    input_string_  = blank_string_;
    change_string_ = blank_string_;
    error_flag_ = false;    /* =1 if any column is failed   */
    for (unsigned i = 0; i < n; i++)
    {
        const PinColumn &col = test_.pins[i];
        unsigned offset    = col.offset;
        unsigned mask      = col.mask;
        unsigned dont_care = vec.dont_care[offset] & mask;
        unsigned expected  = data_out_[offset] & mask;
        unsigned value_now = data_in_[offset] & mask;
        unsigned value_old = data_in_old_[offset] & mask;
        if (value_now)
        {
            input_string_[i] = '1';
            hi_string_[i]    = '1';
            if (value_old == 0)
            {
                rising_string_[i] = '^';
                change_string_[i] = '1';
            }
        }
        else
        {
            input_string_[i] = '0';
            lo_string_[i]    = '0';
            if (value_old != 0)
            {
                falling_string_[i] = 'v';
                change_string_[i]  = '0';
            }
        }
        if ((dont_care) || (value_now == expected))
        {
            error_string_[i] = ' ';
        }
        else
        {
            error_flag_ = true;
            error_string_[i] = '^';
            char uut_direction;
            if (test_.direction[offset] & mask)
            {
                if (test_.pullup[offset] & mask)
                {
                    uut_direction = 'P';
                }
                else
                {
                    uut_direction = 'O';
                }
            }
            else
            {
                uut_direction = 'I';
            }
            run_fail_string_[i] = uut_direction;
            all_runs_fail_string_[i]  = uut_direction;
        }
    }
    if (error_flag_)
    {
        failed_steps_in_run_++;
        for (unsigned i = 0; i < n; i++)
        {
            if (error_string_[i] != ' ')
            {
                for (unsigned j = 0; j < n; j++)
                {
                    if (i != j)
                    {
                        unsigned failure_mode_bit;
                        if (input_string_[i] == '0')
                        {
                            if (input_string_[j] == '0')
                                failure_mode_bit = FAILURE_MODE_MASK_I_LO_J_LO;
                            else
                                failure_mode_bit = FAILURE_MODE_MASK_I_LO_J_HI;
                        }
                        else
                        {
                            if (input_string_[j] == '0')
                                failure_mode_bit = FAILURE_MODE_MASK_I_HI_J_LO;
                            else
                                failure_mode_bit = FAILURE_MODE_MASK_I_HI_J_HI;
                        }
                        test_.pins[i].failure_mode[j] |= static_cast<unsigned char>(failure_mode_bit);
                    }
                }
            }
        }
    }

    data_in_old_ = data_in_;
    /* done with all test columns   */
    return error_flag_;
}

bool TestRunner::is_last_step() const
{
    return step_ >= (test_.step_count() - 1);
}

void TestRunner::finish_run()
{
    runs_++;
    if (failed_steps_in_run_)
    {
        runs_failed_++;
    }
    else
    {
        runs_passed_++;
    }
}

void TestRunner::advance(RunMode &mode, int &toggle_value)
{
    /* find next step       */
    switch (mode)
    {
    default:
    case RunMode::Unknown:
    case RunMode::Quit:
        break;
    case RunMode::SingleStep:
    case RunMode::RunOnce:
    case RunMode::Go:
    case RunMode::StopOnFail:
    case RunMode::StopOnFailNoPrint:
    case RunMode::Scope:
        step_++;                /* will fixup later */
        break;

    case RunMode::Backup:
        step_--;                /* will fixup later */
        mode = RunMode::SingleStep;
        break;

    case RunMode::Toggle:
        step_ += toggle_value;  /* will fixup later */
        toggle_value = -toggle_value;
        break;
    }
    /* fixup wrap around    */
    if (step_ == test_.step_count()) step_ = 0;
    if (step_ >  test_.step_count()) step_ = test_.step_count() - 1;
}

/* --------------------------------------------------------------- reports */

void TestRunner::print_step_report(bool single_step, bool comment_flag)
{
    /* show headings if error or single stepping    */
    if (error_flag_ || single_step)
    {
        print_pin_and_direction_heading();
    }
    bool need_comment = false;
    bool need_change  = false;

    if (comment_flag)
    {
        need_comment = true;
        need_change  = true;
    }

    if (error_flag_)  need_change = true;
    if (single_step)  need_change = true;

    if (need_comment)
    {
        unsigned i;
        if (step_ == 0)
        {
            i = test_.source_line_direction + 1;
        }
        else
        {
            i = test_.steps[step_ - 1].source_line + 1;
        }
        while (i <= test_.steps[step_].source_line)
        {
            con_.printf("source:   %s\r\n", test_.source_lines[i].c_str());
            i++;
        }
    }

    if (need_change)
    {
        con_.printf("changed:  %s\r\n", change_string_.c_str());
    }

    /* print the test step results  */
    con_.printf("step %4u %s\r\n", step_ + 1, input_string_.c_str());
    if (error_flag_)     /* errors?  */
    {
        con_.printf("fail      %s\r\n", error_string_.c_str());
    }
    else if (single_step)
    {
        con_.print("okay\r\n");
    }
}

void TestRunner::print_scope_char()
{
    if (failed_steps_in_run_)
    {
        con_.print("F");
    }
    else
    {
        con_.print("p");
    }
    scope_cols_left_--;
    if (scope_cols_left_ == 0)
    {
        scope_cols_left_ = 79;
        con_.print("\r\n");
    }
}

void TestRunner::print_run_result()
{
    con_.print("\r\n");
    con_.printf("test %lu: ", runs_);
    if (failed_steps_in_run_)
    {
        con_.printf("*** FAIL *************************** %u steps failed", failed_steps_in_run_);
    }
    else
    {
        con_.print("pass ");
    }
    con_.print("\r\n");
    con_.print("\r\n");
    print_pin_and_direction_heading();
    con_.printf("this fail %s\r\n", run_fail_string_.c_str());
    con_.printf("all fails %s\r\n", all_runs_fail_string_.c_str());
    con_.printf("was hi    %s\r\n", hi_string_.c_str());
    con_.printf("rising    %s\r\n", rising_string_.c_str());
    con_.printf("falling   %s\r\n", falling_string_.c_str());
    con_.printf("was lo    %s\r\n", lo_string_.c_str());
    con_.print("\r\n");
    con_.printf(" total fails %lu, total passes %lu\r\n", runs_failed_, runs_passed_);
    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("\r\n");
}

void TestRunner::print_summary()
{
    con_.print("\r\n");
    con_.print("\r\n");

    print_pin_and_direction_heading();
    con_.printf("all fails %s\r\n", all_runs_fail_string_.c_str());
    con_.printf("was lo    %s\r\n", lo_string_.c_str());
    con_.printf("falling   %s\r\n", falling_string_.c_str());
    con_.printf("rising    %s\r\n", rising_string_.c_str());
    con_.printf("was hi    %s\r\n", hi_string_.c_str());
    con_.print("\r\n");
    con_.printf(" total fails %lu, total passes %lu\r\n", runs_failed_, runs_passed_);
    con_.print("\r\n");
    con_.print("\r\n");
}

void TestRunner::print_pins()
{
    for (unsigned i = 0; i < test_.pin_count(); i++)
    {
        if ((error_string_[i]  != ' ') ||
            (change_string_[i] != ' ') ||
            (all_pins_flag_))
        {
            con_.printf("%s\r\n", test_.pins[i].source_text.c_str());
        }
    }
    all_pins_flag_ = !all_pins_flag_;
}

void TestRunner::print_mapping()
{
    for (unsigned i = 0; i < test_.pin_count(); i++)
    {
        con_.printf("pin %2u: offset is %u; mask is 0x%04X\r\n",
                    i + 1, test_.pins[i].offset, test_.pins[i].mask);
    }
}

void TestRunner::print_registers()
{
    Regs80 reg_in;

    for (int index = 0; index < 8; index++)
    {
        uint8_t reg = Mcp23s17Bank::REG_IODIR;
        if (index == 1) reg = Mcp23s17Bank::REG_GPPU;
        if (index == 2) reg = Mcp23s17Bank::REG_OLAT;
        if (index == 3) reg = Mcp23s17Bank::REG_GPIO;
        if (index == 4) reg = Mcp23s17Bank::REG_IODIR;
        if (index == 5) reg = Mcp23s17Bank::REG_GPPU;
        if (index == 6) reg = Mcp23s17Bank::REG_OLAT;
        if (index == 7) reg = Mcp23s17Bank::REG_GPIO;
        con_.print("\r\n");
        con_.print(Mcp23s17Bank::reg_name(reg));
        con_.printf(" %02X/%02X", reg + 1, reg);
        hw_.regs().read(reg, reg_in);
        for (unsigned i = 0; i < 5; i++)
        {
            unsigned char byte0 = static_cast<unsigned char>(reg_in[i] >> 0);
            unsigned char byte1 = static_cast<unsigned char>(reg_in[i] >> 8);
            con_.printf("  %04Xh", reg_in[i]);
            if (i == 0)
            {
                con_.print(" "); con_.print_bin8(byte1);
                con_.print(" "); con_.print_bin8(byte0);
            }
        }
    }
    con_.print("\r\n");
}

void TestRunner::print_diagnostics()
{
    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("up to this point:\r\n");
    con_.print("\r\n");
    con_.print("PINS that are always low\r\n");
    bool found = false;
    for (unsigned i = 0; i < test_.pin_count(); i++)
    {
        if ((lo_string_[i]      != ' ') &&
            (falling_string_[i] == ' ') &&
            (rising_string_[i]  == ' ') &&
            (hi_string_[i]      == ' '))
        {
            found = true;
            con_.printf("%s\r\n", test_.pins[i].source_text.c_str());
        }
    }
    if (!found) con_.print("<none>\r\n");

    con_.print("\r\n");
    con_.print("PINS that are always high\r\n");
    found = false;
    for (unsigned i = 0; i < test_.pin_count(); i++)
    {
        if ((lo_string_[i]      == ' ') &&
            (falling_string_[i] == ' ') &&
            (rising_string_[i]  == ' ') &&
            (hi_string_[i]      != ' '))
        {
            found = true;
            con_.printf("%s\r\n", test_.pins[i].source_text.c_str());
        }
    }
    if (!found) con_.print("<none>\r\n");
    con_.print("\r\n");
    con_.print("\r\n");
}

void TestRunner::print_failure_analysis()
{
    const unsigned n = test_.pin_count();

    con_.print("\r\n");
    con_.print("\r\n");
    con_.print("failure mode analysis:\r\n");

    for (unsigned i = 0; i < n; i++)
    {
        if (all_runs_fail_string_[i] != ' ')
        {
            con_.print("\r\n");
            con_.printf("pin:      %s\r\n", test_.pins[i].source_text.c_str());
            print_pin_and_direction_heading();

            const auto &fm = test_.pins[i].failure_mode;

            /* Q26 fix (2026-11-08): tester.c labelled both rows of each pair
               "fails LO:"/"fails HI:". Labels now name the state of the other
               pins ("LO when 1:" = this pin fails LO; marked pins were high at
               that moment); kept at 10 columns to stay aligned under the
               SLOT/LETTER/SIDE/DIRECTION heading. */
            error_string_ = blank_string_;
            for (unsigned j = 0; j < n; j++)
                if (fm[j] & FAILURE_MODE_MASK_I_LO_J_HI) error_string_[j] = '1';
            con_.printf("LO when 1:%s\r\n", error_string_.c_str());

            error_string_ = blank_string_;
            for (unsigned j = 0; j < n; j++)
                if (fm[j] & FAILURE_MODE_MASK_I_LO_J_LO) error_string_[j] = '0';
            con_.printf("LO when 0:%s\r\n", error_string_.c_str());

            error_string_ = blank_string_;
            for (unsigned j = 0; j < n; j++)
                if (fm[j] & FAILURE_MODE_MASK_I_HI_J_HI) error_string_[j] = '1';
            con_.printf("HI when 1:%s\r\n", error_string_.c_str());

            error_string_ = blank_string_;
            for (unsigned j = 0; j < n; j++)
                if (fm[j] & FAILURE_MODE_MASK_I_HI_J_LO) error_string_[j] = '0';
            con_.printf("HI when 0:%s\r\n", error_string_.c_str());
        }
    }
    con_.print("\r\n");
    con_.print("\r\n");
}

/* ------------------------------------------------------ output load test */

void TestRunner::output_load_test()
{
    const unsigned n = test_.pin_count();
    int      key = 0;
    bool     first_flag = true;
    int      no_output_flag;
    unsigned channel = PinMap::CHANNELS;
    unsigned step = 0;
    unsigned column = 0;
    Regs80   data_out;
    Regs80   data_in;
    Regs80   data_in_old{};

    blank_string_.assign(n, ' ');

    do
    {
        /* find the next channel that is a test output          */
        unsigned i;
        for (;;)            /* will break on next output column */
        {
            no_output_flag = 0;
            channel++;
            if (channel >= PinMap::CHANNELS)
            {
                no_output_flag++;
                if (no_output_flag > 1)
                {
                    con_.print("ERROR: no outputs found\r\n");
                    break;
                }
                channel = 0;
            }
            /* see if channel is a test column      */
            for (i = 0; i < n; i++)
            {
                if (test_.pins[i].channel == channel) break;
            }
            if (i >= n) continue;                            /* not a test column?   */

            /* found a channel that is used in the test     */
            if (test_.pins[i].direction == 'I') continue; /* not an output?       */

            /* have the next output column  */
            no_output_flag = 0;
            column = i;
            break;
        }   /* for(;;)  next output column  */
        if (no_output_flag) break;      /* no outputs   */

        for (;;)        /* will break on 'N' or 'Q' */
        {
            con_.print("output is:\r\n");
            con_.printf("%s\r\n", test_.pins[column].source_text.c_str());
            con_.print("\r\n");
            con_.print(" space  toggle output\r\n");
            con_.print(" N      next output\r\n");
            con_.print(" Q      quit\r\n");
            key = con_.get_key_upper();
            if (key == ' ')
            {
                for (;;)            /* will break on changing output    */
                {
                    /* do a test step   */
                    if (step == 0)
                    {
                        hw_.set_directions(test_.direction);
                        hw_.set_pullups(test_.pullup);
                    }

                    /* do one step of a test    */
                    data_out = resolve(test_.steps[step]).levels;
                    hw_.drive(data_out);
                    hw_.sample(data_in);
                    if (first_flag)
                    {
                        data_in_old = data_in;
                        first_flag = false;
                    }

                    /* process the test columns     */
                    input_string_  = blank_string_;
                    change_string_ = blank_string_;
                    for (i = 0; i < n; i++)
                    {
                        unsigned offset    = test_.pins[i].offset;
                        unsigned mask      = test_.pins[i].mask;
                        unsigned value_now = data_in[offset] & mask;
                        unsigned value_old = data_in_old[offset] & mask;
                        if (value_now)
                        {
                            input_string_[i] = '1';
                            if (value_old == 0) change_string_[i] = '1';
                        }
                        else
                        {
                            input_string_[i] = '0';
                            if (value_old != 0) change_string_[i] = '0';
                        }
                    }
                    data_in_old = data_in;
                    /* done with all test columns   */

                    /* print the test step results  */
                    con_.printf("step %4u %s\r\n", step + 1, input_string_.c_str());
                    /* find next step       */
                    step++;
                    if (step >= test_.step_count()) step = 0;

                    if (change_string_[column] != ' ')
                    {
                        for (i = 0; i < n; i++)
                        {
                            if (i != column) change_string_[i] = ' ';
                        }
                        con_.printf("output:   %s\r\n", change_string_.c_str());
                        break;
                    }
                    if (con_.kbhit()) break;
                }   /* for (;;) break on changing output    */
            }   /* if (key == ' ')  */
            if (key == 'N') break;
            if (key == 'Q') break;
        }
    } while (key != 'Q');
    con_.print("\r\n");
    con_.print("\r\n");
}
