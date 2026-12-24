#include "interface59.h"
#include "app.h"
#define UNKNOWN (~0u)
struct clock_sample {H year;B month,day,hour,min,sec,pad;H status;B spare[22];};
extern void rtc_sample(struct clock_sample*);
static U now(void){
 struct clock_sample s;s.status=255;rtc_sample(&s);
 if(s.status||s.year<2000||s.year>2099||!s.month||s.month>12||!s.day||s.day>31||s.hour>23||s.min>59||s.sec>59)return UNKNOWN;
 static const H days[]={0,31,59,90,120,151,181,212,243,273,304,334};
 U y=s.year-2000,n=y*365+(y+3)/4+days[s.month-1]+s.day-1+(s.month>2 && !(y&3));
 return ((n*24+s.hour)*60+s.min)*60+s.sec;
}
/* Stock file service of the card: error (0) and file table state (2 ready, 1 failed), images still
   registered for saving. A cancel must leave it as it was. */
static void files(U*v){
 const volatile U*refs=(const volatile U*)0xb0135a74;U n=0;
 for(U i=0;i<36;i++)if(refs[i])n++;
 v[0]=(U)*(volatile H*)0xb0135a64<<16|*(volatile H*)0xb0135a6c;v[1]=n;
}
/* Entry 1. */
void aux_stage(U stage){
 App*a=A;JobLog*g=&a->log;
 if(stage==STAGE_START){
   g->kernel=g->raw_rc=g->wb[0]=g->wb[1]=0;g->output[0]=0;g->clock=3;g->defects=DEFECTS_NONE;
   for(U i=0;i<STAGES;i++)g->marks[i]=UNKNOWN;
   if(a->report)files(g->files_before);
   a->status=JOB_RUNNING;a->draws=0;
   /* Show the new file name and an empty bar now. Without this the previous photo's full bar
      stays until the first row of this one is done. No image is bound yet, so drawing is allowed. */
   if(a->open){aux_wake();aux_sleep(1);}
 }
 if(BR->overclock){if(stage==STAGE_PRODUCE)g->clock=clock_fast();if(stage>=STAGE_DEVELOPED)clock_stock();}
 g->marks[stage]=now();
}
#include "interface59.h"
U aux_prepare(void*s,const B*p,U g,U seed,U w,U n){return BR->prepare(A->image,s,p,g,seed,w,n);}
/* Entry 4, called by the JPEG worker in pixels.c for every row. */
U aux_row(U*dst,void*s){
 App*a=A;U y=a->lines;
 /* pixels.c has just woken the menu task after row 1 and after every 256th: step aside until
    the next tick, so that it gets the CPU and draws now. */
 if(y==1 || (y && !(y&255)))aux_sleep(1);
 return BR->row(dst);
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
void aux_finish(U result,const AuxHost*h){
 if(result==JOB_EXIT)return;
 App*a=A;aux_stage(STAGE_END);
 a->total=elapsed(a->log.marks[STAGE_START],a->log.marks[STAGE_END]);
 a->status=result;
}
