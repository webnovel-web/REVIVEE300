.text
.global _cf_root,_cf_token,_collect_file_bridge,_sector_io,_raw_command,_notify,_find_node,_get_option,_lcd_surface,_wake_ui,_present_editor
_cf_root:
 add -4,sp
 clr d0
 call stock_volume,[d2],8
 cmp 0,a0
 beq 1f
 mov (24,a0),d0
 ret [],4
1: mov -1,d0
 ret [],4
_cf_token:
 add -4,sp
 mov d0,a0
 mov (8,a0),a1
 calls (a1)
 ret [],4
_collect_file_bridge:
 add -16,sp
 mov (a0),d0
 mov a1,d1
 calls _collect_file
 add 16,sp
 rets
_sector_io:
 mov d0,a0
 add -4,sp
 call stock_io_read,[d2,a2,a3],16
 ret [],4
.global _prepare_header
_prepare_header:
 mov d0,a0
 add -8,sp
 mov a0,(4,sp)
 mov (0xb015118c),d0
 cmp 0,d0
 bne header_ready
 call stock_header_init,[],0
header_ready:
 mov (4,sp),a0
 call stock_header,[d2,d3,a2,a3],20
 ret [],8
_raw_command:
 mov d0,a0
 add -4,sp
 call stock_raw,[a2],8
 ret [],4
_notify:
 mov d1,a0
 add -4,sp
 call stock_send,[d2],8
 ret [],4
_find_node:
 mov d0,d1
 clr d0
 add -4,sp
 call stock_find,[d2,a2],12
 mov d0,a0
 ret [],4
_get_option:
 add -4,sp
 call stock_option,[],0
 ret [],4
_lcd_surface:
 add -4,sp
 movhu (0xb0119fc8),d0
 call stock_surface,[d2],8
 exthu d0
 cmp 0,d0
 beq 1f
 call stock_resolve,[d2,d3],12
 /* Active surface must resolve to a complete stock image-memory block. */
 mov 0x40148838,a0
 mov 31,d1
2: mov (a0),a1
 cmp d0,a1
 beq 1f
 inc4 a0
 add -1,d1
 bne 2b
 clr d0
1: ret [],4
/* Use the active stock menu composition. Do not change the stock layout ID. */
_present_editor:
 add -4,sp
 mov 0,a0
 mov a0,a1
 clr d0
 call stock_present,[d2,d3,a2,a3],36
 ret [],4
/* As stock does (29 callers) outside the menu task: a message to the mailbox the menu task
   sleeps on. stock_post from here would leave it asleep until some other message came, and
   would even take its messages out of the mailbox. */
_wake_ui:
 mov 0x04000060,d0
 clr d1
 mov 0,a0
 add -4,sp
 call stock_signal,[],36
 ret [],4
.global _pool_take,_pool_give,_device_take,_device_give,_reserve,_release,_native_produce,_native_encode
_pool_take:
 mov 0x2740ac46,d0
 mov -1,d1
 mov 0,a0
 add -4,sp
 call kernel_take,[d2],8
 ret [],4
_pool_give:
 mov 0x2740ac46,d0
 add -4,sp
 call kernel_give,[],4
 ret [],4
_device_take:
 mov -1,d0
 add -4,sp
 call stock_take,[d2],8
 ret [],4
_device_give:
 add -4,sp
 call stock_give,[],4
 ret [],4
_reserve:
 mov d1,a0
 add -4,sp
 call stock_reserve,[a2],8
 ret [],4
_release:
 add -4,sp
 call stock_release,[d2],8
 ret [],4
_native_produce:
 mov d0,a0
 add -4,sp
 call stock_device,[d2,d3,a2,a3],24
 ret [],4
_native_encode:
 mov d1,a0
 add -4,sp
 call stock_retry,[d2,d3,a2,a3],28
 ret [],4


.global _lookup_exact
_lookup_exact:
 mov d0,a0
 add -4,sp
 call stock_exact,[d2,d3,a2,a3],36
 ret [],4
.global _screen_alloc,_screen_free
_screen_alloc:
 add -8,sp
 mov d0,(4,sp)
 call stock_heap_alloc,[],4
 mov a0,d0
 ret [],8
_screen_free:
 mov d0,a0
 add -4,sp
 call stock_free,[d2],8
 ret [],4

.global _fs_request,_normal_directory
_fs_request:
 mov d0,a0
 add -4,sp
 call stock_fs,[d2,a2,a3],16
 ret [],4
_normal_directory:
 mov d0,a0
 add -4,sp
 call stock_directory,[d2,d3,a2,a3],40
 ret [],4
.global _wait_menu_event,_post_input
_wait_menu_event:
 add -4,sp
 call stock_menu_event,[d2,d3,a2,a3],84
 ret [],4
_post_input:
 add -4,sp
 call stock_post,[d2,d3,a2],32
 ret [],4

.global _property8141
_property8141:
 add -4,sp
 mov 0x8141,d0
 clr d1
 mov 0,a0
 call property_service,[d2,d3],12
 ret [],4

.global _edit_pair,_edit_read,_edit_mode
_edit_pair:
 mov d0,a0
 add -4,sp
 call stock_edit_pair,[a2],8
 ret [],4
_edit_read:
 add -4,sp
 call stock_edit_read,[d2,d3],12
 ret [],4
_edit_mode:
 add -4,sp
 call stock_edit_mode,[d2],8
 ret [],4

.global _read_clock,_open_date
_read_clock:
 mov d0,a0
 add -4,sp
 call stock_clock,[],4
 ret [],4
/* Menu page 13 as stock opens it while shooting (0x400a3e52): MENU also closes it. */
_open_date:
 mov d0,a0
 mov 0x02000085,d0
 mov 13,d1
 add -4,sp
 call stock_page,[d2,d3,a2],20
 ret [],4

/* Unit 0 only. Reverse the uncommitted reservation made by 400bd174.
   Return the private file node, close table request 3 with 4, then
   release the outstanding file-service lease with that status. */
.text
.global _abort_output
_abort_output:
 add -12,sp
 mov d0,a0
 call stock_return_node,[],0
 mov (0xb00f6d7c),a1

 calls (a1)
 exthu d0
 mov d0,(8,sp)
 mov d0,d1
 clr d0
 call stock_release_file,[d2],12
 mov (8,sp),d0
 ret [],12
