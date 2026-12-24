#include "app.h"
extern U normal_directory(const U *);
extern int checkpoint(void);
U output_tx(const U*r){
 return SH[23]?((U(*)(const U*,int(*)(void)))aux_entry(6))(r,checkpoint):0;
}
extern U abort_output(U node);
U prepare_output(U*r){
 App*a=A;
 if(!a->image||r[6]!=a->image)return 0;
 if(SH[23]&&!output_tx(r)&&a->mount==SH[7])return 0;
 /* Never release a foreign node, a different volume or an already
    submitted request. Pass real stock errors back to the stock worker. */
 U*d=(U*)r[2];
 if(a->mount!=SH[7]||!d||d[0]!=1||!r[5]||d[5]!=r[5]||((const H*)r)[32])return 0x2d80;
 U node=r[5];d[5]=r[5]=0;
 if(abort_output(node))return 0x2d80;
 a->disk.output.slot=0;
 a->issue=4;
 return 0x1f01;
}
U directory(const U*r){
 if(!A->image || r[6]!=A->image)return normal_directory(r);
 if(A->mount!=SH[7]||!A->converted||!r[10]||r[10]!=r[9])return 0x2d80;
 U rc=normal_directory(r);if(rc)return rc;
 if(A->mount!=SH[7]){A->issue=8;return 0x2d80;}
 A->directory_ack=A->image;return 0;
}
