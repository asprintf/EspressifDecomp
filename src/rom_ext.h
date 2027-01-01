/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Partly based on ESP-IDF:
 * components/esp_rom/esp32h2/include/esp32h2/rom/ets_sys.h
 * components/esp_rom/esp32h2/include/esp32h2/rom/bigint.h
 */

#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "spiflash.h"

typedef enum {
    ESP_ROM_SPIFLASH_RESULT_OK,
    ESP_ROM_SPIFLASH_RESULT_ERR,
    ESP_ROM_SPIFLASH_RESULT_TIMEOUT
} esp_rom_spiflash_result_t;

typedef enum {
    ETS_OK = 0,
    ETS_FAILED = 1,
    ETS_PENDING = 2,
    ETS_BUSY = 3,
    ETS_CANCEL = 4,
} ETS_STATUS;

enum AES_TYPE {
    AES_ENC,
    AES_DEC,
};

enum AES_BITS {
    AES128,
    AES256 = 2,
};

#ifdef __cplusplus
extern "C" {
#endif

// Crypto / ROM helpers not yet reconstructed
void ets_sha_enable(void);
int ets_bigint_modcommon(uint32_t start_reg, const uint32_t *x, const uint32_t *y,
                         const uint32_t *m, uint32_t m_dash, const uint32_t *rb,
                         uint32_t const_time, uint32_t num_words);
uint32_t crc32_le(uint32_t crc, uint8_t const *buf, uint32_t len);
void explicit_bzero(void *s, size_t n);

// UART / USB serial / printf helpers not yet reconstructed
void uart_serial_init(uint32_t uart_no);
void uart_serial_config(uint32_t uart_no);
void ets_set_printf_channel(uint8_t ch);
uint32_t uart_serial_baudrate_detect(uint32_t uart_no, int is_sync);
uint32_t usb_serial_device_print_is_enabled(void);
ETS_STATUS usb_serial_device_tx_one_char(uint8_t ch);
void usb_serial_device_tx_flush(void);
uint8_t usb_serial_device_rx_one_char_block(void);
ETS_STATUS usb_serial_device_rx_one_char(uint8_t *p_rx_char);
void uart_serial_rx_isr_handler(void *arg);

// eFuse / SPI flash / Cache helpers not yet reconstructed
uint32_t ets_efuse_usb_print_is_disabled(void);
uint32_t ets_efuse_key_block_unused(uint32_t key_block);
esp_rom_spiflash_result_t Wait_SPI_Idle(void *flashchip);
esp_rom_spiflash_result_t _SPI_write_enable(void *flashchip);
esp_rom_spiflash_result_t esp_rom_spiflash_write_status(void *flashchip, uint32_t status);
esp_rom_spiflash_result_t esp_rom_spiflash_wait_idle(void);
esp_rom_spiflash_result_t esp_rom_spiflash_read_user_cmd(uint32_t *status, uint8_t cmd);
esp_rom_spiflash_result_t _esp_rom_spiflash_unlock(void);
esp_rom_spiflash_result_t _esp_rom_spiflash_erase_block(uint32_t block_num);
esp_rom_spiflash_result_t _esp_rom_spiflash_erase_sector(uint32_t sector_num);
esp_rom_spiflash_result_t _esp_rom_spiflash_write(uint32_t dest_addr, const uint32_t *src, int32_t len);
esp_rom_spiflash_result_t _esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len);
esp_rom_spiflash_result_t esp_rom_spiflash_write_encrypted(uint32_t flash_addr, const uint32_t *data, uint32_t len);
esp_rom_spiflash_result_t esp_rom_spiflash_write(uint32_t dest_addr, const uint32_t *src, int32_t len);
esp_rom_spiflash_result_t esp_rom_spiflash_write_encrypted_dest(uint32_t dest, uint32_t flash_addr, const uint32_t *data,
                                          uint32_t len, uint32_t use_user_cmd);
