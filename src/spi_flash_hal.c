/*
 * SPDX-FileCopyrightText: 2015-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fbuiltin -fstrict-volatile-bitfields */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "rom_regs.h"
#include "spi_mem_struct.h"

#define MIN(a, b)           (((a) < (b)) ? (a) : (b))

/* Change one field of a register through a copy, so that the register is written once, as a whole word */
#define HAL_FORCE_MODIFY_U32_REG_FIELD(base_reg, reg_field, field_val)    \
{                                                           \
    uint32_t temp_val = base_reg.val;                       \
    typeof(base_reg) temp_reg;                              \
    temp_reg.val = temp_val;                                \
    temp_reg.reg_field = (field_val);                       \
    (base_reg).val = temp_reg.val;                          \
}

typedef struct spi_flash_host_inst spi_flash_host_inst_t;

/* Mode used for reading from SPI flash */
typedef enum {
    SPI_FLASH_SLOWRD = 0,
    SPI_FLASH_FASTRD,
    SPI_FLASH_DOUT,
    SPI_FLASH_DIO,
    SPI_FLASH_QOUT,
    SPI_FLASH_QIO,
} esp_flash_io_mode_t;

typedef struct {
    uint8_t pad0[60];
    int (*configure_host_io_mode)(spi_flash_host_inst_t *host, uint32_t command, uint32_t addr_bitlen,
                                  int dummy_cyclelen_base, uint32_t io_mode);
    void (*poll_cmd_done)(spi_flash_host_inst_t *host, uint32_t check_sus);
    uint8_t pad1[4];
    void (*check_suspend)(spi_flash_host_inst_t *host);
} spi_flash_host_driver_t;

typedef struct {
    uint8_t flags;
    uint8_t mosi_len;
    uint8_t miso_len;
    uint8_t address_bitlen;
    uint32_t address;
    const uint8_t *mosi_data;
    uint8_t *miso_data;
    uint32_t mosi_data_val;
    uint16_t command;
    uint8_t dummy_bitlen;
} spi_flash_trans_t;

struct spi_flash_host_inst {
    const spi_flash_host_driver_t *driver;
    volatile uint32_t *spi;
    uint32_t cs_num;
    uint8_t extra_dummy;
    uint32_t clock_conf;
    uint32_t base_io_mode;
    uint32_t flags;
    uint32_t sus_conf[2];
};

void spi_flash_hal_poll_cmd_done(spi_flash_host_inst_t *host, bool check_sus)
{
    while (host->spi[0] != 0u) {
        if (host->driver->check_suspend && check_sus) {
            host->driver->check_suspend(host);
        }
    }
}

void spi_flash_hal_erase_chip(spi_flash_host_inst_t *host)
{
    host->spi[0] |= (1u << 22);
    if (!(host->flags & 1u)) {
        host->driver->poll_cmd_done(host, 1u);
    }
}

int spi_flash_hal_set_write_protect(spi_flash_host_inst_t *host, bool wp)
{
    if (wp) {
        host->spi[0] |= 1u << 29;
    } else {
        host->spi[0] |= 1u << 30;
    }
    host->driver->poll_cmd_done(host, 0u);
    return 0;
}

static inline bool spimem_flash_ll_host_idle(const spi_mem_dev_t *dev)
{
    return dev->cmd.mst_st == 0;
}

bool spi_flash_hal_host_idle(spi_flash_host_inst_t *host)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)host->spi;
    bool idle = spimem_flash_ll_host_idle(dev);
    if (dev == (spi_mem_dev_t *)DR_REG_SPI1_BASE) {
        idle &= spimem_flash_ll_host_idle((spi_mem_dev_t *)SPIMEM0);
    }
    return idle;
}

uint32_t spi_flash_hal_check_status(spi_flash_host_inst_t *host)
{
    volatile uint32_t *spi = host->spi;
    uint32_t cmd = spi[0];
    uint32_t sus = spi[41];
    union {
        uint32_t val;
        struct {
            uint32_t flash_sus : 1;
        };
    } u = {.val = sus};
    return ((cmd & 0xFu) == 0u) | (u.flash_sus << 1);
}

void spi_flash_hal_setup_auto_resume_mode(spi_flash_host_inst_t *host)
{
    (void)host;
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI1_BASE;
    spi0[39] |= (1u << 4);
    spi0[39] = (spi0[39] & 0x01FFFFFFu) | (10u << 24);
    spi0[39] |= (1u << 23);
}

void spi_flash_hal_disable_auto_resume_mode(spi_flash_host_inst_t *host)
{
    (void)host;
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI1_BASE;
    spi0[39] &= ~(1u << 4);
    spi0[39] = (spi0[39] & 0x01FFFFFFu) | (10u << 24);
    spi0[39] &= ~(1u << 23);
}

