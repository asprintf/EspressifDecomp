/*
 * ROM objects and functions that have no name in the symbol file or the ESP-IDF
 * linker scripts. match_c.py reads this the way the linker would.
 */
dmadesc_rx = 0x4084FDB0;
s_intr_handlers = 0x4084FDE0;
heap_tlsf_table_ptr = 0x4084FFD8;

__udivdi3 = 0x40013CB6;
__umoddi3 = 0x40014014;
__itoa = 0x40018148;
__utoa = 0x40019C04;
__errno = 0x40019E8A;
__sfputs_r = 0x40018560;
__swsetup_r = 0x40019D7A;

/* Used by the startup code */
_vector_table = 0x40000a00;
_data_table_start = 0x4001a18c;
_data_table_end = 0x4001a318;
_bss_table_start = 0x4001a318;
_bss_table_end = 0x4001a418;
__stack = 0x4084f380;

/* Read by the download mode */
_rom_eco_version = 0x40000014;
_bss_start_shared_bufs = 0x4083ba78;
g_uart_dwnld_buf = 0x40847a78;
