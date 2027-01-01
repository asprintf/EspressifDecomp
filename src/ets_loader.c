/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-ivopts -fbuiltin */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "ets_loader.h"
#include "ets_sha.h"
#include "secure_boot.h"
#include "rom_ext.h"
#include "rom_data.h"
#include "rom_regs.h"
#include "uart_dev.h"

#define LOADER_ASSERT(cond, line)                             \
    do {                                                      \
        if (!(cond)) {                                        \
            ets_printf("%s %u \n", "ets_loader.c", (line));   \
            for (;;) {                                        \
            }                                                 \
        }                                                     \
    } while (0)

/* Names of the SPI read modes, also printed for command segments. */
static const char *const spi_modes[] = {
    "QIO", "QOUT", "DIO", "DOUT", "FAST_RD", "SLOW_RD", "OPI_STR", "OPI_DTR", "OOUT", "OIO_STR", "OIO_DTR"
};

__attribute__((noinline))
const void *ets_loader_map_range(ets_loader_map_t *map, uint32_t offset, uint32_t len, bool allow_ram)
{
    LOADER_ASSERT((offset & 3u) == 0u, 62);
    LOADER_ASSERT((len & 3u) == 0u, 63);
    LOADER_ASSERT(len <= 0x100000u, 64);
    uint32_t map_offset = map->offset;
    uint32_t map_len = map->len;
    uint32_t end = offset + len;

    if (allow_ram && ets_efuse_secure_boot_enabled()) {
        LOADER_ASSERT(offset < LOADER_STAGING_SIZE && end <= LOADER_STAGING_SIZE, 68);
        return (const void *)(LOADER_STAGING_ADDR + offset);
    }
    if (offset < map->offset || map_offset + map_len < end) {
        map->offset = offset & -(0x10000 >> MMU_Get_Page_Mode());
        map->len = (offset - map->offset + len + (0x10000 >> MMU_Get_Page_Mode()) - 1u)
                   & -(0x10000 >> MMU_Get_Page_Mode());
        uint32_t autoload = Cache_Suspend_ICache();
        Cache_Invalidate_ICache_All();
        uint32_t sensitive = ets_efuse_cache_encryption_enabled() ? 0x400u : 0u;
        uint32_t paddr = map->offset;
        int err = Cache_MSPI_MMU_Set(sensitive, 0u, 0x42000000u, paddr, 64u, map->len / (0x10000 >> MMU_Get_Page_Mode()),
                                     0u);
        LOADER_ASSERT(err == 0, 83);
        Cache_Enable_ICache(autoload);
    }
    const uint8_t *vaddr = (const uint8_t *)(0x42000000u + offset);
    return vaddr - map->offset;
}

/* Set up the flash pins, clock and read mode that the image header asks for. */
void ets_config_flash_by_image_hdr(const ets_image_header_t *hdr, const uint8_t *spiconfig, uint32_t disable_qmode)
{
    uint8_t wp_pin = spiconfig[0];

    ets_printf("SPIWP:0x%02x\n", wp_pin);
    if (wp_pin != 0xEEu) {
        esp_rom_spiflash_select_qio_pins(wp_pin, 0u);
    }
    SetSpiDrvs(wp_pin, 0u, spiconfig + 1);

    uint32_t mode = hdr->spi_mode;
    LOADER_ASSERT(mode <= 10u, 132);

    uint8_t clk_div = 1u;
    if (hdr->spi_speed <= 2u) {
        clk_div = hdr->spi_speed + 2u;
    }
    esp_rom_spiflash_config_clk(clk_div, 0u);
    esp_rom_spiflash_config_clk(clk_div, 1u);
    spi_dummy_len_fix(0u, clk_div);
    spi_dummy_len_fix(1u, clk_div);
    esp_rom_spiflash_config_readmode(mode, disable_qmode);
    ets_printf("mode:%s, clock div:%d\n", spi_modes[mode], clk_div);
    spi_common_set_dummy_output(mode);
}

