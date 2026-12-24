#include "app.h"
void format_time(char*,U);
/* Asset 0..14 are Korean captions rasterised at build time, followed by ASCII
   glyphs. Resolve the actual active stock OSD handle on every paint. */
static void glyph(B*dst,U x,U y,const B*bits,U width,U height,U fg,U bg){
 for(U j=0;j<height;j++)for(U i=0;i<width;i+=2){
   U bit=j*((width+7)/8)*8+i;
   U a=(bits[bit/8]>>(7-bit%8))&1,b=(bits[(bit+1)/8]>>(7-(bit+1)%8))&1;
   dst[(y+j)*160+(x+i)/2]=(a?fg:bg)|((b?fg:bg)<<4);
 }
}
#include "jp_captions.h"
extern U ui_lang(void);
static const char * const EN_LABELS[16]={
 "PRESET & DEVELOP","CATEGORY","PRESET","GRAIN",
 "COLOR FILM","B&W FILM","DIGITAL","OTHER",
 "OFF","LOW","MEDIUM","HIGH",
 "DEVELOPING","ERROR","NO PRESET","DONE"
};
static void ascii(B*dst,U x,U y,const char*s,U n,U fg,U bg);
static void caption_lang(B*dst,U x,U y,U id,U fg,U bg,U lang){
 if(lang==7u){
    const B*font=A->font;
    U offset=font[2*id]+256u*font[2*id+1];
    glyph(dst,x,y+2,font+50+offset,font[34+id],13,fg,bg);
 }else if(lang==0u){
    glyph(dst,x,y+2,JP_BITS+JP_OFF[id],JP_WID[id],13,fg,bg);
 }else{
    const char *s=EN_LABELS[id];
    U n=0;while(s[n])n++;
    ascii(dst,x,y,s,n,fg,bg);
 }
}
#define caption(dst,x,y,id,fg,bg) caption_lang(dst,x,y,id,fg,bg,lang)
static void ascii(B*dst,U x,U y,const char*s,U n,U fg,U bg){
 const B*font=A->font;
 font+=50+font[32]+256u*font[33];
 for(U i=0;i<n&&s[i]&&x+8<=320;i++,x+=8){
    U c=(B)s[i];if(c<32||c>126)c='?';const B *src=font+6*(c-32);
    B rows[8];
    for(U k=0;k<8;k+=4,src+=3){
        U v=src[0]+256u*src[1]+65536u*src[2];
        for(U j=0;j<4;j++,v>>=6)rows[k+j]=(B)(v<<2);
    }
    glyph(dst,x,y+3,rows,8,8,fg,bg);
 }
}
static void bar(const App*a,B*frame){
 U rows=a->rows,filled=rows?a->lines*146/rows:0;
 for(U y=180;y<186;y++)for(U i=0;i<148;i++)frame[160*y+6+i]=(i==0||i==147||y==180||y==185||i<=filled)?0x22:0x55;
}
/* Preset icons (DV2D56-U). DEVELOP/DVICON.DAT: sector k holds icon k = the res byte of a catalog
   row: 64x60 4-bit OSD indexes (low nibble left, 0 = leave the menu), 'DVIC', k, sum of the pixels.
   Four sectors are read, through the aligned icon buffer and its wait gate, when the picked icon changes.
   It is kept at ICON_AT of the block of this module, whose 16416 bytes are all ours. */
