typedef unsigned char B;
typedef unsigned short H;
typedef unsigned U;
enum {OLD_BYTES=2986, NEW_BYTES=2994, OTHER=3};
/* DVP2 has an eight-byte envelope followed by a complete DV1 payload.
   Returning the validated payload lets both versions share exactly one renderer. */
const B *payload(const B *p,U n,U *category);

typedef struct { U tag, color; } ColorEntry;
enum { COLOR_ENTRIES = 65536 };
typedef struct {
 union { signed char tiles[65536]; ColorEntry pairs[8192]; };
 ColorEntry colors[COLOR_ENTRIES];
 short edge[81*256*3];
 U map[51*39];
} RenderScratch;
_Static_assert(sizeof(RenderScratch)==722196,"render workspace");
void prepare_render(RenderScratch*,const B*,U,U);
void render_worker_row(U *dst,U pairs,const B *payload,RenderScratch *scratch,U grain);
void tile_row(RenderScratch*,B*,U,U);
U load_tiles(B*),valid_tiles(B*),tile_seed(const B*);
_Static_assert(sizeof(ColorEntry)==8, "packed color entry");
