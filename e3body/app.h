#include "recipe.h"
typedef struct {B cat,res;H size; char label[12],stem[8];B sha[32];} Item;
typedef struct {B sha[32];char stem[8];U grain;} Selection;
typedef struct {Selection selection;char path[20];U rank;} Job;
enum {LIMIT=24,MAX_CAT=256,PAGE=8};
/* Serialised together with the complete Job in the same CRC-protected page.
   slot is 1-based, zero on cards from previous releases. */
typedef struct {U slot,folder,bytes;char stem[8];} Output;
typedef struct {U magic,serial,count;Selection committed;Job job[LIMIT];U route;Output output;} Journal;
/* What timing.c writes to DVTIME.TXT about one job. */
typedef struct {
 U marks[10];                              /* seconds at each stage */
 U kernel,clock;                           /* develop kernel workspace; overclock */
 U wb[2];                                  /* develop context R|B<<16 before; applied shot gains (grain word >>8), 0 none */
 U files_before[2],raw_rc,orf_rc;          /* stock file service at the start; stock results */
 U defects;                                /* pixels corrected from DVDEFECT.DAT, or DEFECTS_NONE/BAD */
 char output[9],label[13];
} JobLog;
typedef struct {
 Journal disk;
 Item cat[PAGE]; B groups[MAX_CAT],prefix[MAX_CAT][4]; U checks[MAX_CAT/PAGE],token,page,committed_index; B font[1920]; U items,bank,dirty,ready,open,row,group,pick,grain,armed;
 volatile U generation,queued,running,image,lines,converted,issue;
 U mount,working_gen,directory_ack,published_image,active_node,pending_image; Job pending,active; U backup[3],painted;
 struct {U image; Selection snap;} shots[10];
 struct {U body,image,slot;Selection snap;} tickets[16];
 U saving_image,saving_slot;Selection saving;
 U requested,entry_frame;
 volatile U rows;                          /* height of the JPEG being developed, 0 before it is known */
 volatile B rendering;                     /* the surface holds the photo: the menu may be drawn over it */
 H pending_handle;
 U aux,aux_raw,total,status,started;       /* DVTRACE.MOD; seconds and result of the last job */
 U draws,drawn_state,drawn_lines;          /* aux_display.c */
 JobLog log;
 char drive_name[12];U drive_id;           /* label of the committed preset; icon in the picture below, 0 none */
 B drive_stale,boot_pass,boot_tries;volatile B exit_pending;       /* stock icon drawn before the card was read; idle passes; card read retries */
 struct {H width,height;U pixels,zero;B rows[640];} drive;  /* drive.c */
 U icon_token,icon_count;                             /* DVICON.DAT (aux_display.c): 0 not looked up, ~0 none */
 volatile U manual,manual_total; U report,report_raw,draft_route,rt_ready,rt_busy,rt_image[8]; B rt_row[8],batch_done,batch_total,locked,power_off_kind;U active_slot;volatile U last_event;
} App;
enum {JOB_EXIT=5,JOB_OK=1,JOB_CANCELLED,JOB_FAILED,JOB_RUNNING};  /* App.status */
typedef struct {
 U (*surface)(void);int (*backup)(App*,U);void (*present)(void);
 U (*log_sector)(U,U,U);
} AuxHost;
/* DVTRACE.MOD. STAGE_PRODUCE comes right before the stock producer, STAGE_DEVELOPED after encoding
   or giving up: always reached after STAGE_PRODUCE. The others only take the time for the log:
   STAGE_TABLES+1..3 after each quarter of the rows, STAGE_PIXELS after the last. */
enum {STAGE_START,STAGE_PRODUCE,STAGE_PRODUCED,STAGE_TABLES,STAGE_PIXELS=7,STAGE_DEVELOPED,STAGE_END,STAGES};
void stage(U stage);void finish_attempt(U result);void *aux_entry(U n);
/* Develop kernel in DVTRACE.MOD: entries 3 kernel_prepare, 4 aux_row (timing.c). */
#define KSIZE 1882752u
/* Overclocked while developing (clock.c), as in DV2D42OC-D. */
#define OVERCLOCK 1
U clock_fast(void),clock_stock(void);
/* Stock services called from DVTRACE.MOD: 32-bit system tick, sleep for n ticks. */
U aux_ticks(void);void aux_sleep(U),aux_wake(void);
/* Stock property read of the shooting screen, for drive.c. */
U ui_property(U);
typedef U KPrepare(void*,const B*,U,U,U,U);typedef U KRow(U*,void*);
extern U property8141(void);
/* Record mode, property 0x8141: 3 TIFF, 4 RAW, other values JPEG (RAW+JPEG by property 0x8231). */
enum {RECORD_SHQ=2,RECORD_TIFF=3,RECORD_RAW=4};
extern U release_pending(App *);
/* Stock operation 22 uses an output pointer at +48. Reserve the full
   80-byte request envelope used by the stock-edit regression fixture. */
