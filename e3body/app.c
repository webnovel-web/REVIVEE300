#include "app.h"
#include "interface59.h"
#include "asset.h"
enum {QMAGIC=0x32515644, CMAGIC=0x32435644, KEY=0x02000000, DEL=KEY+0x86,MENU=KEY+0x85};
enum {REDRAW=0x04000060};

static U crc_step(U v,const B *p,U n){
 while(n--){v^=*p++;for(U i=0;i<8;i++)v=(v>>1)^((0-(v&1))&0xedb88320u);}return v;
}
static U crc(const B*p,U n){return ~crc_step(~0u,p,n);}
/* The stock updater selects numbered firmware files. Use the normal
   exact 8.3 lookup and sector read used by the JD preset loader. */
extern U fs_request(U*),cf_root(void),cf_token(const U*);
extern void collect_file_bridge(void);
struct Match { const char *name; U count,size,token; };
U collect_file(struct Match *m,const U *w){
 const B *e=(const B*)w[0];
 if((e[11]&0xde)||!e[0]||e[0]==0xe5)return 0;
 while(m->name && !same(e,m->name,11))m++;
 if(!m->name)return 0;
 m->count++;m->size=e[28]|((U)e[29]<<8)|((U)e[30]<<16)|((U)e[31]<<24);
 m->token=cf_token(w);return 0;
}
static U lookup_files(const char *pattern,struct Match *m){
 U root=cf_root();
 if(root==~0u||A->mount!=SH[7])return 0x10;
 U q[17]={(U)m,1,root,(U)"DEVELOP    ",(U)pattern};
 q[10]=(U)collect_file_bridge;
 return fs_request(q)?0x11:0;
}
static U read_match(struct Match m,B *dst,U cap,U *token){
 U error;
 error=0x12;if(m.count!=1||!m.token)goto fail;
 error=0x13;if(!m.size||m.size>cap)goto fail;
 U sectors=(m.size+511)/512;
 U io[20]={0,3,m.token,0,sectors,(U)dst};
 error=0x14;if(A->mount!=SH[7])goto fail;
 SH[16]=(U)dst;SH[17]=sectors*512;SH[15]=1;
 U rc=sector_io(io);SH[15]=0;
 if(rc||io[8]!=sectors||A->mount!=SH[7])goto fail;
 if(token)*token=m.token;
 return m.size;
fail:
 if(!A->ready)A->issue=error;
 return 0;
}
static U read(const char *name,B *dst,U cap,U *token){
 struct Match m[2]={{name,0,0,0},{0}};
 if(lookup_files(name,m))return 0;
 return read_match(m[0],dst,cap,token);
}
U load_defects(B *dst,U cap){return read("DVDEFECTDAT",dst,cap,0);}
U load_tiles(B *dst){
 return read("DVTILES DAT",dst,65536,0)==65536;
}
U valid_tiles(B *dst){return crc(dst,65536)==885779915u;}
U tile_seed(const B *p){
 const B *name=(const B*)A->active.path+8;
 U v=crc_step(~0u,name,8);
 v=crc_step(v,(const B*)".",1);
 return (~crc_step(v,name+8,3)) ^ (p[2982]|(U)p[2983]<<8|(U)p[2984]<<16|(U)p[2985]<<24);
}
static const char *bank_name(U i){return i?"QUEUEB  DAT":"QUEUEA  DAT";}
static int valid_page(const B *buf){
 const Journal*j=(const void*)buf;
 return j->magic==QMAGIC && j->count<=LIMIT && j->committed.grain<4 && *(const U*)(buf+2044)==crc(buf,2044);
}
extern U lookup_exact(U*);
static int matches(const Job*j,const U*n){
 return n && n[2] && !((const H*)n)[18] && same((const B*)n+12,j->path+8,11) && same((const B*)n[2]+12,j->path,8);
}
static U* locate(const Job*j){
 U *n=j->rank?find_node(j->rank):0;
 if(matches(j,n))return n;
 char folder[12];copy(folder,j->path,8);copy(folder+8,"   ",4);
 U q[21]={0},result[18]={0},pointer=0;
 q[1]=1;q[2]=(U)result;q[3]=(U)&pointer;q[6]=(U)folder;q[7]=(U)(j->path+8);
 if(lookup_exact(q)||pointer!=(U)result||!result[10])return 0;
 n=find_node(result[10]);return matches(j,n)?n:0;
}

