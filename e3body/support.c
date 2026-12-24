#include "app.h"
#include "sha.h"
struct sha_services {
 void (*begin)(struct orf_sha *);
 int (*append)(struct orf_sha *,const B *,U);
 void (*end)(struct orf_sha *,B *);
};
#define SHA ((const struct sha_services*)0x4039eec0u)
extern U screen_alloc(U);extern void screen_free(U);
void *memset(void *p,int v,U n){B*s=p;while(n--)*s++=v;return p;}
U hash_ok(const B*p,U n,const B*digest){
 struct orf_sha h;B got[32];SHA->begin(&h);
 if(SHA->append(&h,p,n))return 0;
 SHA->end(&h,got);return same(got,digest,32);
}
/* Encode the indexed LCD plane as (count,value) pairs. A single
   block without a second block denotes a complete RLE snapshot. */
void unpaint(App*a){
 if(a->painted && a->backup[2]){
    for(U i=0;i<3;i++)copy((B*)a->painted+i*12800,(void*)a->backup[i],12800);
 }else if(a->painted && a->backup[0]){
    B *p=(B*)a->backup[0],*d=(B*)a->painted;
    U left=38400;
    for(U i=0;left && i<13168;i+=2){
       U n=p[i];if(!n||n>left)break;
       memset(d,p[i+1],n);d+=n;left-=n;
    }
 }
 a->painted=0;
 for(U i=0;i<3;i++)if(a->backup[i]){screen_free(a->backup[i]);a->backup[i]=0;}
}
int save_screen(App*a,U frame){
 if(frame==a->painted)return 1;
 unpaint(a);
 B *p=(B*)screen_alloc(13168),*s=(B*)frame;
 if(p){
    a->backup[0]=(U)p;
    U i=0;
    for(U j=0;j<13168 && i<38400;j+=2){
       B v=s[i++];U n=1;
       while(n<255 && i<38400 && s[i]==v){i++;n++;}
       p[j]=n;p[j+1]=v;
    }
    if(i<38400){
       /* High-entropy plane: retain the original full snapshot fallback. */
       for(i=0;i<3;i++){
          if(i)a->backup[i]=screen_alloc(13168);
          if(!a->backup[i]){unpaint(a);break;}
          copy((void*)a->backup[i],s+12800*i,12800);
       }
    }
 }
 a->painted=frame;return 1;
}
const B *payload(const B *p,U n,U *category){
    if(!p)return 0;
    *category=OTHER;
    if(n==NEW_BYTES){
        if(p[0]!='D'||p[1]!='V'||p[2]!='P'||p[3]!='2'||p[4]!=2||p[5]>=OTHER||p[6]!=8||p[7])return 0;
        *category=p[5];p+=8;
    }else if(n!=OLD_BYTES)return 0;
    if(p[0]!='D'||p[1]!='V'||p[2]!='P'||p[3]!='1'||p[4]!=1||p[5]!=9||p[6]||p[7])return 0;
    return p;
}

void copy(void *v,const void *p,U n){B*d=v;const B*s=p;while(n--)*d++=*s++;}
void zero(void *v,U n){B*d=v;while(n--)*d++=0;}
int same(const void *v,const void *p,U n){const B*d=v,*s=p;while(n--)if(*d++!=*s++)return 0;return 1;}
int live(void){return A->open && A->working_gen==A->generation && A->mount==SH[7];}
