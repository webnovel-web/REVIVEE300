import struct,hashlib
def build_aux(d,w,tool,report=False):
    objs=[]
    for name in (['report'] if report else ['aux_display','drive','timing','clock','tx','legacy_aux']):
        # The develop kernel is the hot path: build it for speed, the rest for size.
        tool('cc1','-quiet','-O2' if name=='kernel' else '-Os','-Wall','-Werror','-ffreestanding','-fno-builtin','-fno-jump-tables','-I'+d.as_posix(),(d/(name+'.c')).as_posix(),'-o',name+'.s')
        tool('as',name+'.s','-o',name+'.o')
        objs.append(name+'.o')
    for name in ([] if report else ['txasm']):tool('as',(d/(name+'.s')).as_posix(),'-o',name+'.o');objs.append(name+'.o')
    (w/'aux.s').write_text(""" .section .entry,"ax"
.global aux
aux:
.long _aux_draw-aux,_aux_stage-aux,_aux_finish-aux,_aux_prepare-aux,_aux_row-aux,_drive_picture-aux,_aux_tx-aux,_legacy_aux-aux,_close_table-aux
.text
.global _rtc_sample
_rtc_sample:
 mov d0,a0
 add -4,sp
 call rtc_read,[],4
 ret [],4
.global _ui_property,_ui_lang
_ui_property:
 add -4,sp
 clr d1
 call stock_property,[d2],8
 ret [],4
_ui_lang:
 add -4,sp
 mov 0x85e1,d0
 clr d1
 mov 0,a0
 call stock_prop_get,[d2,d3],12
 extbu d0
 ret [],4
.global _icon_read
_icon_read:
 mov d0,a0
 add -4,sp
 call stock_io_read,[d2,a2,a3],16
 ret [],4
.global _aux_ticks,_aux_sleep,_aux_wake
_aux_ticks:
 add -4,sp
 call stock_ticks,[],4
 ret [],4
_aux_sleep:
 add -4,sp
 call stock_sleep,[],4
 ret [],4
/* wake_ui in services.s: the mailbox of the menu task, not stock_post. */
_aux_wake:
 mov 0x04000060,d0
 clr d1
 mov 0,a0
 add -4,sp
 call stock_signal,[],36
 ret [],4
""")
    if report:
        (w/'aux.s').write_text(' .section .entry,"ax"\n.global aux\naux:\n.long _report_finish-aux\n')
    tool('as','aux.s' ,'-o','aux.o')
    def link(base):
        (w/'aux.ld').write_text(f'stock_lookup = 0x400c256f; qid = 0x4013938d; qcreate = 0x4013948d; qdelete = 0x4013949b; qsend = 0x401394b1; qrecv = 0x401394a6; rtc_read=0x4003c353; stock_property = 0x40076025; stock_prop_get = 0x40051a3b; stock_ticks = 0x40139383; stock_sleep = 0x4013942d; stock_signal = 0x40052ac5; stock_io_read = 0x400c0188; SECTIONS {{ . = {base}; .text : {{ *(.entry) *(.text*) *(.rodata*) . = ALIGN(4); }} .data : {{ *(.data*) *(.bss*) *(COMMON) }} }} ASSERT(SIZEOF(.data)==0,"aux data")'.replace('rtc_read=','rtc_read = '))
        tool('ld','--no-relax','--emit-relocs','-T','aux.ld','aux.o',*objs,'-o','aux.elf')
        tool('objcopy','-O','binary','-j','.text','aux.elf','aux.bin')
        reloc=tool('objdump','-r','aux.elf').decode()
        return (w/'aux.bin').read_bytes(),[int(s[0],16) for line in reloc.splitlines() if len(s:=line.split())==3 and s[1] in ('R_MN10300_32','R_MN10300_PCREL32')]
    origin=0x70086000
    body,offsets=link(origin)
    second,_=link(origin+0x12340)
    fixes=[]
    for off in offsets:
        a,b=(struct.unpack_from('<I',x,off)[0] for x in (body,second))
        if a!=b:
            assert b-a in (0x12340,-0x12340)
            fixes.append(off|(0x8000 if b<a else 0))
    for i in range(18):
        base=(origin+i*16416+511)&~511
        check=bytearray(body)
        for f in fixes:
            off=f&32767
            struct.pack_into('<I',check,off,(struct.unpack_from('<I',body,off)[0]+(base-origin)*(-1 if f&32768 else 1))&0xffffffff)
        assert check==link(base)[0]
    data=body+b''.join(struct.pack('<H',f) for f in fixes)
    print('aux code',len(body),'relocations',len(data)-len(body))
    assert len(body)<=13824 and len(data)<=15360,len(data)   # ICON_AT of aux_display.c; base+15872 stays inside the 16416-byte block
    header=(f'#define AUX_SIZE {len(data)}u\n#define AUX_RELOC {len(body)}u\n#define AUX_FIXES {len(fixes)}u\nstatic const unsigned char aux_digest[]={{'+','.join(map(str,hashlib.sha256(data).digest()))+'};\n')
    (w/('report_image.h' if report else 'aux_image.h')).write_text(header.replace('AUX_','REPORT_').replace('aux_digest','report_digest') if report else header)
    return data