#define PAGEBUF (WORK+3072)
static int sectors(U sector,U count){
 U req[20]={0,3,A->token,sector,count,(U)PAGEBUF};
 if(A->mount!=SH[7])return 0;
 volatile U*active=(volatile U*)(SH[2]+8176);
 *active=1;U rc=sector_io(req);*active=0;
 return !rc && req[8]==count && A->mount==SH[7];
}
static U page_rows(U pg){U left=A->items-pg*PAGE;return left>PAGE?PAGE:left;}
static Item *fetch_page(U pg){
 U pos=16+pg*PAGE*sizeof(Item), offset=pos%512;
 return sectors(pos/512,(offset+page_rows(pg)*sizeof(Item)+511)/512)?(Item*)(PAGEBUF+offset):0;
}
static Item *item(U i){
 App *app=A;
 if(i>=app->items)return 0;
 U pg=i/PAGE;
 if(app->page!=pg+1){
    Item *rows=fetch_page(pg);U bytes=page_rows(pg)*sizeof(Item);
    if(!rows||crc((B*)rows,bytes)!=app->checks[pg])return 0;
    for(U j=0;j<page_rows(pg);j++){
       Item *it=rows+j;
       if(it->cat!=app->groups[pg*PAGE+j] || !same(it->sha,app->prefix[pg*PAGE+j],4) ||
          (it->cat==OTHER?(it->size!=174 && it->size!=OLD_BYTES):it->size!=NEW_BYTES))return 0;
    }
    copy(app->cat,rows,bytes);app->page=pg+1;
 }
 return app->cat+i%PAGE;
}
static int catalog_init(struct Match m,struct Match side){
 App *app=A;
 if(m.count!=1||!m.token||m.size<16)return 0;
 app->token=m.token;app->page=0;
 if(!sectors(0,1))return 0;
 U *h=(U*)PAGEBUF,whole=h[3],n=h[2];
 if(h[0]!=CMAGIC||h[1]!=2||!n||n>MAX_CAT||m.size!=16+n*sizeof(Item))return 0;
 U pages=(n+PAGE-1)/PAGE, bytes=4*pages+5*n;
 app->items=n;
 if(side.count==1 && side.size==16+bytes && read_match(side,WORK,2048,0)){
    U *index=(U*)WORK;
    if(index[0]==0x31495644 && index[1]==n && index[2]==whole && index[3]==crc(WORK+16,bytes)){
       copy(app->checks,index+4,pages*4);
       B*p=WORK+16+pages*4;
       for(U i=0;i<n;i++,p+=5){if(*p>OTHER)return 0;app->groups[i]=*p;copy(app->prefix[i],p+1,4);}
       return 1;
    }
 }
 /* Older DVC2 cards without a matching index: validate in eight-row windows. */
 U crc_state=~0u;
 for(U pg=0;pg<pages;pg++){
    Item *rows=fetch_page(pg);if(!rows)return 0;
    U len=page_rows(pg)*sizeof(Item);
    crc_state=crc_step(crc_state,(B*)rows,len);app->checks[pg]=crc((B*)rows,len);
    for(U j=0;j<page_rows(pg);j++){U i=pg*PAGE+j;if(rows[j].cat>OTHER)return 0;app->groups[i]=rows[j].cat;copy(app->prefix[i],rows[j].sha,4);}
 }
 return ~crc_state==whole;
}
#include "aux_image.h"
extern U screen_alloc(U);extern void screen_free(U);extern int save_screen(App*,U);
static U log_sector(U token,U sector,U write){
 if(!token){struct Match m[2]={{sector?(const char*)sector:"DVTIME  TXT",0,0,0},{0}};
    if(lookup_files(m[0].name,m)||m[0].count!=1||(sector&&(m[0].size<2560||(m[0].size-512)%2048))||(!sector&&m[0].size!=512*256))return 0;
    if(sector)A->icon_count=(m[0].size-512)/2048;
    return m[0].token;
 }
 U req[20]={0,write?4:3,token,sector,1,(U)WORK};
 if(A->mount!=SH[7])return 0;
 SH[16]=(U)WORK;SH[17]=512;SH[15]=1;U rc=sector_io(req);SH[15]=0;
 return !rc && req[8]==1 && A->mount==SH[7];
}
static const AuxHost auxhost={lcd_surface,save_screen,present_editor,log_sector};

void *aux_entry(U n){U base=A->aux;return (void*)(base+((U*)base)[n]);}
void draw(App*a){if(a->aux)((void(*)(App*,const AuxHost*))aux_entry(0))(a,&auxhost);}
void stage(U stage){((void(*)(U))aux_entry(1))(stage);}
void finish_attempt(U result){((void(*)(U,const AuxHost*))aux_entry(2))(result,&auxhost);U p=A->report;if(p)((void(*)(U,const AuxHost*))(p+*(U*)p))(result,&auxhost);}
/* Picture for the DRIVE icon id of the shooting screen, with the preset of the next shot beside it.
   0: the stock picture. */
U drive_bitmap(U id){
 App*a=A;
 if(!a->ready||a->mount!=SH[7]||!a->aux||!a->drive_name[0]){
    /* Drawn before the card was read at power-on: clock_check has it drawn again once it is. */
    if(!a->ready)a->drive_stale=1;
    return 0;
 }
 if(property8141()==RECORD_TIFF)return 0;  /* TIFF: stock icon (the menu still opens) */
 return ((U(*)(U))aux_entry(5))(id);
}
static void name_drive(const Item*i){A->drive_id=0;copy(A->drive_name,i->label,12);}
/* The STOCK group after the catalog (DV2D51-D): pick items is ORIGINAL (selection all 0xFE: the stock
   producer alone), items+1 QUEUE OFF (all 0xFF: new shots are not queued, the DRIVE icon is stock). */
