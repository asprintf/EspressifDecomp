/*
 * SPDX-FileCopyrightText: 2020-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-tree-dominator-opts -fno-ipa-pure-const */
/* Partly based on ESP-IDF: components/esp_system/port/arch/riscv/panic_arch.c */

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
        ETS_FAULT_RESET();
    }
}

// covered: 0x40002326 check_condCOUNTER.6035 as check_cond_spi_slave
__attribute__((noinline)) void check_cond_spi_slave(void)
{
    if (ets_efuse_security_download_modes_enabled()) {
        ETS_FAULT_RESET();
    }
}

// covered: 0x40002340 check_condCOUNTER.6045 as check_cond_main_download
__attribute__((noinline)) void check_cond_main_download(void)
{
    if (ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled()) {
        ETS_FAULT_RESET();
    }
}

// covered: 0x400023FE check_condCOUNTER.6024 as check_cond_main_secure
__attribute__((noinline)) void check_cond_main_secure(void)
{
    if (ets_efuse_secure_boot_enabled()) {
        if (ets_efuse_security_download_modes_enabled() || (REG_READ(GPIO_STRAP_REG) & 8u) != 0u) {
            ETS_FAULT_RESET();
        }
    }
}

// covered: 0x40011528 check_condCOUNTER.2743 as check_cond_exception
__attribute__((noinline)) void check_cond_exception(void)
{
    if (ets_efuse_jtag_disabled()) {
        ETS_FAULT_RESET();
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
    uint32_t sp = frame[2];
    ets_printf("\n\nStack memory:\n");
    for (uint32_t i = 0; i < 1024; i += 32) {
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

__attribute__((noinline)) void ets_clock_init(void)
{
    ets_update_cpu_frequency(ets_clk_get_cpu_freq() / 1000000u);
}

uint32_t roundup2(uint32_t size, uint32_t align)
{
    uint32_t mask = align - 1u;
    return (size + mask) & ~mask;
}

__attribute__((noinline)) bool ets_spi_download_disabled(void)
{
    return ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled();
}

__attribute__((noinline)) void ets_clk_assist_debug_clock_enable(void)
{
    REG_SET_BIT(PCR_ASSIST_CONF_REG, 1u);
    REG_SET_BIT(PCR_ASSIST_CONF_REG, 2u);
    REG_CLR_BIT(PCR_ASSIST_CONF_REG, 2u);
}

int ets_uart_download(uint32_t *entry)
{
    ETS_STATUS status;

    if (ets_efuse_download_modes_disabled()) {
        status = ETS_FAILED;
    } else if (!ets_efuse_security_download_modes_enabled()) {
        status = UartDwnLdProc(_bss_start_shared_bufs.uart_dwnld, 0x2000u, entry);
    } else {
        status = UartSecureDwnLdProc(_bss_start_shared_bufs.uart_dwnld, 0x2000u);
    }
    return status != ETS_OK;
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

__attribute__((noinline)) int detect_uart_usb_spi_sdio_boot_mode(void)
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

__attribute__((noinline)) void ets_run(void)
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

__attribute__((noinline)) void fatal_handlers_attach(void)
{
}

int pthread_setcancelstate(int state, int *oldstate)
{
    (void)state;
    (void)oldstate;
    return 0;
}

__attribute__((optimize("no-tree-ter")))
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
        *(volatile uint32_t *)((volatile uint8_t *)dst + off) = word;
        off += 4u;
    } while (off != (words << 2));
}

/* Names of the values of rtc_get_reset_reason(). */
const char *const reset_reasons[25] = {
    "SW_CLR", "POWERON", "N/A", "LP_SW_HPSYS", "N/A", "SLEEP_WAKEUP", "SDIO_HPSYS",
    "TG0_WDT_HPSYS", "TG1_WDT_HPSYS", "LP_WDT_HPSYS", "N/A", "TG0_WDT_CPU", "SW_CPU",
    "LP_WDT_CPU", "N/A", "LP_BOD_SYS", "LP_WDT_SYS", "TG1_WDT_CPU", "LP_SWDT_SYS", "N/A",
    "EFUSE_HPSYS", "USB_UART_HPSYS", "USB_JTAG_HPSYS", "POWER_GLITCH_SYS", "JTAG_CPU",
};

void (*user_code_start)(void);
void (*ets_startup_callback)(void);
uint32_t g_saved_pc;

#define BOOT_STRAP()    REG_READ(GPIO_STRAP_REG)

#define RESET_DEEP_SLEEP    5
/* One bit per reset reason that boots as usual; deep sleep runs the wake stub first. */
#define RESET_REASONS_BOOT  0x1F7BBCAu

/* The ROM's boot flow: choose the console, boot from flash or wait for a download, run the code. */
int main(void)
{
    static uint8_t uart_rx_buff[2048];
    const char *reason_name;
    const char *boot_mode;

    uint32_t reason = rtc_get_reset_reason(0);
    Cache_Mask_All();
    rtc_unhold_all_pads();
    ets_clock_init();
    uartAttach(NULL);
    Uart_Init(0);
    uart_tx_switch(0);
    ets_install_putc1(NULL);
    ets_install_putc2(NULL);

    if (!(BOOT_STRAP() & 8)) {
        ets_install_uart_printf();
        if (!ets_efuse_usb_download_mode_disabled(3)) {
            ets_install_usb_printf();
        }
    } else if (!(REG_READ(LP_AON_STORE4_REG) & LP_AON_DISABLE_ROM_LOG)) {
        bool print;
        switch (ets_efuse_get_uart_print_control()) {
        case 1:
            print = !(BOOT_STRAP() & 4);
            break;
        case 2:
            print = (BOOT_STRAP() >> 2) & 1;
            break;
        case 3:
            print = false;
            break;
        default:
            print = true;
            break;
        }
        if (print) {
            ets_install_uart_printf();
        }
        if (!ets_efuse_usb_print_is_disabled()) {
            ets_install_usb_printf();
        }
    }

    boot_mode = "unk";
    if ((BOOT_STRAP() & 0xF) == 2) {
        boot_mode = "UART0_BOOT";
    }
    if ((BOOT_STRAP() & 0xF) == 0) {
        boot_mode = "USB_BOOT";
    }
    if ((BOOT_STRAP() & 0xC) == 4) {
        boot_mode = "DOWNLOAD(USB/UART0)";
    }
    if (BOOT_STRAP() & 8) {
        boot_mode = (BOOT_STRAP() & 8) ? "SPI_FAST_FLASH_BOOT" : "SPI_FLASH_BOOT";
    }
    if ((BOOT_STRAP() & 0xF) == 1) {
        boot_mode = "SPI_DOWNLOAD_BOOT";
    }
    if ((BOOT_STRAP() & 0xF) == 3) {
        ets_printf("%s %u \n", "ets_main.c", 242);
        for (;;) {
        }
    }

    if (reason > 24) {
        reason_name = "unk";
    } else {
        reason_name = reset_reasons[reason];
    }
    ets_printf("ESP-ROM:%s\n", "esp32h2-20221101");
    ets_printf("Build:%s\n", "Nov  1 2022");
    ets_printf("rst:0x%x (%s),boot:0x%x (%s)\n", reason, reason_name, BOOT_STRAP(), boot_mode);

    ets_clk_assist_debug_clock_enable();
    g_saved_pc = REG_READ(ASSIST_DEBUG_RCD_PDEBUGPC_REG);
    if (g_saved_pc) {
        ets_printf("Saved PC:0x%08x\n", g_saved_pc);
    }
    REG_WRITE(ASSIST_DEBUG_RCD_EN_REG, 3);
    fatal_handlers_attach();
    if (analog_super_wdt_reset_happened(reason)) {
        ets_printf("analog super wdt reset\n");
    }
    clear_super_wdt_reset_flag();

    if (reason != RESET_DEEP_SLEEP && !(reason <= 24 && ((RESET_REASONS_BOOT >> reason) & 1))) {
        ets_printf("invalid reset\n");
        uart_tx_flush(UartDev.buff_uart_no);
        ets_ops_table_ptr->delay_us(200);
        ETS_FAULT_RESET();
    } else {
        if (reason == RESET_DEEP_SLEEP && (BOOT_STRAP() & 8)) {
            void (*wake_stub)(void) = (void (*)(void))esp_rom_get_rtc_wake_addr();
            if (wake_stub) {
                wake_stub();
            }
        }
        if (BOOT_STRAP() & 8) {
            spi_flash_boot_attach(0, 0, 0);
            if (ets_run_flash_bootloader()) {
                ets_printf("%s %u \n", "ets_main.c", 320);
                for (;;) {
                }
            }
        } else {
            if (ets_efuse_download_modes_disabled()) {
                ets_printf("Download boot modes disabled\n");
                uart_tx_flush(UartDev.buff_uart_no);
                ets_ops_table_ptr->delay_us(200);
                ETS_FAULT_RESET();
            }
            uartAttach(uart_rx_buff);

            if (ets_efuse_security_download_modes_enabled()) {
                if ((BOOT_STRAP() & 0xC) != 4 && (BOOT_STRAP() & 0xF) != 2) {
                    ets_printf("Invalid mode for secure boot download\n");
                    uart_tx_flush(UartDev.buff_uart_no);
                    ets_ops_table_ptr->delay_us(200);
                    ETS_FAULT_RESET();
                }
                check_cond_boot_mode();
                check_cond_boot_mode();
                check_cond_boot_mode();
                check_cond_boot_mode();
                check_cond_boot_mode();
                check_cond_boot_mode();
                check_cond_boot_mode();
                ets_printf("wait uart download(secure mode)\n");
                if ((BOOT_STRAP() & 0xF) == 2) {
                    uart_div_modify(0, uart_baudrate_detect(0, 0));
                } else {
                    detect_uart_usb_spi_sdio_boot_mode();
                }
                ets_uart_download(NULL);
                ets_printf("Done");
                uart_tx_flush(UartDev.buff_uart_no);
                ets_ops_table_ptr->delay_us(200);
                ETS_FAULT_RESET();
            } else {
                int mode = 0;
                check_cond_main_download();
                check_cond_main_download();
                check_cond_main_download();
                check_cond_main_download();
                check_cond_main_download();
                check_cond_main_download();
                check_cond_main_download();
                if ((BOOT_STRAP() & 0xF) == 2) {
                    ets_printf("wait uart0 download\n");
                    uint16_t divider = uart_baudrate_detect(0, 0);
                    uart_div_modify(0, divider);
                    mode = 2;
                }
                if ((BOOT_STRAP() & 0xF) == 0) {
                    ets_printf("wait usb download\n");
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    check_cond_boot_mode();
                    for (;;) {
                        if (mode != 0) {
                            break;
                        }
                        if (!ets_efuse_usb_download_mode_disabled(3)) {
                            mode = UartConnCheck(3);
                        }
                    }
                }
                if ((BOOT_STRAP() & 0xF) == 1) {
                    check_cond_main_download();
                    check_cond_main_download();
                    check_cond_main_download();
                    check_cond_main_download();
                    check_cond_main_download();
                    check_cond_main_download();
                    check_cond_main_download();
                    ets_printf("wait spi download\n");
                    spi_slave_download((uint32_t *)&user_code_start);
                    mode = 4;
                }
                if ((BOOT_STRAP() & 0xC) == 4) {
                    ets_printf("waiting for download\n");
                    if (mode == 0) {
                        mode = detect_uart_usb_spi_sdio_boot_mode();
                    }
                }
                if (mode == 2) {
                    if (ets_uart_download((uint32_t *)&user_code_start)) {
                        ets_printf("%s %u \n", "ets_main.c", 640);
                        for (;;) {
                        }
                    }
                } else if (!ets_spi_download_disabled()) {
                    spi_slave_download((uint32_t *)&user_code_start);
                }
            }
        }
    }

    check_cond_main_secure();
    check_cond_main_secure();
    check_cond_main_secure();
    check_cond_main_secure();
    check_cond_main_secure();
    check_cond_main_secure();
    check_cond_main_secure();
    if (user_code_start) {
        user_code_start();
    }
    ets_printf("user code done\n");
    if (ets_startup_callback) {
        ets_startup_callback();
    } else {
        ets_run();
    }
    return 0;
}
