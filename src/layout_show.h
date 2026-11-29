/*
 * layout_show.h
 * Prints the program and the four memory segments. Printing is the only
 * thing we use the C library for (printf).
 */
#ifndef LAYOUT_SHOW_H
#define LAYOUT_SHOW_H

#include "layout_run.h"

/* The program in binary, as it sits in the executable before loading. */
void show_program(void);

/* The four segments: stack, heap, data, text (top of RAM first).
 * prev can be NULL. Words that changed since prev get a "*". */
void show_snapshot(const Run *run, const Snapshot *snap, const Snapshot *prev);

/* The instructions that ran between two snapshots, one line each. */
void show_steps(const Run *run, int from, int to);

/* factorial(1) = 1, factorial(2) = 2, ... in the order they returned */
void show_returns(const Run *run);

/* Helpers that gen_report.c uses too */
void stack_note(Text *t, const Snapshot *snap, int addr);   /* "k = 4 (argument)" */
int frame_k(const Snapshot *snap, int addr);   /* k of the frame that starts at addr, or -1 */

#endif