U special(const B*sha){
 for(U i=1;i<32;i++)if(sha[i]!=sha[0])return 0;
 return sha[0]==254?SPECIAL_ORIGINAL:sha[0]==255?SPECIAL_OFF:0;
}
static void commit_special(U kind){
 App*a=A;B*sha=a->disk.committed.sha;
 for(U i=0;i<32;i++)sha[i]=kind==SPECIAL_OFF?255:254;
 zero(a->disk.committed.stem,8);a->committed_index=a->items+kind-1;
 a->drive_id=0;copy(a->drive_name,kind==SPECIAL_OFF?"":"ORIGINAL",9);
}
#include "report_image.h"
/* A module file into a block of the stock pool: code, then 16-bit fixups (bit 15: subtract).
   It runs from the cached window. 0: not loaded, the block is given back. */
static U load_module(const char*name,U size,U body,U fixes,const B*digest,U*raw_out){
 U raw=screen_alloc(13168);if(!raw)return 0;
 U addr=(raw&0x0fffffffu)|0xb0000000u;
 U base=(addr+511)&~511u;
 if((raw>>28!=7 && raw>>28!=11)||addr<0xb0086000u || addr>0xb0086000u+17*16416 ||
    (addr-0xb0086000u)%16416 || read(name,(B*)base,size,0)!=size ||
    !hash_ok((B*)base,size,digest)){screen_free(raw);return 0;}
 U pc=base^0xc0000000u;
 for(U i=0;i<fixes;i++){U off=((H*)(base+body))[i];B*p=(B*)base+(off&32767);
    U v=p[0]|(U)p[1]<<8|(U)p[2]<<16|(U)p[3]<<24;
    v+=(off&32768)?0x70086000u-pc:pc-0x70086000u;for(U j=0;j<4;j++,v>>=8)p[j]=(B)v;
 }
 for(U i=0;i<body;i+=4)if(*(volatile U*)(pc+i)!=*(volatile U*)(base+i)){screen_free(raw);return 0;}
 *raw_out=raw;return pc;
}
int load_aux(void){
 if(A->aux)return 1;
 A->aux=load_module("DVTRACE MOD",AUX_SIZE,AUX_RELOC,AUX_FIXES,aux_digest,&A->aux_raw);
 if(A->aux)SH[23]=(U)aux_entry(8);
 return A->aux!=0;
}
static void load_report(void){
 A->report=load_module("DVREPORTMOD",REPORT_SIZE,REPORT_RELOC,REPORT_FIXES,report_digest,&A->report_raw);
}
/* Read a matching catalog page into worker scratch; never replace the UI page. */
static void job_label(App*a){
 a->log.label[0]=0;
 for(U i=0;i<a->items;i++){
    if(!same(a->prefix[i],a->active.selection.sha,4))continue;
    U pg=i/PAGE,n=page_rows(pg),pos=16+pg*PAGE*sizeof(Item),off=pos%512;
    U req[20]={0,3,a->token,pos/512,(off+n*sizeof(Item)+511)/512,(U)WORK};
    if(a->mount!=SH[7])return;
    SH[16]=(U)WORK;SH[17]=req[4]*512;SH[15]=1;U rc=sector_io(req);SH[15]=0;
    Item*rows=(Item*)(WORK+off);
    if(rc || req[8]!=req[4] || crc((B*)rows,n*sizeof(Item))!=a->checks[pg])return;
    Item*j=rows+i%PAGE;if(same(j->sha,a->active.selection.sha,32)){
        copy(a->log.label,j->label,12);a->log.label[12]=0;return;
    }
 }
}
static int restore(void){
 if(!load_aux())return 0;
 A->issue=0x15;
 struct Match m[6]={{"CATALOG DAT",0,0,0},{bank_name(0),0,0,0},{bank_name(1),0,0,0},{"CATINDEXDAT",0,0,0},{"DVFONT  DAT",0,0,0},{0}};
 U err=lookup_files("????????DAT",m);
 if(err){A->issue=err;return 0;}
 if(read_match(m[4],WORK,2048,0)!=FONT_SIZE || crc(WORK,FONT_SIZE)!=FONT_CRC)return 0;
 _Static_assert(FONT_SIZE==sizeof(A->font),"font size");
 copy(A->font,WORK,FONT_SIZE);
 if(!catalog_init(m[0],m[3]))return 0;
 U found=0;
 for(U i=0;i<2;i++){
    A->issue=0x15;
    if(read_match(m[i+1],WORK,2048,0)!=2048||!valid_page(WORK)){A->issue+=0x10;continue;}
    Journal*j=(void*)WORK;
    if(!found||(int)(j->serial-A->disk.serial)>0){copy(&A->disk,j,sizeof *j);A->bank=i;found=1;}
 }
 /* On catalog replacement preserve the committed grain and queued jobs.
    New shots need a recipe that is actually selectable on this card. */
 A->disk.route=0;U pick=0,kind=special(A->disk.committed.sha);
 if(kind){commit_special(kind);if(found)A->issue=0;return found;}
 for(;pick<A->items;pick++)if(same(A->disk.committed.sha,A->prefix[pick],4)){
    Item*i=item(pick);if(!i)return 0;
    if(same(i->sha,A->disk.committed.sha,32)){name_drive(i);break;}
 }
 if(pick==A->items){
    Item*i=item(0);if(!i)return 0;
    copy(A->disk.committed.sha,i->sha,32);copy(A->disk.committed.stem,i->stem,8);name_drive(i);pick=0;
 }
 A->committed_index=pick;
 if(found)A->issue=0;
 return found;
}
static int persist(void){
 U next=A->bank^1,token=0;
 if(A->mount!=SH[7])return 0;
 if(!A->dirty)return 1;
 if(read(bank_name(next),WORK,2048,&token)!=2048||!token)return 0;
 /* An interrupted previous write may invalidate the inactive bank. Only
    replace either of the two files already provisioned for this card. */
 U lock=irq_lock(),serial=A->disk.serial;
 zero(WORK,2048);copy(WORK,&A->disk,sizeof A->disk);irq_unlock(lock);
 *(U*)(WORK+2044)=crc(WORK,2044);
 U req[20]={0};req[1]=4;req[2]=token;req[4]=4;req[5]=(U)WORK;
 if(A->mount!=SH[7])return 0;
 SH[16]=(U)WORK;SH[17]=2048;SH[15]=1;U rc=sector_io(req);SH[15]=0;
 if(rc||req[8]!=4||A->mount!=SH[7])return 0;
 if(read(bank_name(next),WORK,2048,0)!=2048||!valid_page(WORK)||((Journal*)WORK)->serial!=serial)return 0;
 lock=irq_lock();A->bank=next;if(A->disk.serial==serial)A->dirty=0;irq_unlock(lock);return 1;
}
static void changed(void){A->disk.serial++;A->dirty=1;}
extern U output_tx(const U*);
int checkpoint(void){
 U lock=irq_lock();changed();irq_unlock(lock);
 return persist();
}
static void retire(App*a,U idx){
 for(U i=idx+1;i<a->disk.count;i++)copy(a->disk.job+i-1,a->disk.job+i,sizeof(Job));
 a->disk.count--;
}
void schedule(void){
 if(!A->mount)A->mount=SH[7];
 U lock=irq_lock();
 if(A->queued||A->running||A->mount!=SH[7]){irq_unlock(lock);return;}
 A->queued=1;irq_unlock(lock);
 U msg[4]={0,0x325644,0xd2,(U)A};U io[3]={(U)msg,16,0};
 if(notify(0x230604b8,io)!=16){A->queued=0;A->issue=1;}
}
void shot(U slot){
 if(!A->ready||!slot||slot>=10||A->mount!=SH[7]||special(A->disk.committed.sha)==SPECIAL_OFF)return;
 U lock=irq_lock();
 A->shots[slot].image=((volatile U*)0xb0144bb8)[3*slot+2];
 copy(&A->shots[slot].snap,&A->disk.committed,sizeof(Selection));irq_unlock(lock);
}
void save_post(U queue,const U*io){
 if(!A->ready||A->mount!=SH[7]||queue!=0x23228cad||io[1]!=16)return;
 const U*m=(const U*)io[0];
 if(!m||m[0]!=0x221816d4||m[2]!=16||(m[1]&0xfff0ffff)!=0xf0000000||!m[3])return;
 const U*b=(const U*)m[3];U slot=b[1],i=m[1]>>16&15;
 if(b[0]||!slot||slot>=10)return;
 /* The message buffer is free again once the save worker has taken it, maybe long before that
    worker reaches the ORF of this shot: a next shot can post with the same index i. So a ticket
    takes the entry of its image slot, else a free one, and never one still waiting (DV2D50-D). */
 U lock=irq_lock(),k=16;
 for(U n=0;n<16;n++)if(A->tickets[n].body==m[3]&&A->tickets[n].slot==slot){k=n;break;}
 if(k==16)for(U n=0;n<16;n++)if(!A->tickets[n].body){k=n;break;}
 i=k==16?i:k;
 A->tickets[i].body=0;
 U image=A->shots[slot].image;
 if(image&&image==((volatile U*)0xb0144bb8)[3*slot+2]){
    BR->ticket(slot,image);
    A->tickets[i].slot=slot;A->tickets[i].image=image;
    copy(&A->tickets[i].snap,&A->shots[slot].snap,sizeof(Selection));
    A->tickets[i].body=m[3];A->shots[slot].image=0;
 }
 irq_unlock(lock);
}
void save_enter(const U*source,const U*m){
 /* E-300 runs up to 4 concurrent ORF save tasks during a continuous burst
    (slots 1..4 all call save_enter before any reaches record/finalize).
    Keep each in-flight shot in its own tickets[16] entry (body=1: active save). */
 if(!source||!source[5])return;
 U slot=source[4],image=source[5];
 U lock=irq_lock(),found=16;
 if(m&&m[0]==0x221816d4&&m[2]==16&&(m[1]&0xfff0ffff)==0xf0000000){
    for(U i=0;i<16;i++)if(m[3]&&A->tickets[i].body==m[3]&&A->tickets[i].image==image&&A->tickets[i].slot==slot){
       A->tickets[i].body=1u;found=i;break;
    }
 }
 if(found==16 && A->ready && A->mount==SH[7] && special(A->disk.committed.sha)!=SPECIAL_OFF){
    for(U i=0;i<16;i++)if(!A->tickets[i].body){found=i;break;}
    if(found<16){
       A->tickets[found].body=1u;A->tickets[found].slot=slot;A->tickets[found].image=image;
       copy(&A->tickets[found].snap,&A->disk.committed,sizeof(Selection));
    }
 }
 irq_unlock(lock);
}
/* The white balance the shot was taken with, AWB as judged: R and B gains of its image context
   (+10, +12, Q7, G 128), kept in the upper bits of the job's grain word. 0: none, develop with the
   camera's present setting as before. */
