/* CPU clock source select, 0x9880000C bits 25-24: 3 is stock, 2 the faster source that
   DV2D36OC1 ran on the body (nominally 84 MHz, not measured). PLL and SDRAM registers stay
   as they are. The select is global: other tasks and interrupts run faster too meanwhile. */
typedef unsigned U;
#define SOURCE (*(volatile U*)0x9880000cu)
#define SELECT (3u<<24)
static inline U lock(void){U psw;__asm__ volatile("mov psw,%0\n\tand 0xf7ff,psw\n\tnop\n\tnop":"=d"(psw)::"cc","memory");return psw;}
static inline void unlock(U psw){__asm__ volatile("mov %0,psw"::"d"(psw):"cc","memory");}
/* Both return the select in force afterwards. */
U clock_fast(void){
 U psw=lock(),v=SOURCE;
 if((v&SELECT)==SELECT){
    U fast=(v&~SELECT)|(2u<<24);
    SOURCE=fast;
    if(SOURCE!=fast)SOURCE|=SELECT;
 }
 v=SOURCE;unlock(psw);return (v&SELECT)>>24;
}
U clock_stock(void){
 U psw=lock(),v=SOURCE;
 if((v&SELECT)==(2u<<24))SOURCE=v|SELECT;
 v=SOURCE;unlock(psw);return (v&SELECT)>>24;
}
