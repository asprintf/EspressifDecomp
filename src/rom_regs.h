/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define REG_READ(addr)        (*(volatile uint32_t *)(addr))
#define REG_WRITE(addr, val)  (*(volatile uint32_t *)(addr) = (uint32_t)(val))
#define REG_SET_BIT(addr, b)  REG_WRITE((addr), REG_READ(addr) | (uint32_t)(b))
#define REG_CLR_BIT(addr, b)  REG_WRITE((addr), REG_READ(addr) & ~(uint32_t)(b))
#define REG_SET_FIELD(addr, field, val)                                            \
    REG_WRITE((addr), (REG_READ(addr) & ~((uint32_t)field##_V << field##_S)) |     \
              (((uint32_t)(val) & field##_V) << field##_S))

// DRAM tick rate & interrupt lock nesting counter
#define G_TICKS_PER_US_ADDR   0x4084FFB4u
#define G_INTR_LOCK_NEST_ADDR 0x4084F384u

// Interrupt matrix base register
#define INTERRUPT_CORE0_BASE  0x60010000u
#define INTMTX_CORE0_PRIO(n)  (0x20001010u + ((uint32_t)(n) * 4u))
#define INTC_INT_ENABLE_REG   0x20001000u
#define INTC_INT_TYPE_REG     0x20001004u
#define INTC_INT_THRESH_REG   0x20001090u
#define G_INTR_HANDLER_TBL    0x4084FDE0u

// PCR clock & reset registers
#define ECDSA_CONF_REG        0x6008E004u
#define ECDSA_START_REG       0x6008E01Cu
#define ECDSA_STATE_REG       0x6008E020u
#define ECDSA_RESULT_REG      0x6008E024u
#define ECDSA_R_MEM           0x6008EA00u
#define ECDSA_S_MEM           0x6008EA20u
#define ECDSA_Z_MEM           0x6008EA40u
#define ECDSA_QAX_MEM         0x6008EA60u
#define ECDSA_QAY_MEM         0x6008EA80u

#define PCR_AES_CONF_REG      0x600960C4u
#define PCR_AES_RST_EN        (1u << 1)
#define PCR_AES_CLK_EN        (1u << 0)
#define PCR_AES_READY         (1u << 2)

#define PCR_SHA_CONF_REG      0x600960C8u
#define PCR_SHA_CLK_EN        (1u << 0)
#define PCR_SHA_RST_EN        (1u << 1)

#define PCR_RSA_CONF_REG      0x600960CCu
#define PCR_RSA_CLK_EN        (1u << 0)
#define PCR_RSA_RST_EN        (1u << 1)
#define PCR_RSA_READY         (1u << 2)

#define PCR_RSA_PD_CTRL_REG   0x600960D0u
#define PCR_RSA_MEM_PD        (1u << 0)

#define PCR_DS_CONF_REG       0x600960DCu
#define PCR_DS_RST_EN         (1u << 1)
#define PCR_DS_CLK_EN         (1u << 0)
#define PCR_DS_READY          (1u << 2)
#define PCR_SHA_READY         (1u << 2)

#define PCR_HMAC_CONF_REG     0x600960E0u
#define PCR_HMAC_CLK_EN       (1u << 0)
#define PCR_HMAC_RST_EN       (1u << 1)
#define PCR_HMAC_READY        (1u << 2)

#define PCR_ECDSA_CONF_REG    0x600960E4u
#define PCR_ECDSA_RST_EN      (1u << 1)

// AES peripheral registers
#define AES_KEY_BASE          0x60088000u
#define AES_TEXT_IN_BASE      0x60088020u
#define AES_TEXT_OUT_BASE     0x60088030u
#define AES_MODE_REG          0x60088040u
#define AES_TRIGGER_REG       0x60088048u
#define AES_STATE_REG         0x6008804Cu

// RSA / BigInt peripheral registers
#define RSA_Z_BASE            0x6008A200u
#define RSA_CLEAN_REG         0x6008A808u
#define RSA_MODEXP_START_REG  0x6008A80Cu
#define RSA_MODMULT_START_REG 0x6008A810u
#define RSA_QUERY_IDLE_REG    0x6008A818u
#define RSA_CLEAR_INT_REG     0x6008A81Cu

// SHA peripheral registers
#define SHA_BUSY_REG          0x60089018u
#define SHA_H_BASE            0x60089040u

// DS (Digital Signature) registers
#define DS_QUERY_BUSY_REG     0x6008CE0Cu

// HMAC peripheral registers
#define HMAC_SET_MESSAGE_ING_REG     0x6008D054u
#define HMAC_SET_MESSAGE_END_REG     0x6008D058u
#define HMAC_SET_RESULT_FINISH_REG   0x6008D05Cu
#define HMAC_RD_RESULT_MEM           0x6008D0C0u
#define HMAC_SET_MESSAGE_PAD_REG     0x6008D0F0u
#define HMAC_ONE_BLOCK_REG           0x6008D0F4u
#define HMAC_SET_INVALIDATE_JTAG_REG 0x6008D060u
#define HMAC_SET_INVALIDATE_DS_REG   0x6008D064u
#define HMAC_QUERY_BUSY_REG          0x6008D06Cu

// GPIO registers
#define GPIO_BASE             0x60091000u
#define GPIO_OUT_W1TS_REG     (GPIO_BASE + 0x008u)
#define GPIO_OUT_W1TC_REG     (GPIO_BASE + 0x00Cu)
#define GPIO_ENABLE_REG       (GPIO_BASE + 0x020u)
#define GPIO_ENABLE_W1TS_REG  (GPIO_BASE + 0x024u)
#define GPIO_ENABLE_W1TC_REG  (GPIO_BASE + 0x028u)
#define DIRECT_BOOT_ENTRY_ADDR 0x42000008u
#define GPIO_STRAP_REG        (GPIO_BASE + 0x038u)
#define GPIO_IN_REG           (GPIO_BASE + 0x03Cu)
#define GPIO_PIN_REG(n)       (GPIO_BASE + 0x074u + ((uint32_t)(n) * 4u))
#define GPIO_FUNC_IN_SEL(n)   (GPIO_BASE + 0x154u + ((uint32_t)(n) * 4u))
#define GPIO_FUNC_OUT_SEL(n)  (GPIO_BASE + 0x554u + ((uint32_t)(n) * 4u))

#define GPIO_PIN_WAKEUP_EN    (1u << 10)
#define GPIO_PIN_INT_TYPE_M   (0x7u << 7)
#define GPIO_SIG_IN_INV_M     (1u << 6)
#define GPIO_SIG_IN_SEL_M     (1u << 7)
#define GPIO_SIG_OUT_INV_M    (1u << 8)
#define GPIO_SIG_OEN_INV_M    (1u << 10)
#define GPIO_FUNC_IN_GPIO_SEL 58u
#define GPIO_MAX_PIN          31u

// RTC / LP_AON / PMU registers
#define LP_AON_BASE           0x600B0000u
#define LP_AON_RESET_CAUSE    (LP_AON_BASE + 0x410u)
#define LP_AON_WAKEUP_CAUSE   (LP_AON_BASE + 0x140u)
#define LP_AON_PAD_HOLD       (LP_AON_BASE + 0x0E4u)

#define LP_SYS_BASE           0x600B1000u
#define LP_SYS_WAKE_LEN       (LP_SYS_BASE + 0x014u)
#define LP_SYS_WAKE_ADDR      (LP_SYS_BASE + 0x018u)
#define LP_SYS_WAKE_CRC       (LP_SYS_BASE + 0x01Cu)
#define LP_SYS_GPIO_HOLD_REG  (LP_SYS_BASE + 0x02Cu)

// IO_MUX registers
#define IO_MUX_BASE           0x60090000u
#define IO_MUX_PIN_REG(n)     (IO_MUX_BASE + 0x004u + ((uint32_t)(n) * 4u))
#define IO_MUX_MAX_PIN        27u
#define IO_MUX_MCU_SEL_M      (0x7u << 12)
#define IO_MUX_MCU_SEL_GPIO   (1u << 12)
#define IO_MUX_MCU_SEL_FSPI   (2u << 12)
#define IO_MUX_FUN_DRV_M      (0x3u << 10)
#define IO_MUX_FUN_IE         (1u << 9)
#define IO_MUX_FUN_WPU        (1u << 8)
#define IO_MUX_FUN_WPD        (1u << 7)

// UART base (stride 0x1000 per port)
#define UART_REG_BASE(n)         (0x60000000u + ((uint32_t)(n) * 0x1000u))
#define UART_FIFO_REG(n)         (UART_REG_BASE(n) + 0x000u)
#define UART_INT_ST_REG(n)       (UART_REG_BASE(n) + 0x008u)
#define UART_INT_ENA_REG(n)      (UART_REG_BASE(n) + 0x00Cu)
#define UART_INT_CLR_REG(n)      (UART_REG_BASE(n) + 0x010u)
#define UART_CLKDIV_REG(n)       (UART_REG_BASE(n) + 0x014u)
#define UART_RX_FILT_REG(n)      (UART_REG_BASE(n) + 0x018u)
#define UART_STATUS_REG(n)       (UART_REG_BASE(n) + 0x01Cu)
#define UART_CONF0_REG(n)        (UART_REG_BASE(n) + 0x020u)
#define UART_CONF1_REG(n)        (UART_REG_BASE(n) + 0x024u)
#define UART_FSM_STATUS_REG(n)   (UART_REG_BASE(n) + 0x070u)
#define UART_LOWPULSE_REG(n)     (UART_REG_BASE(n) + 0x07Cu)
#define UART_HIGHPULSE_REG(n)    (UART_REG_BASE(n) + 0x080u)
#define UART_RXD_CNT_REG(n)      (UART_REG_BASE(n) + 0x084u)
#define UART_ID_REG(n)           (UART_REG_BASE(n) + 0x098u)

#define UART_PARITY_M            (1u << 0)
#define UART_BIT_NUM_M           (0x3u << 2)
#define UART_STOP_BIT_NUM_M      (0x3u << 4)
#define UART_RXFIFO_RST          (1u << 18)
#define UART_TXFIFO_RST          (1u << 19)
#define UART_AUTOBAUD_EN         (1u << 19)
#define UART_ERR_WR_MASK         (1u << 18)
#define UART_GLITCH_FILT_M       0xFFu
#define UART_GLITCH_FILT_EN      (1u << 8)
#define UART_REG_UPDATE          (1u << 0)
#define UART_CLKDIV_M            0x00000FFFu
#define UART_CLKDIV_FRAG_M       (0xFu << 20)

#define PCR_UART0_SCLK_CONF_REG  0x60096004u
#define PCR_UART1_SCLK_CONF_REG  0x60096010u
#define PCR_UART_SCLK_SEL_M      (0x3u << 20)
#define UART_CLK_CONF_REG(n)     (UART_REG_BASE(n) + 0x088u)

#define IO_MUX_GPIO23_REG        (IO_MUX_BASE + 0x060u)
#define IO_MUX_GPIO24_REG        (IO_MUX_BASE + 0x064u)
#define IO_MUX_GPIO18_REG        (IO_MUX_BASE + 0x048u)
#define IO_MUX_GPIO19_REG        (IO_MUX_BASE + 0x04Cu)

// USB Serial/JTAG registers
#define USB_SERIAL_JTAG_EP1_REG      0x6000F000u
#define USB_SERIAL_JTAG_EP1_CONF_REG 0x6000F004u
#define USB_SERIAL_JTAG_WR_DONE      (1u << 0)
#define USB_SERIAL_JTAG_RX_AVAIL     (1u << 2)

// SPI memory (MSPI) and flash encryption registers
#define DR_REG_SPI1_BASE                    0x60003000u
#define DR_REG_SPI0_BASE                    0x60002000u
#define SPI1_MEM_CMD_REG                 (DR_REG_SPI1_BASE + 0x000u)
#define SPI1_MEM_CTRL_REG                (DR_REG_SPI1_BASE + 0x008u)
#define SPI1_MEM_CTRL1_REG               (DR_REG_SPI1_BASE + 0x00Cu)
#define SPI1_MEM_SUSP_CTRL_REG           (DR_REG_SPI1_BASE + 0x09Cu)
#define SPI1_MEM_MISC_REG                (DR_REG_SPI1_BASE + 0x0A4u)

#define SPI0_MEM_XTS_PLAIN_BASE          (DR_REG_SPI0_BASE + 0x300u)
#define SPI0_MEM_XTS_LINESIZE_REG        (DR_REG_SPI0_BASE + 0x340u)
#define SPI0_MEM_XTS_DESTINATION_REG     (DR_REG_SPI0_BASE + 0x344u)
#define SPI0_MEM_XTS_PHYSICAL_ADDR_REG   (DR_REG_SPI0_BASE + 0x348u)
#define SPI0_MEM_XTS_TRIGGER_REG         (DR_REG_SPI0_BASE + 0x34Cu)
#define SPI0_MEM_XTS_RELEASE_REG         (DR_REG_SPI0_BASE + 0x350u)
#define SPI0_MEM_XTS_DESTROY_REG         (DR_REG_SPI0_BASE + 0x354u)
#define SPI0_MEM_XTS_STATE_REG           (DR_REG_SPI0_BASE + 0x358u)

#define SYSTEM_XTS_AES_CONF_REG      0x60095000u

// eFuse registers
#define EFUSE_PGM_DATA0_REG          0x600B0800u
#define EFUSE_PGM_CHECK_VALUE0_REG   0x600B0820u
#define EFUSE_RD_WR_DIS_REG          0x600B082Cu
#define EFUSE_RD_REPEAT_DATA0_REG    0x600B0830u
#define EFUSE_RD_REPEAT_DATA1_REG    0x600B0834u
#define EFUSE_RD_REPEAT_DATA2_REG    0x600B0838u
#define EFUSE_RD_REPEAT_DATA3_REG    0x600B083Cu
#define EFUSE_RD_MAC_SPI_SYS_0_REG   0x600B0844u
#define EFUSE_RD_MAC_SPI_SYS_1_REG   0x600B0848u
#define EFUSE_CONF_REG               0x600B09CCu
#define EFUSE_CMD_REG                0x600B09D4u

typedef struct {
    uint32_t pgm_data[8];
    uint32_t pgm_check_value[3];
    union {
        struct {
            uint32_t wr_dis: 32;
        };
        uint32_t val;
    } rd_wr_dis;
    union {
        struct {
            uint32_t rd_dis: 7;
            uint32_t reserved7: 1;
            uint32_t dis_icache: 1;
            uint32_t dis_usb_jtag: 1;
            uint32_t powerglitch_en: 1;
            uint32_t dis_usb_serial_jtag: 1;
            uint32_t dis_force_download: 1;
            uint32_t spi_download_mspi_dis: 1;
            uint32_t dis_twai: 1;
            uint32_t jtag_sel_enable: 1;
            uint32_t soft_dis_jtag: 3;
            uint32_t dis_pad_jtag: 1;
            uint32_t reserved20: 12;
        };
        uint32_t val;
    } rd_repeat_data0;
    union {
        struct {
            uint32_t reserved0: 16;
            uint32_t wdt_delay_sel: 2;
            uint32_t spi_boot_crypt_cnt: 3;
            uint32_t secure_boot_key_revoke0: 1;
            uint32_t secure_boot_key_revoke1: 1;
            uint32_t secure_boot_key_revoke2: 1;
            uint32_t key_purpose_0: 4;
            uint32_t key_purpose_1: 4;
        };
        uint32_t val;
    } rd_repeat_data1;
    union {
        struct {
            uint32_t key_purpose_2: 4;
            uint32_t key_purpose_3: 4;
            uint32_t key_purpose_4: 4;
            uint32_t key_purpose_5: 4;
            uint32_t sec_dpa_level: 2;
            uint32_t reserved18: 1;
            uint32_t crypt_dpa_enable: 1;
            uint32_t secure_boot_en: 1;
            uint32_t secure_boot_aggressive_revoke: 1;
            uint32_t powerglitch_en1: 5;
            uint32_t reserved27: 1;
            uint32_t flash_tpuw: 4;
        };
        uint32_t val;
    } rd_repeat_data2;
    union {
        struct {
            uint32_t dis_download_mode: 1;
            uint32_t dis_direct_boot: 1;
            uint32_t dis_usb_serial_jtag_rom_print: 1;
            uint32_t reserved3: 1;
            uint32_t dis_usb_serial_jtag_download_mode: 1;
            uint32_t enable_security_download: 1;
            uint32_t uart_print_control: 2;
            uint32_t force_send_resume: 1;
            uint32_t secure_version: 16;
            uint32_t secure_boot_disable_fast_wake: 1;
            uint32_t hys_en_pad0: 6;
        };
        uint32_t val;
    } rd_repeat_data3;
    uint32_t rd_repeat_data4;
    union {
        struct {
            uint32_t mac_0: 32;
        };
        uint32_t val;
    } rd_mac_spi_sys_0;
    union {
        struct {
            uint32_t mac_1: 16;
            uint32_t mac_ext: 16;
        };
        uint32_t val;
    } rd_mac_spi_sys_1;
    uint32_t reserved04c[96];
    union {
        struct {
            uint32_t op_code: 16;
            uint32_t cfg_ecdsa_blk: 4;
            uint32_t reserved20: 12;
        };
        uint32_t val;
    } conf;
    uint32_t status;
    union {
        struct {
            uint32_t read_cmd: 1;
            uint32_t pgm_cmd: 1;
            uint32_t blk_num: 4;
            uint32_t reserved6: 26;
        };
        uint32_t val;
    } cmd;
} efuse_dev_t;

extern volatile uint32_t SPIMEM0[];
extern volatile efuse_dev_t EFUSE;

// Cache & MMU registers
#define SPI_MEM_MMU_ITEM_CONTENT_REG 0x6000237Cu
#define SPI_MEM_MMU_ITEM_INDEX_REG   0x60002380u
#define SPI_MEM_MMU_POWER_CTRL_REG   0x60002384u
#define CACHE_BASE                   0x600C8000u
#define CACHE_L1_CACHE_BUS_CTRL_REG  (CACHE_BASE + 0x004u)
#define CACHE_L1_CACHE_CTRL_REG      (CACHE_BASE + 0x02Cu)
#define CACHE_L1_PRELOCK_CTRL_REG    (CACHE_BASE + 0x078u)
#define CACHE_L1_SYNC_CTRL_REG       (CACHE_BASE + 0x088u)
#define CACHE_L1_SYNC_MAP_REG        (CACHE_BASE + 0x08Cu)
#define CACHE_L1_SYNC_ADDR_REG       (CACHE_BASE + 0x090u)
#define CACHE_L1_SYNC_SIZE_REG       (CACHE_BASE + 0x094u)
#define CACHE_L1_INV_CTRL_REG        (CACHE_BASE + 0x098u)
#define CACHE_L1_INV_ADDR_REG        (CACHE_BASE + 0x0A0u)
#define CACHE_L1_INV_SIZE_REG        (CACHE_BASE + 0x0A4u)
#define CACHE_L1_PRELOAD_CTRL_REG    (CACHE_BASE + 0x0D8u)
#define CACHE_L1_AUTOLOAD_CTRL_REG   (CACHE_BASE + 0x134u)
#define G_ROM_CACHE_OP_CB_ADDR       0x4084FFC8u
#define G_ROM_CACHE_IF_PTR_ADDR      0x4084FFCCu
#define G_IROM_MMU_END_ADDR          0x4084FF9Cu
#define G_DROM_MMU_SIZE_ADDR         0x4084FF98u

// DRAM flash globals
#define G_ROM_FLASHCHIP_ADDR         0x4084FFECu
#define G_ROM_SPI_FLASH_CB_ADDR      0x4084FFF0u
#define G_ROM_SPI_FLASH_GUARD_ADDR   0x4084FFF4u
#define G_ROM_FLASH_CACHE_EN_ADDR    0x4084FF6Cu
#define G_ROM_MMAP_OS_FUNC_ADDR      0x4084FF78u
#define G_ROM_MMAP_OS_ARG_ADDR       0x4084FF74u

// DRAM printf / boot / clock globals
#define G_USER_START_ADDR            0x4084FB8Cu
#define G_SECURE_BOOT_VER_ADDR       0x4084F380u
#define G_PUTC1_ADDR                 0x4084FFA0u
#define G_PUTC2_ADDR                 0x4084FFA4u
#define G_LOCK_FN_ADDR               0x4084FFA8u
#define G_PRINTF_CHANNEL_ADDR        0x4084FFACu
#define G_UNLOCK_FN_ADDR             0x4084FFB0u

// PCR crystal frequency register
#define PCR_SYSCLK_FREQ_QUERY_REG    0x6009610Cu

// LP / SWD / Reset registers
#define LP_SYS_SW_RESET_REG          (LP_SYS_BASE + 0x034u)
#define LP_SYS_CPU_RESET_REG         (LP_SYS_BASE + 0x038u)
#define LP_WDT_SWD_CONFIG_REG        0x600B1C20u

// DRAM UART RX channel
#define G_UART_RX_CHAN_ADDR          0x4084FEFCu

// Interrupt matrix UART0 source register
#define INTERRUPT_UART0_REG   0x60010084u

// Registers and ROM RAM globals named after ESP-IDF soc/esp32h2 headers
#define G_UART_DWNLD_STATE_ADDR                      0x4084FF14u
#define G_SPI_FLASH_HAL_MAX_READ_LEN_ADDR            0x4084FF70u
#define SPI0_MEM_CTRL_REG                            0x60002008u
#define SPI0_MEM_CLOCK_REG                           0x60002014u
#define SPI0_MEM_USER_REG                            0x60002018u
#define SPI0_MEM_USER1_REG                           0x6000201Cu
#define SPI0_MEM_USER2_REG                           0x60002020u
#define SPI0_MEM_MOSI_DLEN_REG                       0x60002024u
#define SPI0_MEM_MISO_DLEN_REG                       0x60002028u
#define SPI0_MEM_RD_STATUS_REG                       0x6000202Cu
#define SPI0_MEM_MISC_REG                            0x60002034u
#define SPI0_MEM_CACHE_FCTRL_REG                     0x6000203Cu
#define SPI0_MEM_AXI_ERR_ADDR_REG                    0x60002170u
#define SPI1_MEM_MOSI_DLEN_REG                       0x60003024u
#define SPI1_MEM_ADDR_REG                            0x60003004u
#define SPI1_MEM_CLOCK_REG                           0x60003014u
#define SPI1_MEM_USER_REG                            0x60003018u
#define SPI1_MEM_USER1_REG                           0x6000301Cu
#define SPI1_MEM_USER2_REG                           0x60003020u
#define SPI1_MEM_MISO_DLEN_REG                       0x60003028u
#define SPI1_MEM_RD_STATUS_REG                       0x6000302Cu
#define SPI1_MEM_W0_REG                              0x60003058u
#define INTMTX_CORE0_UART1_INTR_MAP_REG              0x60010088u
/* Interrupt registers of GDMA channel 0 */
typedef union {
    struct {
        uint32_t in_done: 1;
        uint32_t in_suc_eof: 1;
        uint32_t reserved_2: 30;
    };
    uint32_t val;
} gdma_in_int_t;

extern volatile struct {
    gdma_in_int_t raw;
    gdma_in_int_t st;
    gdma_in_int_t ena;
    gdma_in_int_t clr;
} GDMA;

#define GDMA_IN_INT_RAW_CH0_REG                      0x60080000u
#define DR_REG_SPI2_BASE                             0x60081000u
#define SPI2_DMA_CONF_REG                            (DR_REG_SPI2_BASE + 0x30u)
#define SPI2_DMA_AFIFO_RST_BITS_27                   (1u << 27)
#define SPI2_DMA_AFIFO_RST_BITS_28                   (1u << 28)
#define SPI2_W0_REG                                  (DR_REG_SPI2_BASE + 0x98u)
#define SPI2_DMA_INT_CLR_REG                         (DR_REG_SPI2_BASE + 0x38u)
#define SPI2_DMA_INT_RAW_REG                         (DR_REG_SPI2_BASE + 0x3Cu)
#define SPI2_CMD8_INT                                (1u << 8)
#define SPI2_CMD7_INT                                (1u << 9)
#define SPI2_CMDA_INT                                (1u << 11)
#define SPI2_W1_REG                                  (DR_REG_SPI2_BASE + 0x9Cu)
#define SPI2_W2_REG                                  (DR_REG_SPI2_BASE + 0xA0u)
#define SPI2_W3_REG                                  (DR_REG_SPI2_BASE + 0xA4u)
#define SPI2_SLAVE1_REG                              (DR_REG_SPI2_BASE + 0xE4u)
#define GDMA_IN_CONF0_CH0_REG                        0x60080070u
#define GDMA_IN_CONF1_CH0_REG                        0x60080074u
#define GDMA_IN_LINK_CH0_REG                         0x60080080u
#define GDMA_IN_PERI_SEL_CH0_REG                     0x600800A0u
#define GDMA_OUT_CONF0_CH0_REG                       0x600800D0u
#define GDMA_OUT_CONF1_CH0_REG                       0x600800D4u
#define GDMA_OUT_LINK_CH0_REG                        0x600800E0u
#define GDMA_OUT_PERI_SEL_CH0_REG                    0x60080100u
#define GDMA_IN_INT_CLR_CH0_REG                      0x6008000Cu
#define GDMA_OUT_INT_RAW_CH0_REG                     0x60080030u
#define GDMA_OUT_INT_CLR_CH0_REG                     0x6008003Cu
#define GDMA_IN_SUC_EOF_INT                          (1u << 1)
#define GDMA_OUT_DONE_INT                            (1u << 0)
#define SHA_MODE_REG                                 0x60089000u
#define SHA_START_REG                                0x60089010u
#define SHA_CONTINUE_REG                             0x60089014u
#define SHA_M_MEM_REG                                0x60089080u
#define RSA_M_MEM_REG                                0x6008A000u
#define RSA_Y_MEM_REG                                0x6008A400u
#define RSA_X_MEM_REG                                0x6008A600u
#define RSA_M_PRIME_REG                              0x6008A800u
#define RSA_MODE_REG                                 0x6008A804u
#define RSA_SET_START_MULT_REG                       0x6008A814u
#define RSA_CONSTANT_TIME_REG                        0x6008A820u
#define DS_Y_MEM                                     0x6008C000u
#define DS_M_MEM                                     0x6008C200u
#define DS_RB_MEM                                    0x6008C400u
#define DS_BOX_MEM                                   0x6008C600u
#define DS_IV_MEM                                    0x6008C630u
#define DS_X_MEM                                     0x6008C800u
#define DS_Z_MEM                                     0x6008CA00u
#define DS_SET_START_REG                             0x6008CE00u
#define DS_SET_CONTINUE_REG                          0x6008CE04u
#define DS_SET_FINISH_REG                            0x6008CE08u
#define DS_QUERY_KEY_WRONG_REG                       0x6008CE10u
#define DS_QUERY_CHECK_REG                           0x6008CE14u
#define DR_REG_HMAC_BASE                             0x6008D000u
#define HMAC_SET_MESSAGE_ONE_REG                     0x6008D050u
#define HMAC_WR_MESSAGE_MEM                          0x6008D080u
#define HMAC_SOFT_JTAG_CTRL_REG                      0x6008D0F8u
#define HMAC_WR_JTAG_REG                             0x6008D0FCu
#define PCR_UART0_CONF_REG                           0x60096000u
#define PCR_UART1_CONF_REG                           0x6009600Cu
#define PCR_MSPI_CONF_REG                            0x60096018u
#define PCR_MSPI_CLK_CONF_REG                        0x6009601Cu
#define PCR_ASSIST_CONF_REG                          0x600960FCu
#define PCR_CACHE_CONF_REG                           0x60096100u
#define PCR_CPU_FREQ_CONF_REG                        0x60096114u
#define TEE_M0_MODE_CTRL_REG                         0x60098000u
#define EFUSE_PGM_DATA2_REG                          0x600B0808u
#define EFUSE_PGM_DATA3_REG                          0x600B080Cu
/* Key purpose fields of the key blocks, in PGM_DATA2 and PGM_DATA3 */
#define EFUSE_KEY_PURPOSE_0_V                        0xFu
#define EFUSE_KEY_PURPOSE_0_S                        24
#define EFUSE_KEY_PURPOSE_1_V                        0xFu
#define EFUSE_KEY_PURPOSE_1_S                        28
#define EFUSE_KEY_PURPOSE_2_V                        0xFu
#define EFUSE_KEY_PURPOSE_2_S                        0
#define EFUSE_KEY_PURPOSE_3_V                        0xFu
#define EFUSE_KEY_PURPOSE_3_S                        4
#define EFUSE_KEY_PURPOSE_4_V                        0xFu
#define EFUSE_KEY_PURPOSE_4_S                        8
#define EFUSE_KEY_PURPOSE_5_V                        0xFu
#define EFUSE_KEY_PURPOSE_5_S                        12
#define EFUSE_RD_SYS_PART1_DATA0_REG                 0x600B085Cu
#define EFUSE_RD_USR_DATA0_REG                       0x600B087Cu
#define EFUSE_RD_KEY0_DATA0_REG                      0x600B089Cu
#define EFUSE_RD_KEY1_DATA0_REG                      0x600B08BCu
#define EFUSE_RD_KEY2_DATA0_REG                      0x600B08DCu
#define EFUSE_RD_KEY3_DATA0_REG                      0x600B08FCu
#define EFUSE_RD_KEY4_DATA0_REG                      0x600B091Cu
#define EFUSE_RD_KEY5_DATA0_REG                      0x600B093Cu
#define LP_WDT_CONFIG0_REG                           0x600B1C00u
#define CACHE_L1_CACHE_WRAP_AROUND_CTRL_REG          0x600C8020u
#define CACHE_L1_CACHE_PRELOCK_SCT0_ADDR_REG         0x600C807Cu
#define CACHE_L1_DCACHE_PRELOCK_SCT1_ADDR_REG        0x600C8080u
#define CACHE_L1_DCACHE_PRELOCK_SCT_SIZE_REG         0x600C8084u
#define CACHE_L1_DCACHE_PRELOAD_ADDR_REG             0x600C80DCu
#define CACHE_L1_DCACHE_PRELOAD_SIZE_REG             0x600C80E0u
#define CACHE_L1_CACHE_AUTOLOAD_SCT0_ADDR_REG        0x600C8138u
#define CACHE_L1_CACHE_AUTOLOAD_SCT0_SIZE_REG        0x600C813Cu
#define CACHE_L1_CACHE_AUTOLOAD_SCT1_ADDR_REG        0x600C8140u
#define CACHE_L1_CACHE_AUTOLOAD_SCT1_SIZE_REG        0x600C8144u
#define CACHE_L1_CACHE_OBJECT_CTRL_REG               0x600C8248u
#define CACHE_L1_CACHE_WAY_OBJECT_REG                0x600C824Cu
#define CACHE_L1_CACHE_VADDR_REG                     0x600C8250u
#define CACHE_L1_CACHE_DEBUG_BUS_REG                 0x600C8254u
#define PCR_GDMA_CONF_REG                            0x600960B8u
#define PCR_SPI2_CONF_REG                            0x600960BCu
#define PCR_CLK_EN                                   (1u << 0)
#define PCR_RST_EN                                   (1u << 1)
#define PCR_READY                                    (1u << 2)
#define INTMTX_CORE0_SPI_INTR_2_MAP_REG              0x600100ECu
#define G_SPI_SLAVE_DWNLD_BUF_ADDR                   0x4084B378u /* in _bss_start_shared_bufs */

/* Debug assist and RISC-V trigger module */
/* Where the ROM's own data begins in RAM */
#define ROM_DATA_START                               0x4084FFC0u
#define ASSIST_DEBUG_RCD_EN_REG                      0x600C2044u
#define ASSIST_DEBUG_RCD_PDEBUGPC_REG                0x600C2048u
#define LP_AON_STORE4_REG                            0x600B1010u
#define LP_AON_DISABLE_ROM_LOG                       (1u << 0)
#define ASSIST_DEBUG_DEBUG_MODE_REG                  0x600C2074u
#define ASSIST_DEBUG_DEBUG_MODULE_ACTIVE             (1u << 1)
#define TCONTROL_MTE                                 (1u << 3)
#define TDATA1_EXECUTE                               (1u << 2)
#define TDATA1_USER                                  (1u << 3)
#define TDATA1_MACHINE                               (1u << 6)

/* SPI memory command, user-phase and length fields */
#define SPI_MEM_USR                                  (1u << 18)
#define SPI_MEM_WP_M                                 (1u << 21)
#define SPI_MEM_FLASH_RDID                           (1u << 28)
#define SPI_MEM_FLASH_PP                             (1u << 25)
#define SPI_MEM_FLASH_PE                             (1u << 17)
#define SPI_MEM_USR_COMMAND                          (1u << 31)
#define SPI_MEM_USR_ADDR                             (1u << 30)
#define SPI_MEM_USR_DUMMY                            (1u << 29)
#define SPI_MEM_USR_MISO                             (1u << 28)
#define SPI_MEM_USR_MOSI                             (1u << 27)
#define SPI_MEM_USR_COMMAND_BITLEN_S                 28
#define SPI_MEM_USR_MOSI_DBITLEN_V                   0x3FFu
#define SPI_MEM_USR_MOSI_DBITLEN_S                   0
#define SPI_MEM_USR_MISO_DBITLEN_V                   0x3FFu
#define SPI_MEM_USR_MISO_DBITLEN_S                   0

#define SPI_MEM_FASTRD_MODE_M                        (1u << 13)
#define SPI_MEM_FREAD_DUAL_M                         (1u << 14)
#define SPI_MEM_FREAD_QUAD_M                         (1u << 20)
#define SPI_MEM_FREAD_DIO_M                          (1u << 23)
#define SPI_MEM_FREAD_QIO_M                          (1u << 24)
#define SPI_FLASH_CONFIG_CONF_BITS                   (1u << 31)

#define REG_SPI_MEM_BASE(i)                          ((0x60002u + (i)) << 12)

#ifdef __cplusplus
}
#endif