static U shot_wb(U grain,U image){
 const volatile H*c=(const volatile H*)image;U r=c[5],b=c[6];
 grain&=3;
 return r>=32&&r<1024&&b>=32&&b<1024?grain|r<<8|b<<20:grain;
}
/* pair: RAW+JPEG. The ORF is taken where it is registered, before the one publication of the pair:
   its node has no type yet (0x400F0276 writes +68 from the kind +66 only when publishing). */
static void record(const U*p,const U*source,U pair){
 if(!BR->dv||!A->ready||A->mount!=SH[7]||!source)return;
 U slot=source[4],image=source[5];
 if(!image)return;
 const U*node=(const U*)p[5],*desc=(const U*)p[2];
 if(!node||((const H*)p)[32]||((const H*)p)[33]!=3||!node[2]||((const H*)node)[18])return;
 if(!pair&&(!desc||desc[5]!=(U)node||((const B*)node)[68]!=3||!node[10]))return;
 const char *file=(const char*)node+12,*folder=(const char*)node[2]+12;
 if(!same(file+8,"ORF",3))return;
 U lock=irq_lock(),ti=16;
 for(U i=0;i<16;i++)if(A->tickets[i].body==1u&&A->tickets[i].image==image&&A->tickets[i].slot==slot){ti=i;break;}
 if(ti==16 || (A->tickets[ti].snap.grain&8)){irq_unlock(lock);return;}
 Selection sel; copy(&sel,&A->tickets[ti].snap,sizeof(Selection));
 A->tickets[ti].body=0;
 if(A->disk.count>=LIMIT){A->issue=2;irq_unlock(lock);return;}
 Job*j=A->disk.job+A->disk.count++;
 copy(&j->selection,&sel,sizeof(Selection));
 j->selection.grain=shot_wb(j->selection.grain,image);
 copy(j->path,folder,8);copy(j->path+8,file,11);j->path[19]=0;j->rank=node[10];
 changed();
 irq_unlock(lock);
 BR->stored(slot,image);
 schedule();
}
void published(const U*p,const U*source){record(p,source,0);}
void pair_published(const U*p,const U*source){record(p,source,1);}
void finalize_orf(const U*m,U status){
 A->log.orf_rc=status;
 if(!m||!m[4])return;
 /* Clean up any unrecorded in-flight ticket if ORF save failed before publish */
 U lock=irq_lock();
 for(U i=0;i<16;i++)if(A->tickets[i].body==1u&&A->tickets[i].image==m[4]){A->tickets[i].body=0;break;}
 irq_unlock(lock);
}
static U select_in(U group,U start,int direction){
 App *app=A;
 for(U i=0;i<app->items;i++){
    start=(start+(direction>0?1:app->items-1))%app->items;
    if(app->groups[start]==group){
       if(item(start))return start;
       app->issue=0x54;return ~1u;
    }
 }
 return ~0u;
}
enum { CONSUMED=~1u, CLOSE_MENU=~0u };
extern U wait_menu_event(void);
extern void post_input(U);
extern void edit_pair(B *);
extern U edit_read(U);
/* The producer develops an ORF only while the camera is set to save JPEG. DV2D53-D: always SHQ
   (setting 15 = 2; 1 HQ, 5 SQ, 3 TIFF, 4 RAW, stock 0x40093567). From RAW or TIFF the pair is set as
   stock's RAW edit sets it ({mode,0}); a JPEG mode keeps setting 36. SHQ's own setting (16) is not
   touched. Put back after the command; *restored is 0 if it did not come back. */
