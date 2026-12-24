#include "app.h"
/* The stock JPEG saver holds its save lock across this call. */
struct entry_check {char name[12];U count,bytes,head;};
extern U bc_lookup(U *);
extern void entry_bridge(void);
U check_entry(struct entry_check *m,const U *w){
 const B *e=(const B*)w[0];
 if((e[11]&0x18)||!same(e,m->name,11))return 0;
 m->count++;m->bytes=e[28]+(e[29]<<8)+(e[30]<<16)+((U)e[31]<<24);
 m->head=e[26]+(e[27]<<8)+(e[20]<<16)+((U)e[21]<<24);
 return 0;
}
static int scan(U folder,struct entry_check*m){
 U q[32];for(U i=0;i<32;i++)q[i]=0;q[0]=(U)m;q[1]=1;q[2]=folder;q[4]=(U)"???????????";q[10]=(U)entry_bridge;
 m->count=0;return bc_lookup(q)==0 && A->mount==SH[7];
}
/* NULL request resolves an interrupted transaction. No writes on a failed
   scan, duplicate name, empty cluster or unexpected length. */
U aux_tx(const U*r,int (*checkpoint)(void)){
 App*a=A;Output*o=&a->disk.output;
 struct entry_check entry;
 if(!r){
    if(o->slot>a->disk.count || !o->bytes || !o->folder)return 0;
    copy(entry.name,o->stem,8);copy(entry.name+8,"JPG",4);
    if(!scan(o->folder,&entry))return 0;
    if(!entry.count)return 1;
    return entry.count==1 && entry.head>=2 && entry.bytes==o->bytes?2:0;
 }
 if(A->mount!=SH[7]||!A->converted||((const H*)r)[32]||((const H*)r)[33]!=1)return 0x2d80;
 const U *node=(const U*)r[5];if(!node||!node[2]||!r[9])return 0x2d80;
 U folder=((const U*)node[2])[8];
 copy(entry.name,(B*)node+12,8);copy(entry.name+8,"JPG",4);
 for(U i=0;i<8;i++){
    U c=(B)entry.name[i];if(!((c>='0'&&c<='9')||(c>='A'&&c<='Z')||c=='_'))return 0x2d80;
 }
 if(!scan(folder,&entry)||entry.count||A->mount!=SH[7])return 0x2d80;

 {
    if(!folder||o->slot||!a->active_slot||a->active_slot>a->disk.count)return 0x2d80;
    o->folder=folder;o->bytes=r[9];copy(o->stem,entry.name,8);
    o->slot=a->active_slot;
    /* Both banks must carry the intent before any JPEG can be published.
       A torn completion write then falls back to a recoverable page. */
    if(!checkpoint()||!checkpoint())return 0x2d80;
 }
 copy(a->log.output,entry.name,8);a->log.output[8]=0;
 return 0;
}