typedef struct {
 H family,operation; U node; H option; B reserved10[6];
 H status; B reserved18[30]; U metadata; B reserved52[28];
} NativeRawCommand;
typedef struct { H mode,pad; U node; H reserved,format; B output[68]; } HeaderRequest;
_Static_assert(sizeof(HeaderRequest)==80 && __builtin_offsetof(HeaderRequest,format)==10,"stock header request");
extern U prepare_header(HeaderRequest *);
/* Operation 22 on the pending ORF. gates.s recognises it by its address, SH[2]+RAW_JOB_OFFSET, and
   keeps the result of the entry release in the word after it. */
typedef struct { NativeRawCommand command; volatile U entry_release_rc;volatile B phase;B manual,blocks,spare; } RawJob;
_Static_assert(__builtin_offsetof(RawJob,entry_release_rc)==80,"release result in gates.s");
enum { RAW_JOB_OFFSET=8080, CLOCK_DONE_OFFSET=8168 };
#define RAW_JOB ((RawJob*)(SH[2]+RAW_JOB_OFFSET))
/* Outside App: a card change clears App, but the clock is looked at once per power-on. */
#define CLOCK_DONE (*(volatile U*)(SH[2]+CLOCK_DONE_OFFSET))
_Static_assert(__builtin_offsetof(NativeRawCommand,operation)==2 &&
               __builtin_offsetof(NativeRawCommand,node)==4 &&
               __builtin_offsetof(NativeRawCommand,option)==8 &&
               __builtin_offsetof(NativeRawCommand,status)==16 &&
               __builtin_offsetof(NativeRawCommand,metadata)==48 &&
               sizeof(NativeRawCommand)==80,"native RAW operation 22");
_Static_assert(sizeof(App)<=RAW_JOB_OFFSET && RAW_JOB_OFFSET+sizeof(RawJob)<=CLOCK_DONE_OFFSET,"private RAW transaction");
#define SH ((volatile U*)0xb00f6d20)
int load_aux(void);
#define A ((App*)SH[2])
#define WORK ((B*)((SH[2]+8192+511)&~511u))
#define RECIPE (WORK+4096)
_Static_assert(8192+511+4096+3072<=16384 && PAGE*sizeof(Item)+511<=1024,"CF scratch bounds");
_Static_assert(sizeof(Journal)<=2044,"workspace bounds");
extern U irq_lock(void); extern void irq_unlock(U);
extern U sector_io(U*),raw_command(NativeRawCommand*),notify(U,const U*),get_option(void);
extern U *find_node(U);

extern U lcd_surface(void);
extern U native_encode(U,U*),native_produce(U*),pool_take(void),pool_give(void),reserve(U,H*),release(U),device_take(void),device_give(void),hash_ok(const B*,U,const B*);
extern void draw(App*),schedule(void),wake_ui(void),unpaint(App*),present_editor(void);
extern U module_base(void);
void copy(void *v,const void *p,U n);
void zero(void *v,U n);
int same(const void *v,const void *p,U n);
int live(void);
int legacy(B*,U);
U recipe_render_cached(B*,U,U,const B*,U,U,ColorEntry*);

/* DVDEFECT.DAT (defect.c): read after the grain tiles in the develop workspace, at most 16383 pixels. */
enum {DEFECT_AT=65536,DEFECT_CAP=65536,DEFECT_ROWS=2505*4};  /* list, then the start of each row */
#define DEFECTS_NONE (~0u)
#define DEFECTS_BAD (~0u-1)
U load_defects(B*,U);
/* STOCK group of the menu (app.c special()). */
enum {SPECIAL_ORIGINAL=1,SPECIAL_OFF=2,STOCK_GROUP=4};
U special(const B*sha);
/* App.issue of a job whose ORF cannot be found: the menu offers to take it off the queue. */
enum {ISSUE_NO_ORF=6};