uint32_t MMU_Get_Page_Mode(void);
uint32_t Cache_Suspend_ICache(void);
void Cache_Enable_ICache(uint32_t autoload);
void SelectSpiFunction(int spi_num);
void SPI_init(uint32_t mode, uint32_t freqdiv);
esp_rom_spiflash_result_t esp_rom_spiflash_config_readmode(uint32_t mode, int disable_qmode);
void SPI_WakeUp(void);
esp_rom_spiflash_result_t esp_rom_spiflash_read_statushigh(void *flashchip, uint32_t *status);
esp_rom_spiflash_result_t esp_rom_spiflash_write_status(void *flashchip, uint32_t status_value);
esp_rom_spiflash_result_t _SPIEraseArea(uint32_t start_addr, uint32_t area_len);
int spi_flash_common_read_qe_sr(void *host, uint8_t cmd, uint32_t *out_status);
int spi_flash_common_write_qe_sr(void *host, uint8_t cmd, uint32_t bits, uint32_t status);
int spi_flash_common_set_io_mode(void *chip, void *wrsr_fn, void *rdsr_fn, uint32_t qe_bit);
int spi_flash_common_write_status_16b_wrsr(void *chip, uint32_t status);
int spi_flash_common_read_status_16b_rdsr_rdsr2(void *chip, uint32_t *out_status);
int spi_flash_common_write_status_8b_wrsr2(void *chip, uint32_t status);
int spi_flash_common_read_status_8b_rdsr2(void *chip, uint32_t *out_status);
uint16_t SPI_Common_Command(esp_rom_spiflash_common_cmd_t *cmd);
ETS_STATUS UartDwnLdProc(void *buf, uint32_t len, uint32_t *entry);
ETS_STATUS UartSecureDwnLdProc(void *buf, uint32_t len);
void uart_serial_param_attach(void *rx_buffer);
ETS_STATUS uart_serial_tx_one_char(uint32_t uart_no, uint8_t ch);
void uart_serial_rx_intr_disable(uint32_t uart_no);
void uart_serial_rx_intr_enable(uint32_t uart_no);
void send_packet(const uint8_t *p, int len);
int read_id_core(void *chip, uint32_t *out_id, int is_chip_id);
esp_rom_spiflash_result_t spi_flash_read_encrypted(uint32_t addr, void *out_buf, uint32_t len);
uint32_t spi_flash_phys2cache(uint32_t phys_offs, uint32_t memory);
int spi_flash_mmap(uint32_t src_addr, uint32_t size, uint32_t memory, const void **out_ptr, uint32_t *out_handle);
void spi_flash_munmap(uint32_t handle);
esp_rom_spiflash_result_t esp_rom_spiflash_read_status(void *flashchip, uint32_t *status);
void ets_aes_enable(void);
uint32_t MMU_Get_Page_Mode(void);
int Cache_Invalidate_Addr(uint32_t addr, uint32_t size);
uint32_t Cache_Get_IROM_MMU_End(void);
uint32_t Cache_Get_DROM_MMU_End(void);
void rom_get_mmu_region(uint32_t *out_irom_mmu_end, uint32_t *out_drom_mmu_size, uint32_t *out_vaddr);
bool ets_efuse_cache_encryption_enabled(void);
extern const char _ctype_[];
struct _reent;
struct _reent *__getreent(void);
void *_malloc_r(struct _reent *r, size_t n);
void *_sbrk_r(struct _reent *r, ptrdiff_t incr);
char *strchr(const char *s, int c);
uint64_t systimer_hal_get_counter_value(void *hal, uint32_t counter_id);

// AES functions defined in src/ets_aes.c
void ets_aes_enable(void);
void ets_aes_disable(void);

// SPI flash functions defined in src/spiflash.c
esp_rom_spiflash_result_t SPI_write_enable(void *flashchip);
esp_rom_spiflash_result_t SPI_chip_erase(void *flashchip);

