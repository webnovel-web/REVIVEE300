#include "recipe.h"
/* DV01, full-range Y0 Cb Y1 Cr. Each call owns a packed, active span. */
typedef unsigned char byte;
typedef unsigned int word;
enum { CURVE=8, MATRIX=776, CUBE=794, GRAIN=2981, SIZE=2986 };
struct strip {
    byte *pixels;
    word capacity, pairs, first_pair;
    const byte *preset;
    word preset_bytes;
};
int clip(int n) { return n<0 ? 0 : n>255 ? 255 : n; }

static int q8(int x) { return (x+128)>>8; }
static int coeff(const byte *p) { return p[0]+256*(signed char)p[1]; }

extern void rgb_delta(const byte *,int,int,int,int *,const short *);
extern void grade_fast(const short *,int *);
/* Interpolate the Cr edges in Q8, then Cb in Q16. Keep every bit
   until the final Q24 rounding, including at the upper endpoint. */
static int plane(const signed char *node, int cb, int cr) {
    int lower = node[0]*256 + (node[3]-node[0])*cr;
    int upper = node[27]*256 + (node[30]-node[27])*cr;
    return lower*256 + (upper-lower)*cb;
}
static void grade(const byte *p,int *c) {
    unsigned base=0;
    int f[3];
    for(unsigned i=0;i<3;i++) {
        unsigned value = c[i];
        /* round(8*value/255) increases at 16,48,...,240. */
        base=base*9+(value>>5);
        f[i]=8*(value&31)+((value+16)>>5);
    }
    const signed char *node=(const signed char *)(p+CUBE+3*base);
    for(unsigned k=0;k<3;k++) {
        int lower=plane(node+k,f[1],f[2]);
        int upper=plane(node+243+k,f[1],f[2]);
        int sum=lower*(256-f[0])+upper*f[0];
        c[k]=clip(c[k]+((sum+(1<<23))>>24));
    }
}
static int luma(unsigned color,word index,word seed,unsigned amplitude) {
    int y=(byte)color;

    word x=index^seed;
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16;
    return clip(y+q8(((int)(x>>23)-256)*(int)amplitude));
}
/* Low byte is Y; chroma lanes have space for an exact two-pixel sum. */
static word color(const byte *p,const short *matrix,ColorEntry *table,
                  unsigned chroma,unsigned y) {
    unsigned key=(chroma<<8)+y;
    ColorEntry *e=table ? table+((key*2654435761u)>>16) : 0;
    if(e && e->tag==key+1) return e->color;
    int c[3];
    rgb_delta(p,y,(int)(chroma>>8)-128,(int)(chroma&255)-128,c,matrix);
    if(table)grade_fast((const short*)(table+COLOR_ENTRIES),c);else grade(p,c);
    word value=c[0]+(c[1]<<8)+((word)c[2]<<20);
    if(e){e->color=value;e->tag=key+1;}
    return value;
}
static word read_pair(const byte *p) {
    typedef word AliasWord __attribute__((may_alias));
    if(!((word)p&3))return *(const AliasWord*)p;
    return p[0]|(word)p[1]<<8|(word)p[2]<<16|(word)p[3]<<24;
}
/* The worker reads packed 32-bit pairs. The public strip entry also
   accepts byte-aligned spans, including ones from legacy callers. */
static __attribute__((always_inline)) inline word pixel_pair(const byte *p) {
    word value;
    if ((word)p & 3u) return read_pair(p);
    __asm__("mov (%1),%0" : "=d"(value) : "a"(p) : "memory");
    return value;
}
static unsigned render(const struct strip *s,int strength,ColorEntry *table) {
    unsigned category;
    if(!s)return 1;
    const byte *p=payload(s->preset,s->preset_bytes,&category);
    if(!p)return 1;
    if(!s->pixels || s->pairs>s->capacity/4 || s->first_pair>0x80000000u ||
       s->pairs>0x80000000u-s->first_pair) return 2;
    word seed=read_pair(p+GRAIN+1);
    short matrix[9];
    for(unsigned i=0;i<9;i++) matrix[i]=coeff(p+MATRIX+2*i);
    unsigned amplitude=strength<0?p[GRAIN]:(unsigned)strength;
    byte *dst=s->pixels;
    word index=s->first_pair*2;
    word remaining=s->pairs;
    word next=remaining?pixel_pair(dst):0;
    while(remaining) {
        word pair=next;
        unsigned y0=(byte)pair, y1=(byte)(pair>>16), cb=(byte)(pair>>8), cr=pair>>24;
        unsigned chroma=cb*256+cr;
        word first=color(p,matrix,table,chroma,y0);
        word second=y1==y0?first:color(p,matrix,table,chroma,y1);
        word avg=((first>>8)+(second>>8)+0x1001u)>>1;
        do {
            dst[0]=amplitude?luma(first,index,seed,amplitude):(byte)first;dst[1]=avg;
            dst[2]=amplitude?luma(second,index+1,seed,amplitude):(byte)second;dst[3]=avg>>12;
            dst+=4;index+=2;
        } while(--remaining && (next=pixel_pair(dst))==pair);
    }
    return 0;
}
unsigned develop_strip(const struct strip *s){return render(s,-1,0);}
unsigned recipe_render_cached(byte*p,word pairs,word first,const byte*recipe,word len,word grain_level,ColorEntry *table){
    struct strip s={p,4*pairs,pairs,first,recipe,len};
    if(grain_level>3)return 1;
    return render(&s,grain_level==3?16:grain_level*4,table);
}
unsigned trial_canary(void) { return 0x41325452u; }
unsigned trial_init(void) { return 0; }