static U edit_raw(NativeRawCommand *cmd,int *restored){
    B saved[2],prepare[2];
    saved[0]=(B)edit_read(15);saved[1]=(B)edit_read(36);
    prepare[0]=RECORD_SHQ;prepare[1]=saved[0]==RECORD_RAW||saved[0]==RECORD_TIFF?0:saved[1];
    int other=saved[0]!=RECORD_SHQ;
    if(other)edit_pair(prepare);
    U rc=0x2d80;
    if(live() && property8141()==RECORD_SHQ)rc=raw_command(cmd);
    else cmd->status=(H)rc;
    *restored=1;
    if(other){edit_pair(saved);*restored=edit_read(15)==saved[0] && edit_read(36)==saved[1];}
    return rc;
}
static void leave(U why){
 if(A->disk.count)A->exit_pending=why;
 U lock=irq_lock();A->open=0;A->generation++;irq_unlock(lock);unpaint(A);
 schedule();
}
void menu_enter(U table,U frame){
 if(A->requested){
    A->requested=0;
    A->entry_frame=(table==0x401f53f4u && A->mount==SH[7])?frame:0;
 }
}
void menu_done(void){
 A->entry_frame=0;
 A->requested=0;
 if(A->open)leave(2);
}
U key(U event){
 App *app=A;
 /* A refresh or button release may arrive before the stock menu starts. */
 if((event>>16)==0x0200){app->entry_frame=0;if(event!=DEL)app->requested=0;}
 if(app->mount!=SH[7]){
    app->requested=0;
    if(!app->running&&!app->queued){
       BR->reset();SH[23]=0;
       if(app->report_raw)screen_free(app->report_raw);
       if(app->aux_raw)screen_free(app->aux_raw);
       H handle=app->pending_handle;zero(A,sizeof *A);
       app->pending_handle=handle;
       schedule();
    }
    return event;
 }
 if(!app->ready){if(event==DEL)schedule();return event;}
 /* TIFF too (DV2D51-D): the menu opens; TIFF shots are not queued and the DRIVE icon stays stock. */
 if(event!=DEL)return event;
 app->requested=1;
 return MENU;
}
static void begin(void){
 App *app=A;
 app->requested=0;app->row=0;app->pick=0;
 app->pick=app->committed_index;
 if(app->pick<app->items){if(!item(app->pick))return;app->group=app->groups[app->pick];}else app->group=STOCK_GROUP;app->grain=app->disk.committed.grain;app->armed=0;app->issue=0;

 /* A cancelled job may still be ending: drawing depends on these, and the next job clears them. */
 if(!app->running)app->rendering=app->rows=app->status=app->lines=0;
 app->last_event=0;app->exit_pending=0;app->locked=0;app->power_off_kind=0;app->batch_done=0;app->batch_total=(B)app->disk.count;app->generation++;app->open=1;draw(A);
 if(!app->painted){app->open=0;app->issue=0x32;return;}
 schedule();
}
/* After native layout, before the first close/dispatch/wait decision.
   Only the frame claimed by the first root-menu call can consume Delete. */