void check_cond_direct_boot(void) __asm__("check_condCOUNTER.4694");

// covered: 0x400041AA check_condCOUNTER.4694 as check_cond_direct_boot
__attribute__((noinline)) void check_cond_direct_boot(void)
{
    if (ets_efuse_secure_boot_enabled() || ets_efuse_direct_boot_mode_disabled()) {
        ETS_FAULT_RESET();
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
    ETS_FAULT_RESET();
    for (;;) {
    }
}

uint16_t ets_common_command(const uint32_t *cmd)
{
    esp_rom_spiflash_common_cmd_t local_cmd;
    memcpy(&local_cmd, cmd, sizeof(local_cmd));
    uint32_t autoload = Cache_Suspend_ICache();
    uint16_t ret = SPI_Common_Command(&local_cmd);
    Cache_Enable_ICache(autoload);
    return ret;
}

bool ets_loader_is_direct_boot_jump(const uint32_t *magic)
{
    return magic[0] == 0xAEDB041Du && magic[1] == 0xAEDB041Du;
}

/* One entry of a command segment: a command for each of the first two passes. */
typedef struct {
    uint32_t first[2];
    uint32_t second[2];
} loader_cmd_t;

#define VERIFY_SUCCESS      0x3A5A5AA5
#define VERIFY_NOT_RUN      0x7533885E
#define CHIP_ID_ESP32H2     16

/* Clock divider for the flash speed in an image header. Returns false if the speed is not valid. */
static inline __attribute__((always_inline)) bool flash_clk_div(uint32_t speed, uint8_t *clk_div)
{
    switch (speed) {
    case 0:
    case 1:
    case 2:
        *clk_div = speed + 2;
        return true;
    case 0xF:
        *clk_div = 1;
        return true;
    default:
        return false;
    }
}

/* Send the flash commands of a command segment. repeat is the number of commands to send. */
static inline __attribute__((always_inline)) void run_flash_commands(const loader_cmd_t *cmds, uint16_t count,
                                                                     uint16_t repeat)
{
    uint16_t i = 0;
    uint16_t status = 0;
    const loader_cmd_t *cmd = cmds;
    for (; i != count; cmd++, i++) {
        if (repeat != 0) {
            repeat--;
            if (status == 0) {
                status = ets_common_command(cmd->first);
                if (status == 0) {
                    repeat = 0;
                }
            }
            status--;
            if (repeat != 0) {
                repeat--;
                if (status == 0) {
                    status = ets_common_command(cmd->second);
                    if (status == 0) {
                        repeat = 0;
                    }
                }
                status--;
            }
        }
    }
    if (repeat != 0) {
        ets_common_command(cmd->first);
    }
}

/*
 * Load the second stage bootloader from flash offset 0 and start it. Returns only on failure,
 * or if the bootloader returns.
 */
int ets_run_flash_bootloader(void)
{
    ets_loader_map_t map;
    struct {
        ets_image_header_t hdr;
        uint32_t entry;
    } image;
    esp_segment_header_t segment;
    uint8_t ext[16];
    const uint8_t *data;
    int verify_result = VERIFY_NOT_RUN;
    uint8_t digest[32];
    uint8_t verified[32];
    ets_sha_ctx_t ctx;

    /* The mapped data must lie in the staging RAM while secure boot is on */
    // covered: 0x40004168 check_condCOUNTER.4714 as check_staging
    __attribute__((noinline)) void check_staging(void)
    {
        if (ets_efuse_secure_boot_enabled()) {
            if (verify_result != VERIFY_SUCCESS || (uint32_t)data - LOADER_STAGING_ADDR > LOADER_STAGING_SIZE) {
                ETS_FAULT_RESET();
            }
        }
    }

    /* The stored digest must match both the computed and the verified one, and be neither of them */
    // covered: 0x400041CC check_condCOUNTER.4730 as check_digest
    __attribute__((noinline)) void check_digest(void)
    {
        if (ets_efuse_secure_boot_enabled()) {
            const uint8_t *stored = data;
            if (stored == verified || memcmp(verified, stored, sizeof(verified)) != 0
                || stored == digest || memcmp(digest, stored, sizeof(digest)) != 0) {
                ETS_FAULT_RESET();
            }
        }
    }

    map.offset = 0;
    map.len = 0;
    memset(verified, 0, sizeof(verified));
    ROM_Boot_Cache_Init();
    ets_ops_table_ptr->delay_us(ets_efuse_get_flash_delay_us());

    for (;;) {
        SPI_WakeUp();
        if (ets_efuse_force_send_resume()) {
            esp_rom_spi_flash_send_resume();
        }
        esp_rom_spiflash_write_disable();
        explicit_bzero(&map, sizeof(map));
        uint8_t header_clk_div; /* only tells whether the speed is valid */
        data = ets_loader_map_range(&map, 0, 24, false);
        memcpy(&image, data, sizeof(image));
        if (image.hdr.magic == 0xE9 && image.hdr.segment_count <= 32 && image.hdr.spi_mode <= 10
            && flash_clk_div(image.hdr.spi_speed, &header_clk_div)) {
            break;
        }
        if (!ets_efuse_secure_boot_enabled() && !ets_efuse_direct_boot_mode_disabled()
            && ets_loader_is_direct_boot_jump((const uint32_t *)data)) {
            ets_run_direct_boot();
        }
        const uint8_t *raw = (const uint8_t *)&image;
        ets_printf("invalid header: 0x%02x%02x%02x%02x\n", raw[3], raw[2], raw[1], raw[0]);
    }
    if (image.hdr.segment_count > 16) {
        ets_printf("Invalid image block count: %d (max %d)\n", image.hdr.segment_count, 16);
        return 1;
    }
    esp_rom_spi_flash_update_id();
    memcpy(ext, data + 8, sizeof(ext));
    uint16_t chip_id = *(const uint16_t *)&ext[4];
    if (chip_id != CHIP_ID_ESP32H2) {
        ets_printf("Invalid chip id. Expected %u read %u. Bootloader for wrong chip?\n",
                   CHIP_ID_ESP32H2, chip_id);
        return 1;
    }
    ets_config_flash_by_image_hdr(&image.hdr, ext, 0);
    ets_sha_enable();
    ets_sha_init(&ctx, SHA2_256);
    ets_sha_update(&ctx, data, 24, 1);

    if (ets_efuse_secure_boot_enabled()) {
        verify_result = ets_secure_boot_verify_stage_bootloader(verified, true);
        if (verify_result != VERIFY_SUCCESS) {
            ets_printf("%s secure boot verification failed\n",
                       ets_get_secure_boot_version() ? "RSA-PSS" : "ECDSA");
            return verify_result;
        }
        ets_printf("%s secure boot verification succeeded\n",
                   ets_get_secure_boot_version() ? "RSA-PSS" : "ECDSA");
        ets_sha_enable();
        ctx.cached = 0;
        Cache_Suspend_ICache();
    }

    uint32_t checksum = 0xEF;
    uint32_t offset = 24;
    for (uint8_t left = image.hdr.segment_count; left != 0; left--) {
        data = ets_loader_map_range(&map, offset, sizeof(segment), true);
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        memcpy(&segment, data, sizeof(segment));
        ets_sha_update(&ctx, &segment, sizeof(segment), 0);
        offset += sizeof(segment);

        if ((int)segment.load_addr < 0) {
            /* A segment of flash commands, followed by the read mode to switch to */
            data = ets_loader_map_range(&map, offset, segment.data_len, true);
            if ((segment.data_len + 8) & 0xF) {
                ets_printf("cmd len %d\n", segment.data_len);
                LOADER_ASSERT(false, 204);
            }
            run_flash_commands((const loader_cmd_t *)data, segment.data_len >> 4, (uint8_t)(segment.load_addr >> 16));
            uint32_t speed = (segment.load_addr >> 8) & 0xF;
            uint8_t mode = segment.load_addr;
            if (mode > 10) {
                mode = 10;
            }
            uint8_t clk_div = 1;
            if (speed <= 2) {
                clk_div = speed + 2;
            }
            esp_rom_spiflash_config_clk(clk_div, 0);
            esp_rom_spiflash_config_clk(clk_div, 1);
            spi_dummy_len_fix(0, clk_div);
            spi_dummy_len_fix(1, clk_div);
            SPIMasterReadModeCnfig(mode);
            ets_printf("mode:%s, clock div:%d\n", spi_modes[mode], clk_div);
            spi_common_set_dummy_output(mode);
            ets_sha_update(&ctx, data, segment.data_len, 0);
        } else {
            ets_printf("load:0x%08x,len:0x%x\n", segment.load_addr, segment.data_len);
            if ((segment.data_len & 3) || (segment.load_addr & 3) || segment.data_len > 0x100000) {
                ets_printf("Invalid image block, can't boot.\n");
                return 1;
            }
            uint32_t end = segment.load_addr + segment.data_len;
            uint32_t sp;
            __asm__ volatile("mv %0, sp" : "=r"(sp));
            if (end <= sp - 1024 || segment.load_addr >= (uint32_t)_data_start_c) {
                goto load;
            }
            ets_printf("region 0x%08x-0x%08x overlaps 0x%08x-%p, can't load\n",
                       segment.load_addr, end, sp - 1024, (void *)_data_start_c);
            return 1;
load:;
            const uint32_t *src = ets_loader_map_range(&map, offset, segment.data_len, true);
            uint32_t *dst = (uint32_t *)segment.load_addr;
            for (uint32_t i = 0; i < segment.data_len / 4; i++) {
                uint32_t word = src[i];
                checksum ^= word;
                dst[i] = word;
            }
            ets_sha_update(&ctx, dst, segment.data_len, 0);
        }
        offset += segment.data_len;
    }

    /* The checksum byte ends the 16-byte block that follows the last segment */
    uint8_t sum = (checksum >> 24) ^ (checksum >> 16) ^ (checksum >> 8) ^ checksum;
    data = ets_loader_map_range(&map, offset, 16, true);
    uint8_t pad = 16 - (offset & 0xF);
    if (data[pad - 1] != sum) {
        ets_printf("Checksum failure. Calculated 0x%02x stored 0x%02x\n", sum, data[pad - 1]);
        return 1;
    }
    ets_sha_update(&ctx, data, pad, 0);
    offset += pad;
    ets_sha_finish(&ctx, digest);
    data = ets_loader_map_range(&map, offset, sizeof(digest), true);
    if (memcmp(digest, data, sizeof(digest)) != 0) {
        ets_printf("SHA-256 comparison failed:\n");
        print_hash("Calculated", digest);
        print_hash("Expected", data);
        if (ets_efuse_secure_boot_enabled()) {
            ets_printf("Aborting\n");
            uart_tx_flush(UartDev.buff_uart_no);
            ets_ops_table_ptr->delay_us(200);
            ETS_FAULT_RESET();
        }
        ets_printf("Attempting to boot anyway...\n");
    }
    check_digest();
    check_digest();
    check_digest();
    check_digest();
    check_digest();
    check_digest();
    check_digest();
    uint32_t autoload = Cache_Suspend_ICache();
    Cache_Invalidate_ICache_All();
    Cache_Enable_ICache(autoload);
    Cache_MMU_Init();
    ets_printf("entry 0x%08x\n", image.entry);
    ((void (*)(void))image.entry)();
    return 0;
}
