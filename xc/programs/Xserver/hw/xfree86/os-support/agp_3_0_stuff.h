#ifndef _AGP_3_0_CHEAT
#define AGPIOC_GETMAP	  _IOWR(AGPIOC_BASE, 10, agp_map*)
#define AGPIOC_MAP	  _IOWR(AGPIOC_BASE, 11, agp_map_request*)
#define AGPIOC_UNMAP	  _IOW (AGPIOC_BASE, 12, agp_map_request*)
#define AGPIOC_QUERY_SIZE _IOWR(AGPIOC_BASE, 13, agp_query_request*)
#define AGPIOC_QUERY_CTX  _IOWR(AGPIOC_BASE, 14, agp_query_request*)
#define AGPIOC_NUM_CTXS   _IO  (AGPIOC_BASE, 15)
#define AGPIOC_CHG_CTX	  _IOW (AGPIOC_BASE, 16, int)

#ifndef AGP_RESERVED_KEY
#define AGP_RESERVED_KEY	(-2)
#endif

#ifndef __AGP_MEMORY_TYPES
#define __AGP_MEMORY_TYPES
#define AGP_INTEL_DCACHE_MEMORY 	1
#define AGP_INTEL_PHYS_MEMORY		2
#define AGP_CACHED_MEMORY		3
#endif

typedef struct _agp_query_request {
	int ctx;
	int size;
	void *buffer;
} agp_query_request;

typedef struct _agp_master {
	int agp_major_version;
	int agp_minor_version;
	__u32 master_pci_id;
	int num_requests_enqueue;
	int calibration_cycle_ms;
	int max_bandwidth_bpp;
	int num_trans_per_period;
	int max_requests;
	int payload_size;
	__u32 flags;
} agp_master;

typedef struct _agp_driver_info {
	char *driver_name;		/* Driver name or empty string */
	int agp_major_version;
	int agp_minor_version;
	int num_requests_enqueue;
	int calibration_cycle_ms;
	int optimum_request_size;	
	int max_bandwidth_bpp;
	int iso_latency_in_periods;
	int num_trans_per_period;
	int payload_size;
	__u32 target_pci_id;
	__u32 target_flags;
	__u32 driver_flags;
	off_t aper_base;
	size_t aper_size;
	int agp_page_shift;
	int alloc_page_shift;
	unsigned long agp_page_mask;
	unsigned long alloc_page_mask;
	int max_system_pages;
	int current_memory;
	int context_id;
	int num_masters;
	agp_master *masters;		/* Pointer to array of master data
					 * if no masters == NULL.
					 */
} agp_driver_info;
#endif