// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
// License: see LICENSE in the flipchiptester repo root. Created 2026-10-29; change history: git.
// Based on hardware designs and documentation by Vincent Slyngstad, so-much-stuff.com.
// TestRunner: the step engine of run_a_test()/output_load_test() from
// tester.c - drives one step, compares, keeps per-pin history and the
// failure-mode matrix, prints the reports.  Key handling lives in RunMenu.
// Vocabulary (run, step, vector, result): ../../../organization/glossary.md
#pragma once

#include "mcp23s17.h"
#include "module_test.h"

#include <string>

class Console;
class TesterHw;

// Modes of a run (how the runner advances between steps).
enum class RunMode
{
    Unknown = 0,
    SingleStep,
    Backup,
    Toggle,
    RunOnce,
    Go,
    StopOnFail,
    StopOnFailNoPrint,
    Scope,
    Quit,
};

class TestRunner
{
public:
    /* failure-mode matrix bits: pin i failed while pin j was lo/hi */
    static constexpr unsigned FAILURE_MODE_MASK_I_LO_J_LO = (1 << 0);
    static constexpr unsigned FAILURE_MODE_MASK_I_LO_J_HI = (1 << 1);
    static constexpr unsigned FAILURE_MODE_MASK_I_HI_J_LO = (1 << 2);
    static constexpr unsigned FAILURE_MODE_MASK_I_HI_J_HI = (1 << 3);

    TestRunner(TesterHw &hw, ModuleTest &test, Console &con);

    // Resolve a step to the vector the tester applies in one cycle
    // (glossary: step -> vector).  For '.TST' this is the identity; with
    // FctestReader it becomes persisted drive state + this step's checks.
    const Vector &resolve(const Step &step) const { return step.vector; }

    /* ---- one run = all steps; one step = resolve, drive, sample, compare ---- */
    void begin();                                   // reset history, stats, failure modes
    bool execute_step(unsigned trigger);            // returns error_flag of this step
    bool is_last_step() const;
    void finish_run();                              // count pass/fail for the completed run
    void advance(RunMode &mode, int &toggle_value); // select next step (with wrap fixup)

    unsigned      step() const                { return step_; }
    bool          error() const               { return error_flag_; }
    int           failed_steps_in_run() const { return failed_steps_in_run_; }
    unsigned long runs() const                { return runs_; }
    unsigned long runs_passed() const         { return runs_passed_; }
    unsigned long runs_failed() const         { return runs_failed_; }

    /* ---- reports ---- */
    void print_pin_heading();
    void print_direction_heading();
    void print_pin_and_direction_heading();
    void print_step_report(bool single_step, bool comment_flag);    // after execute_step()
    void print_scope_char();                        // 'F'/'p' with 79 column wrap
    void print_run_result();                       // "test N: pass/FAIL" block
    void print_summary();                           // end of run_a_test()
    void print_pins();                              // 'P': pins that failed/changed, toggles "all"
    void print_mapping();                           // 'M'
    void print_registers();                         // 'R'
    void print_diagnostics();                       // 'D': always-low / always-high pins
    void print_failure_analysis();                  // 'A'

    /* ---- menu 5 ---- */
    void output_load_test();

private:
    TesterHw   &hw_;
    ModuleTest &test_;
    Console    &con_;

    std::string blank_string_;
    std::string input_string_;
    std::string error_string_;
    std::string change_string_;
    std::string run_fail_string_;
    std::string all_runs_fail_string_;
    std::string lo_string_;
    std::string hi_string_;
    std::string rising_string_;
    std::string falling_string_;

    unsigned long runs_        = 0;
    unsigned long runs_passed_ = 0;
    unsigned long runs_failed_ = 0;
    unsigned      scope_cols_left_ = 79;

    unsigned step_                = 0;
    int      failed_steps_in_run_ = 0;
    bool     first_flag_          = true;
    bool     error_flag_          = false;
    bool     all_pins_flag_       = false;

    Regs80 data_out_{};
    Regs80 data_in_{};
    Regs80 data_in_old_{};
};