U menu_initial_state(U word,U frame){
 if(A->entry_frame!=frame)return word;
 A->entry_frame=0;
 if(!A->ready || A->mount!=SH[7])return word;
 begin();
 return A->open?0:word;
}
U menu_poll(U table){
 App *app=A;
 if(table!=0x401f53f4u)return wait_menu_event();

 U event=wait_menu_event();
 if(!app->open)return event;
 if(event && event!=REDRAW && event!=0x04000061)app->last_event=event;
 if(app->mount!=SH[7]){app->locked=0;app->power_off_kind=0;leave(3);return CLOSE_MENU;}
 /* Lock mode (73-proto): auto-unlock or execute deferred power-off once queue empties or fails. */
 if(app->locked){
    U done=(!app->disk.count && !app->running);
    U failed=(app->issue && !app->running);
    if(done || failed){
       U pwr=app->power_off_kind?(app->power_off_kind==1?0x0202000cu:(KEY+0x0cu)):0;
       app->locked=0;app->power_off_kind=0;
       if(app->row==3)app->row=0;
       if(pwr){leave(4);return pwr;}
       draw(A);
       if(event==REDRAW || event==0x04000061)return CONSUMED;
    }
 }
 /* The power matrix posts the switch transition; stock may normalize it
    to the power command. When locked with pending jobs, 1st power-off is
    deferred until queue finishes; 2nd power-off forces immediate shutdown. */
 if(event==0x0202000cu || event==KEY+0x0c){
    if(app->locked && (app->disk.count || app->running) && !app->power_off_kind){
       app->power_off_kind=(event==0x0202000cu)?1:2;draw(A);return CONSUMED;
    }
    app->locked=0;app->power_off_kind=0;
    leave(4);return event;
 }
 /* Temporarily inhibit stock auto-sleep (0x01000105) while developing/queued. */
 if(event==0x01000105u && (app->disk.count || app->running))return CONSUMED;
 if(app->locked){
    if(event==KEY+4){app->locked=0;app->power_off_kind=0;draw(A);return CONSUMED;}
    if(event==REDRAW || event==0x04000061){draw(A);return CONSUMED;}
    /* Strict allowlist: ONLY critical battery/hardware shutdown events may exit Lock mode.
       Every other button/dial/0x04xxxxxx UI command is swallowed so no stock menu can open. */
    if(event==0x01000101u || event==0x01000111u || event==0x03000000u || event==0x03000001u || event==0x04000072u){
       app->locked=0;app->power_off_kind=0;leave(4);return event;
    }
    return CONSUMED;
 }
 if(event==DEL+0x10000){app->armed=1;return CONSUMED;}
 if(event==DEL&&!app->armed)return CONSUMED;
 /* The top job's ORF is gone (deleted on the camera or the PC): Delete takes that job off the queue
    and the next one starts (DV2D51-D). Any other failure leaves Delete as it was. */
 if(event==DEL && app->issue==ISSUE_NO_ORF && !app->running && app->disk.count){
    U lock=irq_lock();app->disk.count--;changed();app->issue=0;irq_unlock(lock);
    schedule();draw(A);return CONSUMED;
 }
 U rows_n=(app->disk.count || app->running)?4:3;
 if(app->row>=rows_n)app->row=0;
 if(event==KEY+5||event==KEY+6)app->row=(app->row+(event==KEY+5?rows_n-1:1))%rows_n;
 else if(event==KEY+7||event==KEY+8){
    int dir=event==KEY+8?1:-1;
    if(app->row==0){
       U group=(app->group+(dir>0?1:STOCK_GROUP))%(STOCK_GROUP+1),pick=group==STOCK_GROUP?app->items:select_in(group,app->items-1,1);
       if(pick!=~1u){app->group=group;app->pick=pick;}
    }else if(app->row==1 && app->group==STOCK_GROUP)app->pick=app->items+((app->pick-app->items)^1);
    else if(app->row==1 && app->pick<app->items){
       U pick=select_in(app->group,app->pick,dir);if(pick!=~1u)app->pick=pick;
    }
    else if(app->row==2)app->grain=(app->grain+(dir>0?1:3))%4;
 }else if(event==KEY+4 ||event==DEL ||event==MENU ||event==0x04000211u||event==0x04000212u||event==KEY+0x0a||event==KEY+0x100){
    if(event==KEY+4){
        if(app->row==3 && (app->disk.count || app->running)){
           app->locked=1;app->power_off_kind=0;draw(A);return CONSUMED;
        }
        if(app->pick>=app->items+2 || !app->items)return CONSUMED;
        U lock=irq_lock();
        if(app->pick>=app->items){commit_special(app->pick-app->items+1);app->disk.committed.grain=app->grain;changed();irq_unlock(lock);leave(1);return CLOSE_MENU;}
        Item*i=app->cat+app->pick%PAGE;app->committed_index=app->pick;copy(app->disk.committed.sha,i->sha,32);copy(app->disk.committed.stem,i->stem,8);app->disk.committed.grain=app->grain;name_drive(i);changed();irq_unlock(lock);
    }
    leave(1);
    if(event==MENU||event==DEL)return REDRAW;
    if(event!=KEY+4)post_input(event);
    return CLOSE_MENU;
 }else if(event!=REDRAW && event!=0x04000061){
    if(!event || (event>>24)==2)return CONSUMED;
    wake_ui();return event;
 }
 draw(A);return CONSUMED;
}
/* The stock JPEG saver places the image pointer at request+24. */
U save_gate(const U *request,U published){
 if(!A->image || request[6]!=A->image)return 0;
 if(A->directory_ack!=A->image || !A->converted)return 0x2d80;
 if(published)A->published_image=A->image;
 return 0;
}
U work(void){
 App *app=A;
 app->queued=0;app->running=1;
 if(release_pending(app)){app->issue=7;goto end;}
 if(app->mount!=SH[7])goto end;
 if(!app->ready){wake_ui();if(!restore())goto end;app->ready=1;load_report();wake_ui();}
 if(!BR->dv)goto end;
 if(app->open && app->disk.output.slot){
    U result=output_tx(0);
    if(!result){app->issue=4;goto end;}
    U lock=irq_lock();
    if(result==2)retire(app,app->disk.output.slot-1);
    app->disk.output.slot=0;changed();irq_unlock(lock);
 }
 if(!persist()){app->issue=4;goto end;}
 /* Newest first. A finished job leaves the stack; a cancelled or failed one stays on top of it, so
    the next visit to the menu goes on from there. */
 while(app->open && app->disk.count && app->mount==SH[7]){
    U lock=irq_lock();U idx=app->disk.count-1;app->active_slot=idx+1;copy(&app->active,app->disk.job+idx,sizeof(Job));
    app->working_gen=app->generation;app->rendering=app->rows=app->directory_ack=app->published_image=app->converted=app->lines=0;irq_unlock(lock);
    if(!SH[23]){app->issue=4;break;}
    RawJob *raw=RAW_JOB;zero(raw,sizeof *raw);
    raw->manual=0;raw->blocks=app->backup[2]?3:!!app->backup[0];raw->phase=10;
    stage(STAGE_START);job_label(app);Job*j=&app->active;char file[12];copy(file,j->selection.stem,8);copy(file+8,"DVP",4);
    U n,cat;
    if(special(j->selection.sha))copy(app->log.label,"ORIGINAL",9);
    else{
    n=read(file,RECIPE,3072,0);
    if(!n){copy(file+8,"B63",4);n=read(file,RECIPE,3072,0);}
    if(!n||!hash_ok(RECIPE,n,j->selection.sha)){app->issue=5;break;}
    if(n==174){if(!legacy(RECIPE,n)){app->issue=5;break;}n=OLD_BYTES;}
    if(!payload(RECIPE,n,&cat)){app->issue=5;break;}
    }
    U *node=locate(j);
    if(!node){app->issue=ISSUE_NO_ORF;break;}
    raw->phase=11;
    NativeRawCommand *cmd=&raw->command;
    cmd->operation=22;cmd->node=(U)node;cmd->option=(H)get_option();
    if(!live())break;
    app->active_node=(U)node;
    HeaderRequest header;zero(&header,sizeof header);header.mode=2;header.node=(U)node;
    U prep=node[12]>=8?prepare_header(&header):0x1808;
    if(prep || header.format!=3 || !live()){
       app->active_node=0;app->log.raw_rc=prep;
       if(live())app->issue=7;
       break;
    }
    raw->phase=12;
    int restored;U rc=edit_raw(cmd,&restored);
    BR->end(rc||cmd->status||!app->published_image||!restored);
    app->log.raw_rc=rc;app->active_node=0;app->image=0;
    lock=irq_lock();
    if(!live()&&!app->published_image){irq_unlock(lock);break;}
    if(rc||cmd->status||!app->converted||!app->published_image){if(!app->issue)app->issue=7;irq_unlock(lock);break;}
    if(!restored){app->issue=7;irq_unlock(lock);break;}
    /* A shot may have appended another ORF in the meantime. */
    {retire(app,idx);app->disk.output.slot=0;app->batch_done++;if(app->batch_done+app->disk.count>app->batch_total)app->batch_total=(B)(app->batch_done+app->disk.count);changed();}
    irq_unlock(lock);
    n=persist();
    finish_attempt(JOB_OK);
    if(!n){app->issue=4;break;}
    if(app->working_gen!=app->generation)break;

 }
end:
 if(release_pending(app))app->issue=7;
 if(app->status==JOB_RUNNING)finish_attempt(app->issue?JOB_FAILED:JOB_CANCELLED);
 if(app->exit_pending && app->aux && app->mount==SH[7]){
    if(app->exit_pending==2 || app->issue==7 || !app->status)finish_attempt(JOB_EXIT);
    app->exit_pending=0;
 }
 app->image=0;app->running=0;if(app->open)wake_ui();
 if(BR->dv && app->mount==SH[7] && ((app->dirty&&!app->issue)||(app->open&&(app->disk.count)&&app->working_gen!=app->generation&&!app->issue)))schedule();
 return 0;
}

