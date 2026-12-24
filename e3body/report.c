#include "app.h"
#include "interface59.h"
#define UNKNOWN (~0u)
static void files(U*v){
 const volatile U*refs=(const volatile U*)0xb0135a74;U n=0;
 for(U i=0;i<36;i++)if(refs[i])n++;
 v[0]=(U)*(volatile H*)0xb0135a64<<16|*(volatile H*)0xb0135a6c;v[1]=n;
}
static U elapsed(U from,U to){return from==UNKNOWN||to==UNKNOWN||to<from?UNKNOWN:to-from;}
static char *number(char*p,U v){
 if(v==UNKNOWN){*p++='-';return p;}
 char digits[10];U n=0;
 do{digits[n++]='0'+v%10;v/=10;}while(v);
 while(n)*p++=digits[--n];
 return p;
}
void format_time(char*p,U secs){
 if(secs==UNKNOWN){*p++='-';*p=0;return;}
 if(secs<600)*p++='0';
 p=number(p,secs/60);*p++=':';secs%=60;*p++='0'+secs/10;*p++='0'+secs%10;*p=0;
}
static char *hex(char*p,U v){for(U i=0;i<8;i++,v<<=4)*p++="0123456789ABCDEF"[v>>28];return p;}
static char *str(char*p,const char*s){while(*s)*p++=*s++;return p;}
static char *field(char*p,const char*s,U n){while(n-- && *s && *s!=' ')*p++=*s++;return p;}
static char *delta(char*p,const char*name,U a,U b){return number(str(p,name),elapsed(a,b));}
/* The first unused line of DVTIME.TXT, read into WORK and cleared to spaces; 256: none. */
static U free_line(const AuxHost*h,U*token){
 U t=h->log_sector(0,0,0);if(!t)return 256;
 U lo=0,hi=256;
 while(lo<hi){U mid=(lo+hi)/2;if(!h->log_sector(t,mid,0))return 256;
   if(WORK[0]==' ')hi=mid;else lo=mid+1;
 }
 if(lo==256 || !h->log_sector(t,lo,0) || WORK[0]!=' ')return 256;
 char*p=(char*)WORK;for(U i=0;i<510;i++)p[i]=' ';p[510]='\r';p[511]='\n';
 *token=t;return lo;
}
/* Entry 2. The menu shows the seconds of a finished job; then one line goes to DVTIME.TXT. */
void report_finish(U result,const AuxHost*h){
 App*a=A;JobLog*g=&a->log;
 if(result==JOB_EXIT){
    U t,l=free_line(h,&t);if(l==256)return;
    char *q=str((char*)WORK,"DV2D62 EXIT why=");q=number(q,a->exit_pending);
    q=str(q," event=");q=hex(q,a->last_event);
    q=str(q," queue=");q=number(q,a->disk.count);
    q=str(q," manual=");q=number(q,a->manual);
    q=str(q," issue=");number(q,a->issue);
    h->log_sector(t,l,1);return;
 }
 U token,lo=free_line(h,&token);if(lo==256)return;
 char*p=(char*)WORK;
 p=str(p,"DV2D62 ");p=str(p,result==JOB_OK?"OK":result==JOB_CANCELLED?"CANCEL":"ERROR");
 const Job*j=&a->active;p=str(p," preset=");p=field(p,j->selection.stem,8);p=str(p," grain=");p=number(p,j->selection.grain&255);
 /* Camera gains of the develop context, then the shot gains put in their place ('-': none kept). */
 p=str(p," wb=");p=number(p,g->wb[0]&65535);*p++='/';p=number(p,g->wb[0]>>16);*p++='>';
 if(g->wb[1]){p=number(p,g->wb[1]&1023);*p++='/';p=number(p,g->wb[1]>>12);}else *p++='-';
 p=str(p," published=");p=number(p,!!a->published_image);
 p=str(p," seconds total=");p=number(p,a->total);
 U *m=g->marks;p=delta(p," prepare=",m[0],m[1]);p=delta(p," produce=",m[1],m[2]);p=delta(p," tables=",m[2],m[3]);
 p=delta(p," pixels=",m[3],m[7]);
 p=delta(p," encode=",m[7],m[8]);p=delta(p," register_cleanup=",m[8],m[9]);
 p=str(p," rows=");p=number(p,a->lines);
 p=str(p," clock=");p=number(p,g->clock);
 /* The reads above went through the file task, so it has acted on the end of this job. */
 p=str(p," queue=");p=number(p,a->disk.count);
 p=str(p," rc=");p=hex(p,g->raw_rc);p=str(p," issue=");p=number(p,a->issue);
 p=str(p," files=");p=hex(p,g->files_before[0]);*p++='+';p=number(p,g->files_before[1]);
 U after[2];files(after);*p++='>';p=hex(p,after[0]);*p++='+';p=number(p,after[1]);
 p=str(p," orf_rc=");p=hex(p,g->orf_rc);
 RawJob *r=RAW_JOB;
 p=str(p,BR->overclock?" mode=OC":" mode=STOCK");
 p=str(p," lcd=");p=number(p,r->blocks);
 p=str(p," phase=");p=number(p,r->phase);
 p=str(p," meta=");p=number(p,!!r->command.metadata);
 p=str(p," exit=");p=number(p,a->exit_pending);
 p=str(p," event=");p=hex(p,a->last_event);
 h->log_sector(token,lo,1);
}
