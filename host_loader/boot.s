.text
.global _bc_mount,_bc_file_gate,_bc_alloc,_bc_root,_bc_lookup,_bc_send
.global _bc_collect_bridge,_bc_token
_bc_mount:
 call stock_mount_tail,[d2,d3],12
 add -8,sp
 mov d3,(4,sp)
 mov _bc_post,a1
 calls (a1)
 mov (4,sp),d0
 add 8,sp
 ret [d2,d3,a2,a3],24
_bc_file_gate:
 mov a0,a2
 mov (8,a2),d1
 cmp 0x57,d1
 bne stock_file
 mov (12,a2),d0
 cmp 0x33425455,d0
 bne stock_file
 mov (a2),d0
 cmp 0,d0
 bne stock_file
 mov (4,a2),d0
 cmp 0,d0
 bne stock_file
 add -4,sp
 mov _bc_worker,a1
 calls (a1)
 add 4,sp
 ret [a2],8
stock_file:
 clr d0
 jmp stock_file_resume
_bc_alloc:
 add -8,sp
 mov d0,(4,sp)
 call stock_heap_alloc,[],4
 mov a0,d0
 ret [],8
_bc_root:
 add -4,sp
 clr d0
 call stock_volume,[d2],8
 cmp 0,a0
 beq no_volume
 mov (24,a0),d0
 ret [],4
no_volume:
 mov -1,d0
 ret [],4
_bc_lookup:
 add -4,sp
 mov d0,a0
 call stock_lookup,[d2,a2,a3],16
 ret [],4
_bc_send:
 add -4,sp
 mov d1,a0
 call stock_send,[d2],8
 ret [],4
_bc_collect_bridge:
 mov (a0),d0
 mov a1,d1
 jmp _bc_collect
_bc_token:
 add -4,sp
 mov d0,a0
 mov (8,a0),a1
 calls (a1)
 ret [],4

.global _trial_free
_trial_free:
 mov d0,a0
 add -4,sp
 call stock_free,[d2],8
 ret [],4
