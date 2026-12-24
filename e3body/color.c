typedef unsigned char byte;
enum {CURVE=8};
/* Share the saturation routine with the strip renderer to fit the loader block. */
extern int clip(int);

static int q8(int x) { return (x+128)>>8; }

void rgb_delta(const byte *p,int y,int u,int v,int *out,const short *m) {
    int rgb[3]={clip(y+q8(359*v)),clip(y-q8(88*u+183*v)),clip(y+q8(454*u))};
    int r=p[CURVE+rgb[0]], g=p[CURVE+256+rgb[1]], b=p[CURVE+512+rgb[2]];
    int *delta=rgb;
    const short *row=m;
    for(unsigned i=0;i<3;i++,row+=3)
        delta[i]=clip(q8(row[0]*r+row[1]*g+row[2]*b))-rgb[i];
    out[0]=clip(y+q8(77*delta[0]+150*delta[1]+29*delta[2]));
    out[1]=clip(u+128+q8(-43*delta[0]-85*delta[1]+128*delta[2]));
    out[2]=clip(v+128+q8(128*delta[0]-107*delta[1]-21*delta[2]));
}
void grade_fast(const short *table,int *c) {
    int y=c[0],cb=c[1],cr=c[2];
    const short *edge=table+
        3*((((unsigned)y>>5)*9+((unsigned)cb>>5))*256+cr);
    int fy=8*(y&31)+((y+16)>>5), fb=8*(cb&31)+((cb+16)>>5);
    for(unsigned k=0;k<3;k++,edge++) {
        int lo=edge[0]*256+(edge[768]-edge[0])*fb;
        int hi=edge[6912]*256+(edge[7680]-edge[6912])*fb;
        /* The difference can overflow signed Q24 before cancellation.
           Unsigned intermediates retain the low 32 bits of the exact sum. */
        int sum=(int)((unsigned)lo*256u+((unsigned)hi-(unsigned)lo)*(unsigned)fy);
        c[k]=clip(c[k]+((sum+(1<<23))>>24));
    }
}
