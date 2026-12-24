/* DV2D52-D develop kernel tables (compact-1read, DVBENCH3-D kernel A). The pixel loops and the color conversion are in krow.s.
   Bit-exact with DV2D35's render_worker_row followed by tile_row. It is the combination the
   body comparison of DV2D43-D pointed to: 64x64 blocks, conversion tables read through the
   cached window, the DV2D42-D lookup and the fast multiply.
   memo[cr&31][cb&31][y]: c0 | c1<<8 | tag<<16 | c2<<24, tag = cr>>5 | (cb>>5)<<3,
   EMPTY never matches. curve/edge: see krow.s. Every store is uncached. Curve and edge are
   written only before the frame, so they may be read through the cached window. */
typedef unsigned char B;
typedef unsigned U;
#define KSIZE_BYTES 1882752u
#define HEAD_AT 1882112u
#define EMPTY 0x00800000u
/* see host */                 /* uncached address + WINDOW = cached address */
enum { CURVE=8, MATRIX=776, CUBE=794 };
/* Workspace, in bytes. An edge entry is 16 bytes, one cache line. DVTILES.DAT is loaded at 0,
   where edge is built once the noise table exists. */
enum { NODES=9*8*256, CURVE_BYTES=3*256*2*4, NOISE_BYTES=4*1024*32*4, MEMO_BYTES=32*32*256*4, MAP_BYTES=51*39*4,
       CURVE_AT=295040, NOISE_AT=301184, MEMO_AT=825472, MAP_AT=1874048 };
_Static_assert(NODES*16<=CURVE_AT && CURVE_AT+CURVE_BYTES==NOISE_AT && NOISE_AT+NOISE_BYTES==MEMO_AT &&
               MEMO_AT+MEMO_BYTES==MAP_AT && MAP_AT+MAP_BYTES<=HEAD_AT,"workspace layout");
typedef struct { const B *grain; U groups; } Segment;
/* Field order is shared with krow.s (K_* offsets). */
typedef struct {
    U y, cols, width, grain;
    const U *noise, *map;
    U *memo;
    const U *curve, *edge;
    U misses;                              /* color conversions, for DVTIME.TXT */
    U window;                              /* 1: the cached window shows curve and edge as stored, 0: read uncached */
    U rows;                                /* of the frame */
    const Segment *segs; U count,step;
    void (*block)(U*,void*); U pad[16];
    Segment list[64];
} KHead;
typedef U KScratch;
#define HEAD(s) ((KHead*)((U)(s)+HEAD_AT))
_Static_assert(sizeof(KHead)==128+512 && HEAD_AT+sizeof(KHead)==KSIZE_BYTES,"KSIZE in app.h");


