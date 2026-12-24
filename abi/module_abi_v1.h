#ifndef E300_MODULE_ABI_V1_H
#define E300_MODULE_ABI_V1_H

#include <stdint.h>

/* Target-side C ABI. Parse the on-card little-endian header as bytes. */
#define E300_ABI_MAJOR 1u
#define E300_ABI_MINOR 1u
#define E300_MOD_HEADER_BYTES 48u
#define E300_MOD_SIGNATURE_BYTES 64u

#define E300_FEATURE_JOB_ROUTING (1u << 0)

enum E300JobOrigin {
    E300_CAPTURE_JPEG = 1,
    E300_STORE_ORIGINAL_ORF = 2,
    E300_DEVELOP_ORIGINAL_ORF = 3
};

/* Common prefix for image events. image_id is zero until bound. */
typedef struct {
    uint32_t struct_bytes;
    uint32_t origin;
    uint32_t mount_generation;
    uint32_t job_id;
    uint32_t image_id;
} E300JobV1;

enum E300ModuleKind { E300_RENDER = 1, E300_DEVELOP = 2 };
enum E300EventResult { E300_CONTINUE = 0, E300_HANDLED = 1 };
typedef struct {
    uint32_t struct_bytes, abi_major, abi_minor, features;
    int32_t (*call)(uint32_t service, void *record, uint32_t bytes);
} HostV1;
typedef struct {
    uint32_t struct_bytes, abi_major, abi_minor, features;
    int32_t (*event)(void *workspace, uint32_t event, void *record, uint32_t bytes);
} ModuleV1;
typedef int32_t (*E300ModuleInit)(const HostV1 *host, void *workspace,
                                  uint32_t bytes, ModuleV1 *out);

/* Frozen v1.1 service/event records, 2026-12-16.
   Host owns card, stock layout, queue, DMA and UI. Synchronous calls:
   pointers expire on return, except for the host-owned frame scratch
   passed again for the same job. Never retain an image pointer. A null
   or undersized record fails. Services return zero or a negative error.
   UI requests execute only in the menu worker. File service and stock
   calls execute on the corresponding worker, outside interrupt locks. */
enum E300ServiceV1 {
 E300_READ_RESOURCE=1, E300_RENDER_STOCK=2, E300_ENCODE_STOCK=3,
 E300_DISPLAY=4, E300_COMMIT_OUTPUT=5, E300_RESERVE=6, E300_RELEASE=7,
 E300_CACHE_TABLES=8
};
/* Generic host request. Resource IDs are host-defined opaque capabilities;
   a capability not granted to the caller must fail without side effects.
   I/O uses byte offset/count. Render, encode, display, commit and leases
   use job, handle and status. No stock structure crosses the boundary. */
typedef struct {
 E300JobV1 job;
 uint32_t handle,offset,count;
 void *buffer;
 int32_t status;
} E300ServiceRecordV1;
/* Cache service for two read-only tables. If the alias cannot be validated,
   the original pointers remain valid. Valid only before the first row. */
typedef struct {
 uint32_t struct_bytes;
 const uint32_t *edge,*curve;
 uint32_t edge_bytes,curve_bytes;
} E300CacheV1;
enum E300EventV1 {
 E300_RT_PREPARE=1, E300_DV_PREPARE=2, E300_DV_ROW=3,
 E300_STORED_ORF=4, E300_JOB_END=5, E300_JOB_CANCEL=6,
 E300_MOUNT_END=7
};
/* Caller supplies one immutable 35-byte RT row, and output buffers for nine
   signed Q8 coefficients and 256 master curve values. JPEG worker only. */
typedef struct {
 E300JobV1 job;
 const uint8_t *row;
 int16_t *matrix;
 uint8_t *master;
} E300CaptureV1;
/* JPEG worker. Row events follow preparation in increasing order. Width,
   height and stride are pixels, pixels and bytes respectively. Grain 0..3.
   The host owns the frame until final encode or cancellation. */
typedef struct {
 E300JobV1 job;
 void *scratch;
 uint32_t scratch_bytes;
 const uint8_t *payload;
 uint32_t width,height,stride,grain,seed,y;
 uint32_t *pixels;
} E300DevelopV1;
/* Stored ORF (save worker), job end/cancel and unmount (after quiescence)
   carry E300JobV1 only. An observer cannot claim the stored original. */

#endif