// Misc ROM helpers not yet reconstructed
int hmac_start(uint32_t key_purpose, uint32_t key_block);
void hmac_wait_idle(void);
ETS_STATUS uart_tx_one_char(uint8_t ch);
uint32_t ets_get_printf_channel(void);
ETS_STATUS uart_tx_one_char3(uint8_t ch);
uint32_t ets_clk_get_cpu_freq(void);
void ets_update_cpu_frequency(uint32_t ticks_per_us);
bool ets_efuse_download_modes_disabled(void);
bool ets_efuse_security_download_modes_enabled(void);
void spi_flash_boot_attach(uint32_t ishspi, uint32_t legacy, uint32_t wakeup);
int spi_flash_common_read_status(void *host, uint8_t cmd, uint32_t *out_status);
int spi_flash_common_write_status(void *host, uint8_t cmd, uint32_t bits, uint32_t status);
bool spi_flash_check_and_flush_cache(uint32_t addr, uint32_t size);
void abort(void);
void __assert_func(const char *file, int line, const char *func, const char *failedexpr);
int ets_printf(const char *fmt, ...);
size_t tlsf_size(void);
void spi_flash_attach(uint32_t ishspi, int legacy);
void ROM_Boot_Cache_Init(void);
void Cache_MMU_Init(void);
void Cache_UnMask_Dram0(void);
int Cache_MSPI_MMU_Set(uint32_t sensitive, uint32_t ext_ram, uint32_t vaddr, uint32_t paddr, uint32_t psize, uint32_t num, uint32_t fixed);
uint32_t MMU_Get_Page_Mode(void);
bool ets_efuse_cache_encryption_enabled(void);
esp_rom_spiflash_result_t SPILock(void *flashchip);
esp_rom_spiflash_result_t esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len);
esp_rom_spiflash_result_t esp_rom_spiflash_config_param(uint32_t device_id, uint32_t chip_size, uint32_t block_size, uint32_t sector_size,
                                  uint32_t page_size, uint32_t status_mask);
void lldesc_setup(void *desc, uint32_t len, void *buf, int is_rx);
void ets_write_char(char c);
int ets_vprintf(void (*putc)(char), const char *fmt, va_list ap);
void spi_cache_mode_switch(uint32_t mode);
int UartConnCheck(uint32_t ch);
bool ets_efuse_usb_download_mode_disabled(uint32_t mode);
bool ets_spi_download_disabled(void);
void uart_tx_wait_idle(uint32_t uart_no);
int spi_slave_rom_check_conn(void);
void spi_slave_rom_isr_handler(void *arg);
void spi_slave_rom_init(void);
void spi_slave_rom_intr_enable(volatile uint32_t *regs);
void spi_slave_rom_init_hw(volatile uint32_t *spi);
int spi_slave_rom_rxdma_load(volatile uint32_t *spi, void *buf, uint32_t len);
int spi_slave_rom_txdma_load(volatile uint32_t *spi, void *buf, uint32_t len);
void ets_hmac_enable(void);
int ets_hmac_calculate_downstream(uint32_t key_block, uint32_t purpose);
void ets_efuse_clear_program_registers(void);
int ets_efuse_program(uint32_t block);
void ets_efuse_rs_calculate(const void *data, void *rs_values);
int ets_efuse_write_key(uint32_t key_block, uint32_t purpose, const void *data, size_t data_len);
ETS_STATUS ets_aes_setkey(enum AES_TYPE type, const void *key, enum AES_BITS bits);
void ets_aes_block(const void *input, void *output);
bool ets_efuse_secure_boot_enabled(void);
bool ets_efuse_secure_boot_aggressive_revoke_enabled(void);
uint32_t ets_efuse_get_key_purpose(uint32_t block);
void ets_waiti0(void);
esp_rom_spiflash_result_t SPIEraseArea(uint32_t start_addr, uint32_t area_len);
void spi_common_set_dummy_output(uint32_t mode);
void esp_rom_spiflash_select_qio_pins(uint8_t wp_gpio_num, uint32_t spiconfig);
esp_rom_spiflash_result_t esp_rom_spiflash_config_clk(uint8_t freqdiv, uint8_t spi);
void SetSpiDrvs(uint32_t wp_pin, uint32_t pin_cfg, const uint8_t *drv_cfg);
void spi_common_set_flash_cs_timing(void);
void spi_dummy_len_fix(uint8_t spi_num, uint32_t freqdiv);
esp_rom_spiflash_result_t esp_rom_spiflash_unlock(void);
esp_rom_spiflash_result_t esp_rom_spiflash_erase_sector(uint32_t sector_num);
esp_rom_spiflash_result_t esp_rom_spiflash_erase_block(uint32_t block_num);
void esp_rom_spi_flash_auto_sus_res(uint32_t enable);
uint32_t spi_flash_get_chip_size(void);
void ets_sha_enable(void);
void ets_sha_disable(void);
int ets_sha_init(void *ctx, uint32_t type);
void ets_sha_update(void *ctx, const void *input, uint32_t ilen, int keep);
int ets_sha_finish(void *ctx, uint8_t *output);
void ets_bigint_enable(void);
void ets_bigint_disable(void);
int ets_bigint_modexp(const uint32_t *x, const uint32_t *y, const uint32_t *m, uint32_t m_dash,
                      const uint32_t *rb, uint32_t constant_time, uint32_t num_words);
