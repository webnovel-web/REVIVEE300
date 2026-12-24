.global _bc_lookup
_bc_lookup:
 add -4,sp
 mov d0,a0
 call stock_lookup,[d2,a2,a3],16
 ret [],4
.global _entry_bridge
_entry_bridge:
 add -16,sp
 mov (a0),d0
 mov a1,d1
 calls _check_entry
 add 16,sp
 rets


/* The stock table task (400bdb04) echoes message[1] and message[3].
   Exactly one request may be outstanding. Never reuse an unacknowledged
   stack buffer. The unit halfword stays valid throughout the module life. */
.text
.balign 4
.unit_zero: .long 0
.global _close_table
_close_table:
 add -52,sp
 call qid,[],4
 cmp 0,d0
 ble .reject
 mov d0,(4,sp)
 mov 1,d1
 mov 12,a0
 call qcreate,[d2],8
 cmp 0,d0
 blt .reject
 mov (0xb00f6d28),a1
 mov (8180,a1),d0
 inc d0
 bne .seq
 inc d0
.seq:
 mov d0,(8180,a1)
 mov d0,(8,sp)
 mov 4,d0
 mov d0,(12,sp)
 mov .unit_zero,a0
 mov a0,(16,sp)
 mov sp,a0
 inc4 a0
 mov a0,(20,sp)
 mov 16,d0
 mov d0,(24,sp)
 mov -1,d0
 mov d0,(28,sp)
 mov sp,a0
 add 20,a0
 mov 0x22419a12,d0
 call qsend,[d2],8
 cmp 16,d0
 bne .unsent
 mov sp,a0
 add 32,a0
 mov a0,(20,sp)
 mov 12,d0
 mov d0,(24,sp)
.poll:
 clr d0
 mov d0,(36,sp)
 mov d0,(40,sp)
 mov -1,d0
 mov d0,(32,sp)
 mov (4,sp),d0
 mov sp,a0
 add 20,a0
 call qrecv,[d2],8
 cmp 12,d0
 bne .poll
 mov (36,sp),d0
 mov (8,sp),d1
 cmp d1,d0
 bne .poll
 mov (40,sp),d0
 mov (16,sp),d1
 cmp d1,d0
 bne .poll
 mov (32,sp),d0
 exthu d0
 bra .close
.unsent:
 mov 0x2d80,d0
.close:
 mov d0,(44,sp)
 mov (4,sp),d0
 call qdelete,[],4
 cmp 0,d0
 blt .reject
 mov (44,sp),d0
 add 52,sp
 rets
.reject:
 mov 0x2d80,d0
 add 52,sp
 rets
