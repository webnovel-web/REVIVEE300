.section .entry,"ax"
.global dev_module
dev_module:
.ascii "E3D2"
.long 2
.long 0
.long 2994
.long _key-dev_module
.long _shot-dev_module
.long _published-dev_module
.long _work-dev_module
.long bitmap-dev_module
.long _bind_image-dev_module
.long _primary-dev_module
.long _schedule-dev_module
.long _finalize_orf-dev_module
.long _save_gate-dev_module
.long _legacy-dev_module
.long _directory-dev_module
.long _save_post-dev_module
.long _save_enter-dev_module
.long _menu_poll-dev_module
.long _menu_done-dev_module
.long _menu_enter-dev_module
.long _menu_initial_state-dev_module
.long _clock_check-dev_module
.long _drive_bitmap-dev_module
.long _pair_published-dev_module
.long _prepare_output-dev_module
.text
bitmap:
/* Raster font is validated at mount and held in workspace. */
.global _module_base,_irq_lock,_irq_unlock
_module_base:
 mov (0xb00f6d70),d0
 rets
_irq_lock:
 mov psw,d0
 and 0xf7ff,psw
 rets
_irq_unlock:
 mov d0,psw
 rets