/* Shooting idle loop, every pass; idle is its object. Once per power-on: if the clock was never set
   (the battery was out), open the stock date and time page. A clock that cannot be read is left alone.
   ~0: nothing was opened. Otherwise what the idle loop gets from a handled key: 1 to leave it (power
   switch, mode dial), 0 to go on. */
struct clock {H date[4],status;B spare[22];};
extern void read_clock(struct clock*);extern U open_date(U);
U clock_check(U idle){
 App*a=A;
 /* The DRIVE icon was drawn before the card was read: have the shooting screen drawn again,
    as stock does after its pages, so the preset name appears without opening a menu. */
 if(a->ready&&a->drive_stale){a->drive_stale=0;if(a->drive_name[0])post_input(REDRAW);}
 /* The card read at power-on failed: try it again a few times, about every 256 passes. */
 if(!a->ready&&!a->queued&&!a->running&&a->mount==SH[7]&&a->boot_tries<3&&!++a->boot_pass){a->boot_tries++;schedule();}
 if(CLOCK_DONE)return ~0u;
 CLOCK_DONE=1;
 struct clock c;c.status=0;read_clock(&c);
 if(c.status!=0x2905)return ~0u;
 U rc=open_date(idle);
 if(rc==2||rc==3)rc=0;           /* closed without setting it */
 if(!rc)post_input(REDRAW);      /* as stock does after its pages */
 return rc;
}
