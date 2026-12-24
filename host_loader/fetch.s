.text
.global _ml_native_read,_ml_wait
_ml_native_read:
 add -4,sp
 mov d0,a0
 call stock_io_read,[d2,a2,a3],16
 ret [],4
_ml_wait:
        mov a0,a2
        mov (0xb00f6d70),d0
        cmp 0,d0
        beq wait_shared
        mov (0xb00f6d28),a0
        mov (8176,a0),d0
        cmp 1,d0
        beq page_wait
        cmp 0,d0
        beq wait_shared
        mov d0,d1
        mov (8,a2),a0
        mov (12,a0),d0
        sub d1,d0
        cmp 2048,d0
        bcs wait_confirm
        bra wait_shared
page_wait:
        mov a0,d1
        add 8703,d1
        and -512,d1
        add 3072,d1
        mov (8,a2),a0
        mov (12,a0),d0
        sub d1,d0
        cmp 1024,d0
        bcs wait_confirm
wait_shared:
        mov (0xb00f6d5c),d0
        cmp 1,d0
        bne wait_stock
        mov (8,a2),a0
        mov (12,a0),d0
        mov (0xb00f6d60),d1
        cmp d1,d0
        bcs wait_stock
        sub d1,d0
        mov (0xb00f6d64),d1
        cmp d1,d0
        bcc wait_stock
wait_confirm:
        movhu (14,a2),d0
        cmp 1,d0
        beq wait_complete
        mov (0xb00f6d70),d0
        cmp 0,d0
        bne wait_more59
        mov (0xb00f6d2c),d0
        add 1,d0
        mov d0,(0xb00f6d2c)
        cmp 66,d0
        bcs wait_more59
        mov 2,d0
        mov d0,(0xb00f6d5c)
        mov -1,d0
        mov a2,a0
        ret [a2],8
wait_more59:
        mov a2,a0
        call stock_io_wait,[a2],8
        bra wait_confirm
wait_complete:
        movhu (12,a2),d0
        mov a2,a0                 /* Displaced mov (outer A2),A0 at 400C1131. */
        ret [a2],8
wait_stock:
        mov a2,a0
        call stock_io_wait,[a2],8
        mov a2,a0
        ret [a2],8

