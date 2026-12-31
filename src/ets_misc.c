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

void ets_set_user_start(uint32_t start)
{
    REG_WRITE(G_USER_START_ADDR, start);
}

uint32_t ets_get_secure_boot_version(void)
{
    return *(const uint8_t *)G_SECURE_BOOT_VER_ADDR;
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

bool ets_loader_is_direct_boot_jump(const uint32_t *magic)
{
    return magic[0] == 0xAEDB041Du && magic[1] == 0xAEDB041Du;
}

void ets_clk_assist_debug_clock_enable(void)
{
    REG_SET_BIT(0x600960FCu, 1u);
    REG_SET_BIT(0x600960FCu, 2u);
    REG_CLR_BIT(0x600960FCu, 2u);
}

int ets_common_command(const uint32_t *cmd)
{
    uint32_t local_cmd[2];
    memcpy(local_cmd, cmd, sizeof(local_cmd));
    uint32_t autoload = Cache_Suspend_ICache();
    int ret = SPI_Common_Command(local_cmd);
    Cache_Enable_ICache(autoload);
    return ret;
}

int ets_uart_download(uint32_t baud)
{
    if (ets_efuse_download_modes_disabled()) {
        return 1;
    }
    if (ets_efuse_security_download_modes_enabled()) {
        return UartSecureDwnLdProc((void *)0x40847A78u, 0x2000u) != 0;
    }
    return UartDwnLdProc((void *)0x40847A78u, 0x2000u, baud) != 0;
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

void systimer_hal_on_apb_freq_update(void *hal, uint32_t apb_ticks_per_us)
{
    (void)hal;
    (void)apb_ticks_per_us;
}

typedef struct {
    volatile uint32_t *dev;
    uint64_t (*us_to_ticks)(uint64_t ticks);
    uint64_t (*ticks_to_us)(uint64_t us);
} systimer_hal_context_t;

typedef struct {
    uint64_t (*us_to_ticks)(uint64_t ticks);
    uint64_t (*ticks_to_us)(uint64_t us);
} systimer_tick_rate_ops_t;

void systimer_hal_set_tick_rate_ops(systimer_hal_context_t *hal, const systimer_tick_rate_ops_t *ops)
{
    hal->us_to_ticks = ops->us_to_ticks;
    hal->ticks_to_us = ops->ticks_to_us;
}

uint64_t systimer_hal_get_time(systimer_hal_context_t *hal, uint32_t counter_id)
{
    return hal->us_to_ticks(systimer_hal_get_counter_value(hal, counter_id));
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

void systimer_hal_enable_alarm_int(systimer_hal_context_t *hal, uint32_t alarm_id)
{
    hal->dev[25] |= (1u << alarm_id);
}

typedef struct {
    uint32_t inst;
    volatile uint32_t *regs;
} wdt_hal_context_t;

bool wdt_hal_is_enabled(const wdt_hal_context_t *hal)
{
    if (hal->inst == 0u) {
        return (hal->regs[0] >> 31) != 0u;
    }
    return (hal->regs[18] >> 31) != 0u;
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

bool digest_matches(const void *a, const void *b)
{
    if (!a) {
        return false;
    }
    uint8_t buf_a[32];
    uint8_t buf_b[32];
    memcpy(buf_a, a, 32u);
    memcpy(buf_b, b, 32u);
    return memcmp(buf_a, buf_b, 32u) == 0;
}

void check_cond_direct_boot(void) __asm__("check_condCOUNTER.4694");

// covered: 0x400041AA check_condCOUNTER.4694 as check_cond_direct_boot
__attribute__((noinline)) void check_cond_direct_boot(void)
{
    if (ets_efuse_secure_boot_enabled() || ets_efuse_direct_boot_mode_disabled()) {
        software_reset();
    }
}

void ets_run_direct_boot(void)
{
    ROM_Direct_Boot_Cache_Init();
    if (ROM_Direct_Boot_MMU_Init() != 0) {
        ets_printf("%s %u \n", "ets_loader.c", 250);
        for (;;) {
        }
    }
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    ((void (*)(void))DIRECT_BOOT_ENTRY_ADDR)();
    ets_printf("Direct boot returned");
    uart_tx_flush(UartDev.buff_uart_no);
    ets_ops_table_ptr->delay_us(200u);
    software_reset();
    for (;;) {
    }
}