/* Native worker rows are aligned packed Y0/Cb/Y1/Cr. Grain is applied by
   tile_row after color conversion, so the packed color is reusable on both paths. */
static __attribute__((always_inline)) inline void worker_impl(U *dst,U count,const B *p,RenderScratch *scratch,U grain){
    if(!count)return;
    short matrix[9];
    for(U i=0;i<9;i++)matrix[i]=coeff(p+MATRIX+2*i);
    U *end=dst+count;
    U pair=*dst;
    for(;;){
        ColorEntry *entry=grain?0:&scratch->pairs[(pair*2654435761u)>>19];
        U value;
        if(entry && pair && entry->tag==pair){
            value=entry->color;
        }else{
            U uv=(pair&0xff00u)+(pair>>24);
            U y0=(B)pair,y1=(B)(pair>>16);
            U first=color(p,matrix,scratch->colors,uv,y0);
            U second=y0==y1?first:color(p,matrix,scratch->colors,uv,y1);
            U avg=((first>>8)+(second>>8)+0x1001u)>>1;
            value=(U)(B)first|((U)(B)avg<<8)|((U)(B)second<<16)|((U)(B)(avg>>12)<<24);
            if(entry){entry->color=value;entry->tag=pair;}
        }
        *dst++=value;
        if(!grain){
            while(end-dst>=4 && ((dst[0]^pair)|(dst[1]^pair)|(dst[2]^pair)|(dst[3]^pair))==0){
                dst[0]=dst[1]=dst[2]=dst[3]=value;
                dst+=4;
            }
        }
        while(dst!=end && *dst==pair)*dst++=value;
        if(dst==end)return;
        pair=*dst;
    }
}
/* Select once per row so the compiler can remove both no-grain branches
   from the nonzero-grain pair loop. */
void render_worker_row(U *dst,U count,const B *p,RenderScratch *scratch,U grain){
    if(grain)worker_impl(dst,count,p,scratch,1);
    else worker_impl(dst,count,p,scratch,0);
}
extern void zero(void*,U);
void prepare_render(RenderScratch *s,const B *p,U level,U seed){
 for(U cell=0;cell<81;cell++)for(U cr=0;cr<256;cr++){
   const signed char *n=(const signed char*)p+794+27*cell+3*(cr>>5);
   int frac=8*(cr&31)+((cr+16)>>5);
   for(U k=0;k<3;k++)s->edge[(cell*256+cr)*3+k]=256*n[k]+(n[k+3]-n[k])*frac;
 }
 if(!level){zero(s->pairs,sizeof(s->pairs));return;}
 int amp=level==3?16:level*4;
 for(U i=0;i<65536;i++)s->tiles[i]=(s->tiles[i]*amp+64)>>7;
 for(U i=0;i<51*39;i++){
  U v=seed+i*0x9e3779b9u;v=(v^(v>>16))*0x7feb352du;v=(v^(v>>15))*0x846ca68bu;s->map[i]=v^(v>>16);
 }
}
void tile_row(RenderScratch *s,B *pixel,U y,U width){
 U columns=(width+63)>>6;
 const U *map=s->map+(y>>6)*columns;
 while(width){
  U v=*map++,n=width<64?width:64;
  const signed char *row=s->tiles+((v&15)<<12)+(((y+(v>>10))&63)<<6);
  U phase=(v>>4)&63;
  /* Process up to the tile boundary, then restart at its first column. */
  U left=n;
  while(left){
      U span=64-phase;
      if(span>left)span=left;
      const signed char *noise=row+phase,*end=noise+span;
      do{
          int v=*pixel+*noise++;
          if((U)v>255)v=v<0?0:255;
          *pixel=v;pixel+=2;
      }while(noise!=end);
      left-=span;phase=0;
  }
  width-=n;
 }
}
