/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "ets_intr.h"
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"
#include "uart_dev.h"

/* As in ESP-IDF's riscv/csr.h: the old value is read into a register even if unused. */
#define RV_SET_CSR(reg, mask) ({                                                   \
        uint32_t old_value;                                                        \
        __asm__ volatile ("csrrs %0, " #reg ", %1" : "=r"(old_value) : "rK"(mask)); \
        old_value;                                                                 \
    })

typedef struct {
    void (*handler)(void *event);
    void *queue;
    uint8_t qlen;
    uint8_t put;
    uint8_t get;
    uint8_t cnt;
    uint32_t mask;
} ets_task_t;

/* Defined here so that GCC addresses them through section anchors, as the ROM does. */
uint32_t ets_readySet_;
ets_task_t l_taskCB[32];
void (*ets_idle_cb)(void *arg);
void *ets_idle_arg;

/*
 * Power-glitch counter check. The compiler cloned it per caller, so the ROM
 * symbols carry numeric suffixes.
 */
void check_cond_boot_mode(void) __asm__("check_condCOUNTER.6031");
void check_cond_spi_slave(void) __asm__("check_condCOUNTER.6035");
void check_cond_main_download(void) __asm__("check_condCOUNTER.6045");
void check_cond_main_secure(void) __asm__("check_condCOUNTER.6024");
void check_cond_exception(void) __asm__("check_condCOUNTER.2743");

// covered: 0x400022F2 check_condCOUNTER.6031 as check_cond_boot_mode
__attribute__((noinline)) void check_cond_boot_mode(void)
{
    if (ets_efuse_download_modes_disabled()) {
        software_reset();
    }
}

// covered: 0x40002326 check_condCOUNTER.6035 as check_cond_spi_slave
__attribute__((noinline)) void check_cond_spi_slave(void)
{
    if (ets_efuse_security_download_modes_enabled()) {
        software_reset();
    }
}

// covered: 0x40002340 check_condCOUNTER.6045 as check_cond_main_download
__attribute__((noinline)) void check_cond_main_download(void)
{
    if (ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled()) {
        software_reset();
    }
}

// covered: 0x400023FE check_condCOUNTER.6024 as check_cond_main_secure
__attribute__((noinline)) void check_cond_main_secure(void)
{
    if (ets_efuse_secure_boot_enabled()) {
        if (ets_efuse_security_download_modes_enabled() || (REG_READ(GPIO_STRAP_REG) & 8u) != 0u) {
            software_reset();
        }
    }
}

// covered: 0x40011528 check_condCOUNTER.2743 as check_cond_exception
__attribute__((noinline)) void check_cond_exception(void)
{
    if (ets_efuse_jtag_disabled()) {
        software_reset();
    }
}

/* Prints the panic report, or arms a breakpoint on the faulting address if a debugger is attached. */
uint32_t *ets_fatal_exception_handler(uint32_t *frame, uint32_t cause)
{
    static const char *const exc_cause_table[] = {
     "Instruction address misaligned", "Instruction access fault", "Illegal instruction",
        "Breakpoint", "Load address misaligned", "Load access fault", "Store/AMO address misaligned",
        "Store/AMO access fault", "Environment call from U-mode", "Environment call from S-mode",
        "Reserved", "Environment call from M-mode", "Instruction page fault", "Load page fault",
        "Reserved", "Store/AMO page fault", "Reserved",
    };
    static const char *const sdesc[] = {
     "PC", "RA", "SP", "GP", "TP", "T0", "T1", "T2", "S0", "S1", "A0", "A1", "A2", "A3", "A4", "A5",
        "A6", "A7", "S2", "S3", "S4", "S5", "S6", "S7", "S8", "S9", "S10", "S11", "T3", "T4", "T5",
        "T6", "MSTATUS", "MCAUSE", "MTVAL", "INTLEVEL",
    };
    uint32_t core_id;

    __asm__ volatile ("csrr %0, mhartid" : "=r"(core_id));
    if (ets_efuse_jtag_disabled()) {
        ets_printf("Guru Meditation Error: Core %d panic'ed\n", core_id);
        for (;;) {
        }
    }
    check_cond_exception();
    check_cond_exception();
    check_cond_exception();
    check_cond_exception();
    check_cond_exception();
    check_cond_exception();
    check_cond_exception();

    if (REG_READ(ASSIST_DEBUG_DEBUG_MODE_REG) & ASSIST_DEBUG_DEBUG_MODULE_ACTIVE) {
        __asm__ volatile ("csrwi tselect, 0");
        RV_SET_CSR(tcontrol, TCONTROL_MTE);
        RV_SET_CSR(tdata1, TDATA1_MACHINE | TDATA1_USER | TDATA1_EXECUTE);
        __asm__ volatile ("csrw tdata2, %0" :: "r"(frame[0]));
        return frame;
    }

    const char *desc = cause <= 16 ? exc_cause_table[cause] : "Unknown";
    ets_printf("Guru Meditation Error: Core %d panic'ed (%s)\n", core_id, desc);
    ets_printf("Core %d register dump:\n", core_id);
    for (int i = 0; i < 36; i++) {
        if (sdesc[i][0] != 0) {
            ets_printf((i + 1) % 4 ? "%-8s: 0x%08x  " : "%-8s: 0x%08x\n", sdesc[i], frame[i]);
        }
    }
    ets_printf("\n\nStack memory:\n");
    uint32_t sp = frame[2];
    for (int i = 0; i < 1024; i += 32) {
        ets_printf("%08x: ", sp + i);
        const uint32_t *words = (const uint32_t *)(sp + i);
        for (int x = 0; x < 8; x++) {
            ets_printf("0x%08x%c", words[x], x == 7 ? '\n' : ' ');
        }
    }
    ets_printf("\n");
    for (;;) {
    }
}