enum {ICON_AT=13824,ICON_BYTES=1920,ICON_MAGIC=0x43495644};
extern U icon_read(U*);
static U icon_sum(const B*p){U v=0;for(U i=0;i<ICON_BYTES/4;i++)v=(v<<1|v>>31)^((const U*)p)[i];return v;}
static const B *icon(App*a,const AuxHost*h){
 if(a->group==STOCK_GROUP||a->pick>=a->items||a->page!=a->pick/PAGE+1)return 0;
 U id=a->cat[a->pick%PAGE].res;
 if(!id)return 0;
 B*keep=(B*)(((((a->aux_raw&0x0fffffffu)|0xb0000000u)+511)&~511u)+ICON_AT);
 U*tail=(U*)(keep+ICON_BYTES);
 if(!a->icon_token){
    /* The file service is asked only while the develop worker is idle. */
    if(a->running)return 0;
    U t=h->log_sector(0,(U)"DVICON  DAT",0);a->icon_token=t?t:~0u;tail[0]=0;
 }
 if(a->icon_token==~0u||id>a->icon_count)return 0;
 if(tail[0]!=ICON_MAGIC||tail[1]!=id){
    B*page=keep;
    U req[20];for(U i=0;i<20;i++)((volatile U*)req)[i]=0;
    req[1]=3;req[2]=a->icon_token;req[3]=id*4-3;req[4]=4;req[5]=(U)page;
    if(a->mount!=SH[7])return 0;
    volatile U*active=(volatile U*)(SH[2]+8176);
    *active=(U)page;U rc=icon_read(req);*active=0;
    const U*t=(const U*)(page+ICON_BYTES);
    if(rc||req[8]!=4||a->mount!=SH[7]||t[0]!=ICON_MAGIC||t[1]!=id||t[2]!=icon_sum(page)){tail[0]=0;return 0;}

 }
 return keep;
}
static void picture(B*frame,const B*p){
 for(U y=4;y<64;y++)for(U x=122;x<154;x++){
    B v=*p++,*d=frame+160*y+x,under=*d;
    *d=(B)((v&15?v&15:under&15)|(v&240?v&240:under&240));
 }
}
/* Everything the menu shows besides the progress bar. */
static U state(const App*a,U lang){U lc=(lang==7u?2u:(lang==0u?1u:0u));return a->row|a->group<<2|a->grain<<5|(U)a->issue<<8|(a->pick&511u)<<16|(U)(a->locked?1u:0u)<<25|(U)(a->power_off_kind?1u:0u)<<26|lc<<27|(a->disk.count&7u)<<29;}
/* First menu surface in the stock table 0x40148838; both image pools lie below. */
#define MENU_OSD 0xb3cd8e40u
/* Runs in the menu task only: presenting waits for a message to that task. */
void aux_draw(App*a,const AuxHost *host){
 B *frame=(B*)host->surface();U lines=a->lines,full=1,lang=ui_lang();
 if(a->image){
    /* While rendering, draw only above both image pools. unpaint() writes to the old surface. */
    if(!a->rendering || (U)frame<MENU_OSD || (a->painted && a->painted<MENU_OSD))return;
    /* A frame of its own means that stock composed a new one: draw everything. */
    if((U)frame==a->painted && a->running && state(a,lang)==a->drawn_state){
       if(lines==a->drawn_lines)return;     /* requests that waited together */
       full=lines==a->rows || !(a->draws&7); /* at the end, and now and then in case stock drew over it */
    }
 }
 a->drawn_state=state(a,lang);a->drawn_lines=lines;
 if(!full){bar(a,frame);host->present();a->draws++;return;}
 if(!frame||!host->backup(a,(U)frame))return;
 for(U i=0;i<38400;i++)frame[i]=0x55;
 caption(frame,12,12,0,2,5);
 {const B*p=icon(a,host);if(p)picture(frame,p);}
 for(U row=0;row<3;row++){
    U y=70+22*row,fg=row==a->row?5:2,bg=row==a->row?2:5;
    if(row==a->row)for(U j=y-3;j<y+18;j++)for(U x=5;x<155;x++)frame[j*160+x]=0x22;
    caption(frame,16,y,row+1,fg,bg);
    if(row==0 && a->group==STOCK_GROUP)ascii(frame,154,y,"STOCK",5,fg,bg);
    else if(row==0)caption(frame,154,y,4+a->group,fg,bg);
    else if(row==1 && a->pick<a->items)ascii(frame,154,y,a->cat[a->pick%PAGE].label,12,fg,bg);
    else if(row==1 && a->items && a->pick<a->items+2)ascii(frame,154,y,a->pick==a->items?"ORIGINAL":"QUEUE OFF",9,fg,bg);
    else if(row==1)caption(frame,154,y,14,fg,bg);
    else caption(frame,154,y,8+a->grain,fg,bg);
 }
 const U pending=a->disk.count;
 {char qb[8]; U qi=0, tot=a->batch_total, cur=a->batch_done;
  if(pending && cur+pending>tot)tot=cur+pending;
  if(a->status==JOB_OK && !a->issue && !a->running){
     caption(frame,12,160,15,2,5); char buf[12];format_time(buf,a->total);ascii(frame,154,160,buf,11,2,5);
     if(tot){
        if(cur>=10){qb[qi++]=(char)('0'+cur/10);}
        qb[qi++]=(char)('0'+cur%10);
        qb[qi++]='/';
        if(tot>=10){qb[qi++]=(char)('0'+tot/10);}
        qb[qi++]=(char)('0'+tot%10);
        ascii(frame,240,160,qb,qi,2,5);
     }
  }else if(pending){
     if(!a->issue && a->rows && a->lines==a->rows)ascii(frame,12,160,"JPEG",4,2,5);
     else caption(frame,12,160,a->issue?13:12,2,5);
     const Job*j=a->running?&a->active:&a->disk.job[a->disk.count-1];
     ascii(frame,154,160,j->path+8,8,2,5);
     {U now=cur+1; if(now>tot)tot=now;
      if(now>=10){qb[qi++]=(char)('0'+now/10);}
      qb[qi++]=(char)('0'+now%10);
      qb[qi++]='/';
      if(tot>=10){qb[qi++]=(char)('0'+tot/10);}
        qb[qi++]=(char)('0'+tot%10);
      ascii(frame,240,160,qb,qi,2,5);}
   if(a->issue==ISSUE_NO_ORF && !a->running)ascii(frame,154,200,"DEL: REMOVE",11,2,5);
   else bar(a,frame);
 }else if(!a->running && a->issue){
    caption(frame,12,160,13,2,5);
 }}

 static const B PADLOCK_CLOSED[12]={0x3c,0x42,0x42,0x42,0xff,0xff,0xe7,0xe7,0xf7,0xff,0xff,0x00};
 static const B PADLOCK_OPEN[12]  ={0x3c,0x42,0x40,0x40,0xff,0xff,0xe7,0xe7,0xf7,0xff,0xff,0x00};
 if(pending || a->running || a->locked){
    U sel=(a->row==3 || a->locked);
    U fg=sel?5:2, bg=sel?2:5;
    if(sel)for(U j=200;j<220;j++)for(U x=118;x<156;x++)frame[j*160+x]=0x22;
    glyph(frame,240,204,a->locked?PADLOCK_CLOSED:PADLOCK_OPEN,8,12,fg,bg);
    if(a->power_off_kind)ascii(frame,252,204,"LOCK>OFF",8,fg,bg);
    else ascii(frame,252,204,"LOCK",4,fg,bg);
 }
 /* Present after editing the pixels. Stock presented the unmodified menu before its input wait. */
 host->present();a->draws++;
}
