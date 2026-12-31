/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Reset vector */

    .section .text._start, "ax"
    .globl  _start
    .type   _start, @function
_start:
    .option push
    .option norvc
    j       _init
    .option pop
    .size   _start, .-_start
