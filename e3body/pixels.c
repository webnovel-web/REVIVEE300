#include "app.h"
#include "interface59.h"
#define BAD 0x2d80u
/* What stock itself returns when a save is cancelled (0x400efb79). The save worker then drops the
   image reference as after a normal save. Any other error makes it report a failed card, and
   neither shooting nor file lookups work until the next power-on. */
#define CANCELLED 0x1f01u
#define FULL 0x09900cc0u
extern void wake_ui(void);
U bind_image(const U *frame,U image){
 if(!A->running || !A->active_node)return 0;
 if(frame[0]!=A->active_node)return 0;
 const H *handles=(const H*)(frame-2);
 /* Already cancelled: hand the job over all the same. Stock has registered the image, and only
    the save worker removes it again. primary() ends the job. */
 if(!image||handles[0]!=1||handles[1]!=2||A->image)return BAD;
 if(!BR->dv||!BR->bind(image))return BAD;
 A->image=image;return 0;
}
static int neutral(const B *p,U n,U grain){
 U cat;p=payload(p,n,&cat);if(!p||grain)return 0;
 for(U i=0;i<768;i++)if(p[8+i]!=(B)i)return 0;
 for(U i=0;i<9;i++)if(p[776+i*2]||p[777+i*2]!=(i%4==0))return 0;
 for(U i=794;i<2981;i++)if(p[i])return 0;
 return 1;
}
/* Only the serialized JPEG worker owns and retires this reservation. */
U release_pending(App *app){
 if(!app->pending_handle)return 0;
 if((int)pool_take()<0)return BAD;
 U rc=release(app->pending_handle);
 if(!rc)app->pending_handle=0;
 pool_give();
 return rc;
}
static U render(U quality,U*r){
 App *app=A;
 U size=r[21],width=(H)size,height=size>>16,capacity=r[10];
 app->rows=height;
 if(app->pending_handle||!live()||app->converted||r[0]!=0xb1b408c0u||r[15]!=FULL||
    (size!=FULL && size!=0x06a808e0u)||r[19]!=size||
    !capacity||r[8]<0xb34ed8c0u||r[8]>=0xb3cd8e40u||capacity>0xb3cd8e40u-r[8])return BAD;
 U surface=lcd_surface();
 if(surface && ((surface<0xb01938c0u+15980544 && surface+38400>0xb01938c0u) ||
                (surface<r[8]+r[10] && surface+38400>r[8])))return BAD;
 U len=RECIPE[3]=='2'?NEW_BYTES:OLD_BYTES,category,grain=app->active.selection.grain&255,wb=app->active.selection.grain>>8;
 /* ORIGINAL (DV2D51-D): the stock producer's own picture, no recipe and no grain. */
 int original=special(app->active.selection.sha)!=0;
 if(original)grain=0;
 const B *preset=original?RECIPE:payload(RECIPE,len,&category);
 if(!preset||grain>3)return BAD;
 int passthrough=original||neutral(RECIPE,len,grain);
 U aligned=(r[8]+511)&~511u;
 RenderScratch *scratch=(RenderScratch*)aligned;
 if(!passthrough && (capacity<sizeof(*scratch)+aligned-r[8] || (grain && !load_tiles((B*)scratch))))return BAD;
 H handle=0;U rc=BAD;
 if((int)pool_take()<0)return BAD;
 U fail=reserve(0xd00,&handle);if(handle)app->pending_handle=handle;pool_give();
 if(!fail && handle==0xd01 && (int)device_take()>=0){
    U original[28];copy(original,r,sizeof original);
    /* Render a known full-size packed source, then compact rows in place.
       Width and height ratios of both supported geometries are identical. */
    r[19]=r[21]=FULL;r[22]=2448;r[5]=0xb01938c0;
    /* Keep the stock Bayer input depth. The 8-bit surface is the producer output. */
    ((B*)r)[94]=4;((B*)r)[103]=0;
    /* Shot white balance: the producer takes the gains from the image context. */
    volatile H*c=(volatile H*)original[27];H old_r=c[5],old_b=c[6];
    app->log.wb[0]=old_r|(U)old_b<<16;app->log.wb[1]=wb;
    if(wb){c[5]=(H)(wb&1023);c[6]=(H)(wb>>12);}
    stage(STAGE_PRODUCE);rc=native_produce(r);
    if(wb){c[5]=old_r;c[6]=old_b;}
    if(!rc)app->rendering=1;
    stage(STAGE_PRODUCED);
    KRow *krow=0;if(!rc && !passthrough){
        if(grain && !valid_tiles((B*)scratch))rc=BAD;
        else {
            U bytes=capacity-(aligned-r[8]);
            krow=(KRow*)aux_entry(4);
            if(!((KPrepare*)aux_entry(3))(scratch,preset,grain,tile_seed(preset),width,bytes))rc=BAD;
            if(bytes>=KSIZE)app->log.kernel=(U)scratch;
        }
    }
    stage(STAGE_TABLES);U quarter=1,next=(height+3)/4;
    for(U y=0;!rc && y<height;y++){
       if(!live()){rc=BAD;break;}
       U pairs=width/2;
       U *dst=(U*)0xb01938c0u+y*pairs;
       if(size!=FULL){
          const U *src=(const U*)0xb01938c0u+((y*102)/71)*1632;
          U phase=0;
          for(U x=0;x<pairs;x++){
             dst[x]=*src++;phase+=31;if(phase>=71){phase-=71;src++;}
          }
       }
       if(krow){if(!krow(dst,scratch))rc=BAD;}
       if(y+1==next){stage(STAGE_TABLES+quarter);quarter++;next=(height*quarter+3)/4;}
       /* DV2D56-U: the progress bar every 256 rows (DVBENCH4-D: 1-1.4% faster than every 64). */
 app->lines=y+1;if(y==0||(y&255)==255||y+1==height)wake_ui();
    }

    if(!rc && live()){
        zero(r,112);r[0]=0xb01938c0;r[8]=original[8];r[10]=original[10];r[11]=original[11];
        r[13]=r[15]=r[19]=r[21]=size;r[22]=height;
        ((B*)r)[94]=11;((B*)r)[99]=8;((B*)r)[103]=1;r[26]=original[26];r[27]=original[27];
        rc=native_encode(quality,r);
        if(!rc && (!r[10]||r[10]>capacity))rc=BAD;
    }else if(!rc)rc=BAD;
    stage(STAGE_DEVELOPED);
    U length=r[10];copy(r,original,112);
    if(!rc && live()){r[10]=length;app->converted=1;}else if(!rc)rc=BAD;
    device_give();
 }
 if(release_pending(app)){app->converted=0;return BAD;}
 return rc;
}
/* Runs before stock reserves the output name, so a cancelled job leaves nothing behind. */
U primary(U quality,U*r){
 if(!A->image || r[27]!=A->image){
    return ~0u;
 }
 if(!BR->dv||!BR->claim(r[27]))return BAD;
 U rc=render(quality,r);
 return rc==BAD && !live() && A->mount==SH[7]?CANCELLED:rc;
}
