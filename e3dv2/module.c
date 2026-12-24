#include "module_abi_v1.h"
typedef struct {
 const HostV1 *host;
 E300JobV1 active;
 uint32_t next, neutral;
} Session;
#include "recipe.h"
void zero(void*p,U n){while(n--)*(B*)p++=0;}
extern void kernel_prepare(void *,const uint8_t *,unsigned,unsigned,unsigned);
extern void kernel_row(uint32_t *,void *);
extern void cache_tables(void *,const HostV1 *);

extern void kernel_set_mono(void*, unsigned);
static int neutral_recipe(const B *p){
 const signed char *d=(const signed char*)p+794;
 for(U y=0;y<9;y++)for(U u=0;u<9;u++)for(U v=0;v<9;v++,d+=3){
  int cb=u?128-(int)((255*u+4)>>3):127;
  int cr=v?128-(int)((255*v+4)>>3):127;
  if(d[1]!=cb||d[2]!=cr)return 0;
 }
 return 1;
}
static int32_t event(void *state,uint32_t what,void *record,uint32_t bytes){
 Session *s=state;E300DevelopV1 *r=record;
 if(!r||bytes<sizeof(E300JobV1)||r->job.struct_bytes!=bytes)return -1;
 if(what==E300_MOUNT_END){s->active.job_id=0;return 0;}
 if(r->job.origin!=E300_DEVELOP_ORIGINAL_ORF)return 0;
 if(!r->job.job_id||!r->job.image_id)return -1;
 if(what!=E300_DV_PREPARE&&(s->active.mount_generation!=r->job.mount_generation||
     s->active.job_id!=r->job.job_id||s->active.image_id!=r->job.image_id))return -1;
 if(what==E300_JOB_END||what==E300_JOB_CANCEL){s->active.job_id=0;return 0;}
 if(bytes<sizeof *r||!r->scratch||r->scratch_bytes<sizeof(RenderScratch)||!r->payload||
   (r->width!=3264&&r->width!=2272)||r->height!=r->width*3/4||
   r->stride!=r->width*2||r->grain>3)return -1;
 if(what==E300_DV_PREPARE){
  if(s->active.job_id)return -1;
  s->active=r->job;s->next=0;s->neutral=neutral_recipe(r->payload);
  if(r->scratch_bytes<1882752){
   RenderScratch*t=r->scratch;zero(t->colors,sizeof(t->colors));
   prepare_render(t,r->payload,r->grain,r->seed);
  }else{
  kernel_prepare(r->scratch,r->payload,r->grain,r->seed,r->width);
  kernel_set_mono(r->scratch,s->neutral);
  cache_tables(r->scratch,s->host);}
 }else if(what==E300_DV_ROW){
  if(r->y!=s->next||!r->pixels||r->y>=r->height)return -1;
  if(r->scratch_bytes<1882752){
   render_worker_row((void*)r->pixels,r->width/2,r->payload,r->scratch,r->grain);
   if(r->grain)tile_row(r->scratch,(B*)r->pixels,r->y,r->width);
   if(s->neutral)for(U i=0;i<r->width/2;i++)
    r->pixels[i]=(r->pixels[i]&0x00ff00ffu)|0x80008000u;
  }else kernel_row(r->pixels,r->scratch);
  s->next++;
 }else return -1;
 return E300_HANDLED;
}

int32_t module_init(const HostV1 *host,void *ws,uint32_t bytes,ModuleV1 *out){
 if(!host||host->struct_bytes<sizeof *host||host->abi_major!=1||host->abi_minor<1||
    !(host->features&E300_FEATURE_JOB_ROUTING)||!host->call||
    !ws||bytes<sizeof(Session)||!out||out->struct_bytes<sizeof *out)return -1;
 ((Session*)ws)->host=host; ((uint32_t*)ws)[15]=OC;
 out->struct_bytes=sizeof *out;out->abi_major=1;out->abi_minor=1;
 out->features=E300_FEATURE_JOB_ROUTING;out->event=event;return 0;
}