void spi_flash_hal_resume(spi_flash_host_inst_t *host)
{
    host->spi[39] |= 1u;
}

void spi_flash_hal_suspend(spi_flash_host_inst_t *host)
{
    host->spi[39] |= 2u;
}

void spi_flash_hal_erase_block(spi_flash_host_inst_t *host, uint32_t start_address)
{
    volatile uint32_t *spi = host->spi;
    spi[7] = (spi[7] & ~0xFC000000u) | 0x5C000000u;
    spi[6] |= 0x40000000u;
    spi[1] = start_address & 0x00FFFFFFu;
    spi[0] = 0x00820000u;
    if (!(host->flags & 1u)) {
        host->driver->poll_cmd_done(host, 1u);
    }
}

void spi_flash_hal_erase_sector(spi_flash_host_inst_t *host, uint32_t start_address)
{
    volatile uint32_t *spi = host->spi;
    spi[7] = (spi[7] & ~0xFC000000u) | 0x5C000000u;
    spi[6] |= 0x40000000u;
    spi[1] = start_address & 0x00FFFFFFu;
    spi[2] = 0u;
    spi[0] = 0x01020000u;
    if (!(host->flags & 1u)) {
        host->driver->poll_cmd_done(host, 1u);
    }
}

__attribute__((noinline))
static void spimem_flash_ll_set_buffer_data(volatile uint32_t *hw, const void *buffer, uint32_t len)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)hw;
    int num_words = (len + 3) / 4;
    for (int i = 0; i < num_words; i++) {
        uint32_t word = 0;
        uint32_t word_len = MIN(len, sizeof(word));
        memcpy(&word, buffer, word_len);
        dev->data_buf[i] = word;
        len -= word_len;
        buffer = (void *)((intptr_t)buffer + word_len);
    }
}

void spi_flash_hal_program_page(spi_flash_host_inst_t *host, const void *buffer, uint32_t address, uint32_t length)
{
    volatile uint32_t *spi = host->spi;
    spi[7] = (spi[7] & ~0xFC000000u) | 0x5C000000u;
    spi[6] |= 0x40000000u;
    spi[1] = (address & 0x00FFFFFFu) | (length << 24);
    spi[6] &= ~0x20000000u;
    spimem_flash_ll_set_buffer_data(spi, buffer, length);
    spi[0] |= 0x02000000u;
    host->driver->poll_cmd_done(host, 1u);
}

typedef struct {
    uint32_t sus_mask;          /* SUS/SUS1/SUS2 bit in flash register */
    struct {
        uint32_t cmd_rdsr : 8;  /* Read flash status register(2) command */
        uint32_t sus_cmd : 8;   /* Flash suspend command */
        uint32_t res_cmd : 8;   /* Flash resume command */
        uint32_t reserved : 8;
    };
} flash_sus_cmd_conf_t;

static inline __attribute__((always_inline)) void spimem_flash_ll_set_read_sus_status(spi_mem_dev_t *dev, uint32_t sus_conf)
{
    dev->flash_sus_ctrl.frd_sus_2b = 0;
    HAL_FORCE_MODIFY_U32_REG_FIELD(dev->flash_sus_ctrl, pesr_end_msk, sus_conf);
}

static inline __attribute__((always_inline)) void spimem_flash_ll_suspend_cmd_setup(spi_mem_dev_t *dev, uint32_t sus_cmd)
{
    HAL_FORCE_MODIFY_U32_REG_FIELD(dev->flash_sus_cmd, flash_pes_command, sus_cmd);
}

static inline __attribute__((always_inline)) void spimem_flash_ll_resume_cmd_setup(spi_mem_dev_t *dev, uint32_t res_cmd)
{
    HAL_FORCE_MODIFY_U32_REG_FIELD(dev->sus_status, flash_per_command, res_cmd);
}

static inline __attribute__((always_inline)) void spimem_flash_ll_rd_sus_cmd_setup(spi_mem_dev_t *dev, uint32_t pesr_cmd)
{
    HAL_FORCE_MODIFY_U32_REG_FIELD(dev->flash_sus_cmd, wait_pesr_command, pesr_cmd);
}

int spi_flash_hal_setup_read_suspend(spi_flash_host_inst_t *host, const flash_sus_cmd_conf_t *sus_conf)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)DR_REG_SPI1_BASE;

    memcpy(host->sus_conf, sus_conf, sizeof(flash_sus_cmd_conf_t));
    spimem_flash_ll_set_read_sus_status(dev, sus_conf->sus_mask);
    spimem_flash_ll_suspend_cmd_setup(dev, sus_conf->sus_cmd);
    spimem_flash_ll_resume_cmd_setup(dev, sus_conf->res_cmd);
    spimem_flash_ll_rd_sus_cmd_setup(dev, sus_conf->cmd_rdsr);
    return 0;
}

