/* The preset of the next shot beside the DRIVE icon of the shooting control screen. */
#include "app.h"
#include "drive_font.h"
/* Stock pictures: {width,height},pixels,0; two bits a pixel, leftmost in the low bits.
   0 transparent, 1 dark outline, 3 white. */
#define PICTURES ((const U*const*)0x40234120u)
#define FIRST 492u
enum {CAPITALS=4}; /* row of the top of the capitals: in the middle of the icons */
static void dot(B*pixels,U x,U y,U v){
 B*p=pixels+y*32+x/4;U shift=2*(x&3);
 if(v>((*p>>shift)&3u))*p=(B)((*p&~(3u<<shift))|v<<shift);
}
/* Entry 5, in the task that draws the screen. id is 905, 906, 908 or 909. 0: use the stock picture. */
U drive_picture(U id){
 App*a=A;
 /* AE or WB bracketing: stock shows its own caption there. */
 if((H)ui_property(88)||(H)ui_property(179))return 0;
 if(a->drive_id==id)return (U)&a->drive;
 const U*stock=PICTURES[id-FIRST];
 /* Icon rows are 2, 6 or 8 bytes. The name starts at screen x 72 (70 behind the widest icon);
    the narrow icon sits 8 pixels further right than the others. */
 U from=(H)stock[0]/4,high=stock[0]>>16,x=from==2?25:33;
 const B*icon=(const B*)stock[1];B*line=a->drive.rows;
 a->drive_id=0;
 for(U y=0;y<20;y++)for(U i=0;i<32;i++)*line++=i<from&&y<high?*icon++:0;
 for(U i=0;i<sizeof a->drive_name && a->drive_name[i];i++){
    U c=(B)a->drive_name[i];
    if(c>='a'&&c<='z')c-=32;
    if(c<32||c>95)c='?';
    const B*g=letters[c-32];U width=*g++;
    if(x+width>127)break;
    for(U y=CAPITALS-1;y<CAPITALS-1+GLYPH_ROWS;y++){
       U bits=*g++;
       for(U k=0;k<width;k++)if(bits&(128>>k)){
          for(U n=0;n<9;n++)dot(a->drive.rows,x+k+n%3-1,y+n/3-1,1);
          dot(a->drive.rows,x+k,y,3);
       }
    }
    x+=width+1;
 }
 a->drive.width=128;a->drive.height=20;a->drive.pixels=(U)a->drive.rows;a->drive.zero=0;
 a->drive_id=id;
 return (U)&a->drive;
}
