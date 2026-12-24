.text
.macro callback offset,skip
 mov (0xb00f6d70),a1
 cmp 0,a1
 beq \skip
 mov (\offset,a1),d1
 add d1,a1
.endm
.macro saved_callback offset,skip
 mov \offset,d1
 calls load_callback
 beq \skip
.endm
load_callback:
 mov (0xb00f6d70),a1
 cmp 0,a1
 beq 1f
 mov (d1,a1),d1
 add d1,a1
 cmp 0,a1
1: rets
.macro save
 add -32,sp
 calls save_regs
.endm
.macro restore
 calls restore_regs
 add 32,sp
.endm
save_regs:
 mov d0,(12,sp)
 mov d1,(16,sp)
 mov a0,(20,sp)
 mov a1,(24,sp)
 rets
restore_regs:
 mov (12,sp),d0
 mov (16,sp),d1
 mov (20,sp),a0
 mov (24,sp),a1
 rets
.global dv_key,dv_shot,dv_publish,dv_worker,dv_bind,dv_primary,dv_orf
dv_key:
 call stock_event,[d2,d3,a2,a3],84
 save
 cmp 0x02000085,d0
 bne normal_key59
 mov (0xb00f6d70),d1
 cmp 0,d1
 bne normal_key59
 mov 0x85,d1
 mov d1,(0xb00f6d38)
normal_key59:
 saved_callback 16,1f
 calls (a1)
 mov d0,(12,sp)
1: restore
 jmp key_resume
dv_shot:
 save
 saved_callback 20,1f
 mov (16,sp),d0
 calls (a1)
1: restore
 jmp stock_capture
dv_publish:
 call stock_publish,[a2,a3],40
 cmp 0,d0
 bne 2f
 save
 saved_callback 24,1f
 mov d2,d0
 mov d3,d1
 calls (a1)
1: restore
2: jmp publish_resume
dv_orf:
 save
 saved_callback 68,1f
 mov (20,sp),d0
 mov a2,d1
 add -12,d1
 calls (a1)
1: restore
 call stock_orf,[a2,a3],28
 save
 saved_callback 48,1f
 mov d0,d1
 mov a2,d0
 add -12,d0
 calls (a1)
1: restore
 jmp orf_resume

/* RAW+JPEG (DV2D50-D): the save dispatcher hands the same request to the pair writer 0x400F0FCA,
   which writes the ORF, registers it, then makes and registers the JPEG and publishes once at
   the end. Same calls around it as dv_orf; the ORF is taken at its own registration below. */
.global dv_pair,dv_pair_dir
dv_pair:
 save
 saved_callback 68,1f
 mov (20,sp),d0
 mov a2,d1
 add -12,d1
 calls (a1)
1: restore
 call stock_pair,[d2,d3,a2,a3],16
 save
 saved_callback 48,1f
 mov d0,d1
 mov a2,d0
 add -12,d0
 calls (a1)
1: restore
 jmp pair_resume
/* The ORF registration in the pair writer: entry (4,sp) of its frame, request block in a3. Once it
   is registered, what the RAW path reports at its publication goes to the module. */
dv_pair_dir:
 call stock_directory,[d2,d3,a2,a3],40
 cmp 0,d0
 bne 2f
 save
 saved_callback 96,1f
 mov (36,sp),d0
 mov a3,d1
 calls (a1)
1: restore
2: jmp pair_dir_resume
dv_worker:
 cmp 16,d0
 bne 2f
 mov (44,sp),d0
 cmp 0xd2,d0
 bne 2f
 mov (40,sp),d0
 cmp 0x325644,d0
 bne 2f
 mov (48,sp),d0
 mov (0xb00f6d28),d1
 cmp d1,d0
 bne 2f
 save
 saved_callback 28,1f
 calls (a1)
1: restore
 jmp worker_repeat
2: mov (44,sp),d0
 cmp 0,d0
 bne 3f
 jmp cmd_zero
3: jmp worker_resume
dv_bind:
 save
 saved_callback 36,1f
 mov a2,d0
 mov (40,sp),d1
 calls (a1)
 cmp 0,d0
 bne 2f
1: restore
 call stock_queue,[d2,d3,a2],68
 jmp queue_resume
2: restore
 mov 0x2d80,d0
 jmp queue_resume
dv_primary:
 save
 saved_callback 40,1f
 mov (20,sp),d1
 calls (a1)
 cmp -1,d0
 beq 1f
 mov d0,(12,sp)
 restore
 jmp primary_resume
1: restore
 call stock_primary,[d2,a2],12
 jmp primary_resume


.global dv_dir,dv_jpeg_pub
.macro may_save target,mask,frame,resume,publication
 save
 saved_callback 52,1f
 mov (20,sp),d0
 clr d1
 calls (a1)
 cmp 0,d0
 beq 1f
 mov d0,(12,sp)
 restore
 jmp \resume