void ets_bigint_wait_finish(void);
int ets_bigint_getz(uint32_t *out, uint32_t num_words);
void MD5Init(void *context);
void MD5Update(void *context, const uint8_t *buf, uint32_t len);
void MD5Final(uint8_t digest[16], void *context);

void software_reset(void);
/*
 * Reset the chip, and crash on illegal instructions if an attacker makes it skip the reset.
 * From _ESP_FAULT_RESET() in ESP-IDF (components/esp_hw_support/include/esp_fault.h).
 */
#define ETS_FAULT_RESET()                                  \
    do {                                                   \
        software_reset();                                  \
        __asm__ volatile("unimp; unimp; unimp; unimp");    \
    } while (0)
void uartAttach(void *rx_buffer);
void Uart_Init(uint32_t uart_no);
void uart_tx_switch(uint8_t uart_no);
uint32_t rtc_get_reset_reason(int cpu_no);
void rtc_unhold_all_pads(void);
bool analog_super_wdt_reset_happened(uint32_t cpu_no);
void clear_super_wdt_reset_flag(void);
uint32_t esp_rom_get_rtc_wake_addr(void);
void ets_clock_init(void);
void Cache_Mask_All(void);
void fatal_handlers_attach(void);
void ets_run(void);
int ets_run_flash_bootloader(void);
int main(void);
uint32_t ets_efuse_get_flash_delay_us(void);
bool ets_efuse_force_send_resume(void);
void esp_rom_spi_flash_send_resume(void);
esp_rom_spiflash_result_t esp_rom_spiflash_write_disable(void);
void esp_rom_spi_flash_update_id(void);
esp_rom_spiflash_result_t SPIMasterReadModeCnfig(uint32_t mode);
uint32_t ets_get_secure_boot_version(void);
void print_hash(const char *label, const uint8_t *hash);
uint16_t ets_common_command(const uint32_t *cmd);
uint32_t ets_efuse_get_uart_print_control(void);
void ets_install_putc1(void (*p)(char c));
void ets_install_putc2(void (*p)(char c));
void ets_install_uart_printf(void);
void ets_install_usb_printf(void);
void spi_slave_download(uint32_t *entry);
int tee_hal_config_master_mode(uint32_t master_id, uint32_t mode);
uint32_t *ets_fatal_exception_handler(uint32_t *frame, uint32_t cause);
uint32_t ets_efuse_jtag_disabled(void);
bool ets_efuse_direct_boot_mode_disabled(void);
void ROM_Direct_Boot_Cache_Init(void);
int ROM_Direct_Boot_MMU_Init(void);
void uart_tx_flush(uint32_t uart_no);

bool ets_efuse_find_purpose(uint32_t key_purpose, uint32_t *block);
uint32_t ets_efuse_get_read_register_address(uint32_t block);
bool digest_matches(const void *a, const void *b);
void copy_to_hardware(volatile uint32_t *dst, const void *src, uint32_t words);

bool rtc_is_deep_sleep_reset(int cpu_no);
bool ets_efuse_secure_boot_fast_wake_enabled(void);
void Cache_Invalidate_ICache_All(void);

#ifdef __cplusplus
}
int spi_flash_mmap_pages(const int *pages, uint32_t page_count, uint32_t memory,
                         const void **out_ptr, uint32_t *out_handle);
void ets_delay_us(uint32_t us);
void gpio_pad_set_drv(uint32_t gpio_num, uint32_t drv);
esp_rom_spiflash_result_t SPI_page_program(rom_spiflash_chip_t *flashchip, uint32_t addr, const uint32_t *src, int32_t len);

#endif