void ets_set_user_start(uint32_t start)
{
    REG_WRITE(G_USER_START_ADDR, start);
}

uint32_t ets_clk_get_xtal_freq(void)
{
    uint32_t mhz = (REG_READ(PCR_SYSCLK_FREQ_QUERY_REG) >> 24) & 0x7Fu;
    return mhz * 1000000u;
}

void ets_clock_init(void)
{
    ets_update_cpu_frequency(ets_clk_get_cpu_freq() / 1000000u);
}

uint32_t roundup2(uint32_t size, uint32_t align)
{
    uint32_t mask = align - 1u;
    return (size + mask) & ~mask;
}

bool ets_spi_download_disabled(void)
{
    return ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled();
}

void ets_clk_assist_debug_clock_enable(void)
{
    REG_SET_BIT(PCR_ASSIST_CONF_REG, 1u);
    REG_SET_BIT(PCR_ASSIST_CONF_REG, 2u);
    REG_CLR_BIT(PCR_ASSIST_CONF_REG, 2u);
}

int ets_uart_download(uint32_t *entry)
{
    if (ets_efuse_download_modes_disabled()) {
        return 1;
    }
    if (!ets_efuse_security_download_modes_enabled()) {
        return UartDwnLdProc((void *)G_UART_DWNLD_BUF_ADDR, 0x2000u, entry) != 0;
    }
    return UartSecureDwnLdProc((void *)G_UART_DWNLD_BUF_ADDR, 0x2000u) != 0;
}

void esp_rom_newlib_init_common_mutexes(void **lock_common, void **lock_common_recursive)
{
    common_recursive_mutex = *lock_common;
    common_mutex = *lock_common_recursive;
}

uint32_t multofup(uint32_t size, uint32_t align)
{
    uint32_t up = align - 1u;
    up += size;
    return up / align;
}

void print_hash(const char *label, const uint8_t *hash)
{
    ets_printf("%s: ", label);
    for (int i = 0; i < 32; i++) {
        ets_printf("%02x", hash[i]);
    }
    ets_printf("\n");
}

int detect_uart_usb_spi_sdio_boot_mode(void)
{
    int mode;

    uart_tx_wait_idle(0u);
    check_cond_boot_mode();
    check_cond_boot_mode();
    check_cond_boot_mode();
    check_cond_boot_mode();
    check_cond_boot_mode();
    check_cond_boot_mode();
    check_cond_boot_mode();
    ets_isr_unmask(32u);
    for (;;) {
        mode = UartConnCheck(0u);
        if (mode != 0) {
            break;
        }
        if (!ets_efuse_usb_download_mode_disabled(3u)) {
            mode = UartConnCheck(3u);
            if (mode != 0) {
                break;
            }
        }
        if (!ets_spi_download_disabled()) {
            mode = spi_slave_rom_check_conn();
            check_cond_spi_slave();
            check_cond_spi_slave();
            check_cond_spi_slave();
            check_cond_spi_slave();
            check_cond_spi_slave();
            check_cond_spi_slave();
            check_cond_spi_slave();
            if (mode != 0) {
                break;
            }
        }
    }
    ets_isr_mask(32u);
    return mode;
}

void ets_run(void)
{
    for (;;) {
        for (;;) {
            ets_intr_lock();
            uint32_t p = ets_readySet_;
            uint32_t prio = (uint8_t)(32u - (uint32_t)__builtin_clz(p));
            if (prio == 0u) {
                break;
            }
            ets_task_t *t = &l_taskCB[prio - 1u];
            uint8_t get = t->get;
            void *event = (uint8_t *)t->queue + (get * 8u);
            get++;
            t->get = get;
            if (t->qlen == get) {
                t->get = 0u;
            }
            uint8_t cnt = (uint8_t)(t->cnt - 1u);
            t->cnt = cnt;
            if (cnt == 0u) {
                ets_readySet_ = p & ~t->mask;
            }
            ets_intr_unlock();
            t->handler(event);
        }
        if (ets_idle_cb) {
            ets_idle_cb(ets_idle_arg);
        }
        ets_waiti0();
    }
}

void fatal_handlers_attach(void)
{
}

int pthread_setcancelstate(int state, int *oldstate)
{
    (void)state;
    (void)oldstate;
    return 0;
}

void copy_to_hardware(volatile uint32_t *dst, const void *src, uint32_t words)
{
    if (((uintptr_t)src & 3u) == 0u) {
        memcpy((void *)dst, src, words << 2);
        return;
    }
    const uint8_t *p = (const uint8_t *)src;
    uint32_t off = 0u;
    /* As in the ROM: no words == 0 check on the unaligned path, so it would overrun */
    do {
        uint32_t word;
        memcpy(&word, p + off, 4u);
        *(volatile uint32_t *)(off + (uintptr_t)dst) = word;
        off += 4u;
    } while (off != (words << 2));
}