1: restore
 .if \publication
 save
 mov (20,sp),a0
 call \target,\mask,\frame
 mov d0,(12,sp)
 cmp 0,d0
 bne 4f
 saved_callback 52,4f
 mov (20,sp),d0
 mov 1,d1
 calls (a1)
 mov d0,(12,sp)
4: restore
 .else
 call \target,\mask,\frame
 .endif
 jmp \resume
.endm
dv_dir:
 save
 saved_callback 60,1f
 mov (20,sp),d0
 calls (a1)
 mov d0,(12,sp)
 restore
 jmp dir_resume
1: restore
 call stock_directory,[d2,d3,a2,a3],40
 jmp dir_resume
dv_jpeg_pub:
 may_save stock_publish,"[a2,a3]",40,jpeg_pub_resume,1

.global dv_post
dv_post:
 save
 saved_callback 64,1f
 mov (20,sp),d1
 calls (a1)
1: restore
 call stock_send,[d2],8
 jmp post_resume

.global dv_menu_poll,dv_menu_run
dv_menu_poll:
 callback 72,1f
 add -12,sp
 mov a3,d0
 calls (a1)
 add 12,sp
 cmp -1,d0
 beq 2f
 cmp -2,d0
 beq 3f
 jmp menu_resume
1: call stock_event,[d2,d3,a2,a3],84
 jmp menu_resume
2: mov 2,d2
 jmp menu_close
3: clr d2
 jmp menu_wait
dv_menu_run:
 save
 saved_callback 80,8f
 mov (24,sp),d0
 mov sp,a0
 mov a0,d1
 # Caller SP minus the 24-byte native frame (save reserved 32).
 add 8,d1
 calls (a1)
8: restore
 call stock_menu_run,[d2,d3,a2,a3],24
 add -16,sp
 mov d0,(12,sp)
 saved_callback 76,1f
 calls (a1)
1: mov (12,sp),d0
 add 16,sp
 jmp menu_after_run

.text
.global dv_menu_initial
dv_menu_initial:
 save
 saved_callback 84,1f
 mov d2,d0
 mov sp,a0
 mov a0,d1
 add 32,d1
 calls (a1)
 mov d0,d2
1: restore
 cmp 1,d2
 beq 2f
 jmp initial_resume
2: jmp menu_close

/* Shooting idle loop, before it waits for an event. a2 is its object. */
.global dv_clock
dv_clock:
 save
 saved_callback 88,1f
 mov a2,d0
 calls (a1)
 cmp -1,d0
 beq 1f
 mov d0,(12,sp)
 restore
 jmp idle_handled
1: restore
 call stock_idle_check,[d2],16
 jmp idle_wait

/* Stock lookup of a picture: id in d0, descriptor returned in a0. The DRIVE icons 905, 906, 908 and
   909 may come from the module. */
.global dv_picture
dv_picture:
 save
3: cmp 905,d0
 bcs 1f
 cmp 910,d0
 bcc 1f
 cmp 907,d0
 beq 1f
 saved_callback 92,1f
 mov (12,sp),d0
 calls (a1)
 cmp 0,d0
 beq 1f
4: mov d0,(20,sp)
 restore
 ret [d2,d3,a2],16
1: restore
 mov d1,d3
 mov d0,d2
 mov 0,a2
 cmp 1079,d2
 jmp stock_picture_continue

/* RAW command 22 in a2, entered by every caller. The private command of DV sits at RAW_JOB
   (app.h). Stock releases the entry reservation of the command, works, and reserves it again at
   the end. For the private one: no release without a handle, and no second reservation unless
   the release succeeded. */
private_test:
 mov (0xb00f6d28),a1
 add 8080,a1
 cmp a2,a1
 rets
.global entry_release,cleanup_reservation
entry_release:
 calls private_test
 bne 1f
 mov 1,d1
 movbu d1,(84,a2)
 cmp 0,d0
 beq 2f
1: call release_service,[d2],8
 calls private_test
 bne 2f
 mov d0,(80,a2)
2: jmp entry_continue
cleanup_reservation:
 calls private_test
 bne 1f
 mov 2,d1
 movbu d1,(84,a2)
 movhu (8,a2),d1
 cmp 0,d1
 beq 2f
 mov (80,a2),d1
 cmp 0,d1
 bne 2f
1: call reserve_service,[a2],8
2: jmp cleanup_continue

.global dv_prepare
dv_prepare:
 save
 saved_callback 100,1f
 mov (20,sp),d0
 calls (a1)
 cmp 0,d0
 beq 1f
 mov d0,(12,sp)
 restore
 jmp allocate_resume
1: restore
 call stock_allocate_jpeg,[a2,a3],12
 jmp allocate_resume