/* Modify the upper half through a volatile copy, as HAL_FORCE_MODIFY_U32_REG_FIELD does */
static inline __attribute__((always_inline))
void spi_flash_hal_set_suspend_wait(volatile uint32_t *reg, uint32_t value)
{
    uint32_t val = *reg;
    volatile uint32_t tmp = val;
    tmp = (tmp & 0x0000FFFFu) | (value << 16);
    *reg = tmp;
}

void spi_flash_hal_setup_auto_suspend_mode(void)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI1_BASE;
    spi_flash_hal_set_suspend_wait(&spi0[38], 5u);
    spi0[39] |= (1u << 2);
    spi0[39] |= (1u << 3);
    spi0[39] |= (1u << 5);
    spi0[39] = (spi0[39] & ~0xFE000000u) | (5u << 25);
    spi0[39] |= (1u << 24);
}

void spi_flash_hal_disable_auto_suspend_mode(void)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI1_BASE;
    spi_flash_hal_set_suspend_wait(&spi0[38], 5u);
    spi0[39] &= ~(1u << 2);
    spi0[39] &= ~(1u << 3);
    spi0[39] &= ~(1u << 5);
    spi0[39] = (spi0[39] & ~0xFE000000u) | (5u << 25);
    spi0[39] &= ~(1u << 24);
}

__attribute__((optimize("no-caller-saves")))
int spi_flash_hal_device_config(spi_flash_host_inst_t *host)
{
    volatile uint32_t *spi = host->spi;
    uint32_t cs = host->cs_num;
    spi[6] = 0u;
    spi[2] = 0u;
    uint32_t cs0 = (cs != 0u);
    uint32_t cs1 = (cs != 1u);
    spi[13] = (spi[13] & ~1u) | cs0;
    spi[13] = (spi[13] & ~2u) | (cs1 << 1);
    spi[5] = host->clock_conf;
    if (host->flags & 1u) {
        spi_flash_hal_setup_auto_suspend_mode();
    } else {
        spi_flash_hal_disable_auto_suspend_mode();
    }
    if (host->flags & 2u) {
        spi_flash_hal_setup_auto_resume_mode(host);
    } else {
        spi_flash_hal_disable_auto_resume_mode(host);
    }
    return 0;
}

void spimem_flash_ll_get_buffer_data(volatile uint32_t *hw, void *buffer, uint32_t read_len)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)hw;

    if (((intptr_t)buffer % 4 == 0) && (read_len % 4 == 0)) {
        /* If everything is word-aligned, do a faster memcpy */
        memcpy(buffer, (const void *)dev->data_buf, read_len);
    } else {
        /* Otherwise, slow(er) path copies word by word */
        int copy_len = read_len;
        for (int i = 0; i < (read_len + 3) / 4; i++) {
            int word_len = MIN(sizeof(uint32_t), copy_len);
            uint32_t word = dev->data_buf[i];
            memcpy(buffer, &word, word_len);
            buffer = (void *)((intptr_t)buffer + word_len);
            copy_len -= word_len;
        }
    }
}


#define MODIFY_USER2_FIELD(base_reg, reg_field, field_val)    \
    {                                                                     \
        uint32_t temp_val = base_reg.val;                                 \
        spi_mem_user2_reg_t temp_reg;                                     \
        temp_reg.val = temp_val;                                          \
        temp_reg.reg_field = (field_val);                                 \
        (base_reg).val = temp_reg.val;                                    \
    }

static inline void spimem_flash_ll_set_command(spi_mem_dev_t *dev, uint32_t command, uint32_t bitlen)
{
    dev->user.usr_command = 1;
    volatile spi_mem_user2_reg_t user2;
    user2.val = 0;
    MODIFY_USER2_FIELD(user2, usr_command_value, command);
    user2.usr_command_bitlen = (bitlen - 1);
    dev->user2.val = user2.val;
}

static inline void spimem_flash_ll_set_addr_bitlen(spi_mem_dev_t *dev, uint32_t bitlen)
{
    dev->user1.usr_addr_bitlen = (bitlen - 1);
    dev->user.usr_addr = bitlen ? 1 : 0;
}

static inline void spimem_flash_ll_set_dummy(spi_mem_dev_t *dev, uint32_t dummy_n)
{
    dev->user.usr_dummy = dummy_n ? 1 : 0;
    dev->user1.usr_dummy_cyclelen = dummy_n - 1;
}

static inline void spimem_flash_ll_set_miso_bitlen(spi_mem_dev_t *dev, uint32_t bitlen)
{
    dev->user.usr_miso = bitlen > 0;
    dev->miso_dlen.usr_miso_bit_len = bitlen ? (bitlen - 1) : 0;
}

