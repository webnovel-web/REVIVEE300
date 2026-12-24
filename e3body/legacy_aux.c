#include "app.h"
void copy(void*v,const void*p,U n){B*d=v;const B*s=p;while(n--)*d++=*s++;}
int same(const void*v,const void*p,U n){const B*d=v,*s=p;while(n--)if(*d++!=*s++)return 0;return 1;}
void zero(void*v,U n){B*d=v;while(n--)*d++=0;}
/* Import a CF63 17-knot Bayer fit into the DV2 display-referred domain.
   The quadratic axis is the one used by the CF63 packer. */
static U knot(const B*b,U i){
 U j=i+i/2;return ((b[j]|((U)b[j+1]<<8))>>(4*(i&1)))&4095;
}
static U light(U raw){
 U t=raw<63?0:raw-63,lo=0,hi=255;
 while(lo<hi){U m=(lo+hi+1)/2;if(m*m*4032u<=t*65025u)lo=m;else hi=m-1;}
 return lo;
}
int legacy_aux(B *out,U bytes){
 if(bytes!=174||!same(out,"E3CF63B1",8)||!same(out+8,"\1\0\0\0\136\0\0\0",8))return 0;
 B b[174];copy(b,out,174);
 zero(out,OLD_BYTES);copy(out,"DVP1\1\11",6);
 for(U ch=0;ch<3;ch++){
   U prev=0;
   for(U i=0;i<17;i++){U v=knot(b+80,17*ch+i);if(v<63||v<prev)return 0;prev=v;}
   for(U x=0;x<256;x++){
     U pos=x*16,idx=pos/255,frac=pos%255;
     U a=knot(b+80,ch*17+idx),c=idx==16?a:knot(b+80,ch*17+idx+1);
     out[8+ch*256+x]=light((a*(255-frac)+c*frac+127)/255);
   }
 }
 for(U i=0;i<9;i++){
   int coeff=i%4==0?256:0;
   if(same(b+16,"MTX1",4)||same(b+16,"MTX2",4)){
       coeff=(short)(b[20+2*i]|(b[21+2*i]<<8));
       if(coeff< -512||coeff>511)return 0;
       coeff*=2;
   }
   out[776+2*i]=coeff;out[777+2*i]=(unsigned)coeff>>8;
 }
 /* Master tone becomes a Y-only displacement on the YCbCr lattice. */
 for(U i=1;i<17;i++)if(b[157+i]<b[156+i])return 0;
 for(U y=0;y<9;y++){
    int delta=b[157+2*y]-(int)((255*y+4)/8);
    if(delta< -128)delta=-128;
    if(delta>127)delta=127;
    for(U i=0;i<81;i++)out[794+3*(81*y+i)]=(B)delta;
 }
 if(b[40]<=3 && same(b+41,"RG1",3)){out[2981]=b[40]*4;out[2982]=0x45;}
 return 1;
}
