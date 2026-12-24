stock_mount_tail = 0x40083bfe;
stock_file_resume = 0x400c6225;
stock_heap_alloc = 0x4013966e;
stock_free = 0x4013967d;
stock_volume = 0x400c0226;
stock_lookup = 0x400c256f;
stock_send = 0x401394b1;
stock_io_read = 0x400c0188;
stock_io_wait = 0x400c8ab2;
stock_event = 0x4005258d;
key_resume = 0x400a2f3d;
stock_capture = 0x4005689c;
stock_publish = 0x400f0276;
publish_resume = 0x400f0fbc;
stock_orf = 0x400f0b85;
orf_resume = 0x400ef3ad;
stock_pair = 0x400f0fca;
pair_resume = 0x400ef405;
pair_dir_resume = 0x400f1181;
cmd_zero = 0x401097d9;
worker_resume = 0x401097c7;
worker_repeat = 0x401097a7;
stock_queue = 0x4003b5e1;
queue_resume = 0x4010d6cd;
stock_primary = 0x4003daf4;
primary_resume = 0x400efe8a;
SECTIONS {
 . = 0x4039ee00;
 .text : { boot.o(.text*) . = 0xc0;
 _resident_sha = .; LONG(_orf_sha_begin) LONG(_orf_sha_append) LONG(_orf_sha_end)
 *(.text*) *(.rodata*) }
 .data 0x4039ffe0 : { *(.data*) *(.bss*) *(COMMON) }
}
ASSERT(_resident_sha==0x4039eec0,"SHA vector address")
ASSERT(ADDR(.text)+SIZEOF(.text)<=0x4039ffe0 && SIZEOF(.data)==0,"resident overflow")
initial_resume = 0x400b4641;
stock_directory = 0x400f0198;
dir_resume = 0x400efd2b;
jpeg_pub_resume = 0x400efd3a;
post_resume = 0x400534a5;
menu_resume = 0x400b4653;
menu_wait = 0x400b4648;
menu_close = 0x400b4829;
stock_menu_run = 0x400b4589;
menu_after_run = 0x400aaadd;
reserve_service = 0x4004b262;
release_service = 0x4004b845;
entry_continue = 0x4010a5ee;
cleanup_continue = 0x4010a65c;
idle_handled = 0x400a2f71;
idle_wait = 0x400a2f36;
stock_idle_check = 0x400a80ba;
stock_picture_continue = 0x400b9256;

matrix_resume = 0x40046aa4;
stock_tone_resume = 0x40041ed4;

stock_allocate_jpeg = 0x400f0056;
allocate_resume = 0x400efd0c;