#include "module_abi_v1.h"
void cache_tables(void *s,const HostV1 *host){
 KHead *h=HEAD(s);
 E300CacheV1 c={sizeof c,(const void*)h->edge,(const void*)h->curve,NODES*16,804};
 h->window=host->call(E300_CACHE_TABLES,&c,sizeof c)==0;
 if(h->window){h->edge=(const void*)c.edge;h->curve=(const void*)c.curve;}
}
static inline int coeff(const B *p) { return p[0]+256*(signed char)p[1]; }
/* Entry 3 of DVTRACE.MOD, called by the JPEG worker in pixels.c. level 0..3; width 3264 or 2272. */
extern void ksegs(U*,void*),kplain(U*,void*),ksegs_matrix(U*,void*),kplain_matrix(U*,void*);
void kernel_prepare(KScratch *s, const B *p, U level, U seed, U width) {
    U *noise=s+NOISE_AT/4,*map=s+MAP_AT/4,*curve=s+CURVE_AT/4,*memo=s+MEMO_AT/4;
    if(level) {
        U shift=level==3?3:6-level;        /* (r*amp+64)>>7 with amp 16, 8, 4 */
        for(U t=0;t<1024;t++) {
            const U *r=s+t*16;
            B row[132];                    /* grain + 16, so every byte is 0..32 */
            for(U j=0;j<64;j+=4) {
                U v=r[j>>2];
                for(U k=0;k<4;k++,v>>=8)
                    row[j+k]=row[j+k+64]=(B)((((signed char)v+(1<<(shift-1)))>>shift)+16);
            }
            for(U k=0;k<4;k++) row[128+k]=row[k];
            for(U phase=0;phase<4;phase++) {
                U *out=noise+(phase*1024+t)*32;
                const B *n=row+phase;
                for(U j=0;j<32;j++,n+=4) out[j]=n[0]|((U)n[2]<<8)|((U)n[1]<<16)|((U)n[3]<<24);
            }
        }
        for(U i=0;i<51*39;i++) {
            U v=seed+i*0x9e3779b9u; v=(v^(v>>16))*0x7feb352du; v=(v^(v>>15))*0x846ca68bu; map[i]=v^(v>>16);
        }
    }
    /* Grading cube interpolated along Cr; each word holds the Cb corners c and c+1. */
    U *e=s;
    for(U node=0;node<9;node++) for(U cell=0;cell<8;cell++) {
        const signed char *n=(const signed char*)p+CUBE+27*(9*node+cell);
        for(U seg=0;seg<8;seg++,n+=3) for(U k=0;k<3;k++) {
            /* weight 8*(cr&31)+((cr+16)>>5): starts at seg, one more step at cr&31 == 16 */
            int da=n[k+3]-n[k],db=n[k+30]-n[k+27],a=256*n[k]+(int)seg*da,b=256*n[k+27]+(int)seg*db;
            U *out=e+seg*32*4+k;
            for(U i=0;i<32;i++,out+=4) {
                if(i==16) { a+=da; b+=db; }
                *out=((U)a&0xffff)|((U)b<<16);
                a+=8*da; b+=8*db;
            }
        }
        e+=256*4;
    }
    /* s0,s1,s2 = matrix column x curve value (128 for rounding in the first table).
       word 0 = s0 + (s2>>10)<<20, word 1 = s1 + (s2&1023)<<20. Exact while every row of
       the matrix sums to less than 8.0 in absolute value; the shipped recipes stay below 1.7. */
    for(U i=0;i<768;i++) ((B*)curve)[i]=p[CURVE+i];
    static const int xtra[9]={261,-2,0,0,260,0,-1,-2,263};
    int match=1;
    for(U i=0;i<9;i++){
        int v=coeff(p+MATRIX+2*i);
        curve[192+i]=(U)v;
        if(v!=xtra[i])match=0;
    }
    for(U *q=memo,*end=q+32*32*256;q!=end;q+=8) {
        q[0]=EMPTY;q[1]=EMPTY;q[2]=EMPTY;q[3]=EMPTY;q[4]=EMPTY;q[5]=EMPTY;q[6]=EMPTY;q[7]=EMPTY;
    }
    KHead *h=HEAD(s);
    h->y=0; h->cols=(width+63)>>6; h->width=width; h->grain=level; h->rows=width*3/4;
    h->noise=noise; h->map=map; h->memo=memo; h->curve=curve; h->edge=s; h->misses=0;
    h->block=level?(match?ksegs:ksegs_matrix):(match?kplain:kplain_matrix);
    h->segs=h->list;h->pad[0]=0;

}

/* Called once per row, in order, with the row already in place. Waits until 64 rows (or the
   last ones) are there, then develops them together, one grain tile after another. */
void kernel_row(U *dst, KScratch *s) {
    KHead *h=HEAD(s);
    U y=h->y,pairs=h->width/2,rows=(y&63)+1,first=y&~63u;
    h->y=y+1;
    if(rows!=64 && y+1!=h->rows) return;
    dst-=(rows-1)*pairs;
    const U *map=h->map+(y>>6)*h->cols;
    for(U x=0;x<pairs;x+=32) {
        U n=pairs-x<32?pairs-x:32,v=h->grain?*map++:0;
        const B *tile=(const B*)h->noise+(((v>>4)&3)<<17)+((v&15)<<13)+((v>>4)&60);
        U row=((v>>10)+first)&63;
        for(U i=0;i<rows;i++) { h->list[i].grain=tile+(row<<7); h->list[i].groups=n/4; row=(row+1)&63; }
        h->count=rows; h->step=(pairs-n)*4;
        h->block(dst+x,h);
    }
}


void kernel_set_mono(void *s,U enabled){HEAD(s)->pad[0]=enabled;}