static inline void spimem_flash_ll_set_mosi_bitlen(spi_mem_dev_t *dev, uint32_t bitlen)
{
    dev->user.usr_mosi = bitlen > 0;
    dev->mosi_dlen.usr_mosi_bit_len = bitlen ? (bitlen - 1) : 0;
}

static inline void spimem_flash_ll_set_read_mode(spi_mem_dev_t *dev, esp_flash_io_mode_t read_mode)
{
    typeof(dev->ctrl) ctrl;
    ctrl.val = dev->ctrl.val;
    ctrl.val &= ~(SPI_MEM_FREAD_QIO_M | SPI_MEM_FREAD_QUAD_M | SPI_MEM_FREAD_DIO_M | SPI_MEM_FREAD_DUAL_M);
    ctrl.val |= SPI_MEM_FASTRD_MODE_M;
    switch (read_mode) {
    case SPI_FLASH_FASTRD:
        break;
    case SPI_FLASH_QIO:
        ctrl.fread_qio = 1;
        break;
    case SPI_FLASH_QOUT:
        ctrl.fread_quad = 1;
        break;
    case SPI_FLASH_DIO:
        ctrl.fread_dio = 1;
        break;
    case SPI_FLASH_DOUT:
        ctrl.fread_dual = 1;
        break;
    case SPI_FLASH_SLOWRD:
        ctrl.fastrd_mode = 0;
        break;
    default:
        abort();
    }
    dev->ctrl.val = ctrl.val;
}

int spi_flash_hal_configure_host_io_mode(spi_flash_host_inst_t *host, uint32_t command, uint32_t addr_bitlen,
                                         int dummy_cyclelen_base, uint32_t io_mode)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)host->spi;
    bool is_spi1 = (dev == (spi_mem_dev_t *)DR_REG_SPI1_BASE);
    uint32_t extra_bits = io_mode & 0xFFFF0000u;
    io_mode = io_mode & 0xFFFFu;

    bool conf_required = ((extra_bits & SPI_FLASH_CONFIG_CONF_BITS) != 0);

    if (!is_spi1 && io_mode > SPI_FLASH_FASTRD) {
        return 0x106;
    }

    /*
     * Dummy output is not used: the M7-M0 bits are moved into the address phase and sent as ones.
     */
    if (conf_required) {
        int line_width = (io_mode == SPI_FLASH_DIO ? 2 : 4);
        dummy_cyclelen_base -= 4 / line_width;
        addr_bitlen += 4;
    }

    if (command >= 0x100) {
        spimem_flash_ll_set_command(dev, command, 16);
    } else {
        spimem_flash_ll_set_command(dev, command, 8);
    }
    spimem_flash_ll_set_addr_bitlen(dev, addr_bitlen);
    spimem_flash_ll_set_dummy(dev, dummy_cyclelen_base + host->extra_dummy);
    spimem_flash_ll_set_miso_bitlen(dev, 0);
    spimem_flash_ll_set_mosi_bitlen(dev, 0);
    spimem_flash_ll_set_read_mode(dev, (esp_flash_io_mode_t)io_mode);
    return 0;
}

int spi_flash_hal_common_command(spi_flash_host_inst_t *host, spi_flash_trans_t *trans)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)host->spi;
    uint32_t io_mode = host->base_io_mode;
    uint16_t command;
    uint8_t dummy_bitlen;

    command = trans->command;
    dummy_bitlen = trans->dummy_bitlen;

    host->driver->configure_host_io_mode(host, command, trans->address_bitlen, dummy_bitlen, io_mode);

    dev->addr = trans->address;
    /* No extra dummy cycles for compensation if no input data */
    if (trans->miso_len == 0) {
        spimem_flash_ll_set_dummy(dev, dummy_bitlen);
    }

    spimem_flash_ll_set_mosi_bitlen(dev, trans->mosi_len * 8);
    spimem_flash_ll_set_buffer_data((volatile uint32_t *)dev, trans->mosi_data, trans->mosi_len);

    spimem_flash_ll_set_miso_bitlen(dev, trans->miso_len * 8);
    dev->cmd.usr = 1;
    host->driver->poll_cmd_done(host, 0);
    spimem_flash_ll_get_buffer_data((volatile uint32_t *)dev, trans->miso_data, trans->miso_len);
    return 0;
}

int spi_flash_hal_read(spi_flash_host_inst_t *host, void *buffer, uint32_t address, uint32_t read_len)
{
    spi_mem_dev_t *dev = (spi_mem_dev_t *)host->spi;
    if (dev->user.usr_addr) {
        (void)dev->user1.val;
    }
    dev->addr = address;
    spimem_flash_ll_set_miso_bitlen(dev, read_len * 8);
    dev->cmd.usr = 1;
    host->driver->poll_cmd_done(host, 0);
    spimem_flash_ll_get_buffer_data((volatile uint32_t *)dev, buffer, read_len);
    return 0;
}
