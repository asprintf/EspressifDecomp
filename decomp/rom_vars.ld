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
__sfputc_r = 0x40018536;
__sprint_r = 0x400185a2;
__sflush_r = 0x40017d14;
__swhatbuf_r = 0x400181c4;
__smakebuf_r = 0x40018240;
__sinit = 0x4001146e;
__assert_func = 0x4001135c;
__sf_fake_stderr = 0x4001f66c;
__sf_fake_stdin = 0x4001f68c;
__sf_fake_stdout = 0x4001f6ac;
rom_jump_table = 0x40000004;
__retarget_lock_init = 0x400110c0;
__retarget_lock_init_recursive = 0x400110d4;
__retarget_lock_close = 0x400110e8;
__retarget_lock_close_recursive = 0x400110fc;
__retarget_lock_acquire = 0x40011110;
__retarget_lock_acquire_recursive = 0x40011124;
__retarget_lock_try_acquire = 0x40011138;
__retarget_lock_try_acquire_recursive = 0x4001114c;
__retarget_lock_release = 0x40011160;
__retarget_lock_release_recursive = 0x40011176;
_data_start_uart = 0x4084fee0;
_data_end_uart = 0x4084ff1c;
