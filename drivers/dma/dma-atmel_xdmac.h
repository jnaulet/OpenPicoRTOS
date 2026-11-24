#ifndef DMA_ATMEL_XDMAC_H
#define DMA_ATMEL_XDMAC_H

#include "dma+safety.h"
#include <stddef.h>

#define DMA_ATMEL_XDMAC_CHANNEL_COUNT 7

struct DMA_ATMEL_XDMAC;

struct dma {
    /*@temp@*/ struct DMA_ATMEL_XDMAC *base;
    size_t channel;
    /* channel base properties */
    uint32_t CC;
};

int dma_atmel_xdmac_init(/*@out@*/ struct dma *ctx, int base, size_t channel);

typedef enum {
    DMA_ATMEL_XDMAC_SWREQ_HWR_CONNECTED = 0,
    DMA_ATMEL_XDMAC_SWREQ_SWR_CONNECTED = 1,
    DMA_ATMEL_XDMAC_SWREQ_COUNT
} dma_atmel_xdmac_swreq_t;

typedef enum {
    DMA_ATMEL_XDMAC_DSYNC_PER2MEM   = 0,
    DMA_ATMEL_XDMAC_DSYNC_MEM2PER   = 1,
    DMA_ATMEL_XDMAC_DSYNC_COUNT
} dma_atmel_xdmac_dsync_t;

typedef enum {
    DMA_ATMEL_XDMAC_TYPE_MEM_TRAN   = 0,
    DMA_ATMEL_XDMAC_TYPE_PER_TRAN   = 1,
    DMA_ATMEL_XDMAC_TYPE_COUNT
} dma_atmel_xdmac_type_t;

struct dma_atmel_xdmac_settings {
    unsigned int perid;
    dma_atmel_xdmac_swreq_t swreq;
    dma_atmel_xdmac_dsync_t dsync;
    dma_atmel_xdmac_type_t type;
};

int dma_atmel_xdmac_setup(struct dma *ctx, const struct dma_atmel_xdmac_settings *settings);

/* Runtime calls:
 * int dma_setup(struct dma *ctx, struct dma_xfer *xfer);
 * int dma_xfer(struct dma *ctx, struct dma_xfer *xfer);
 * int dma_xfer_done(struct dma *ctx);
 * struct dma *dma_claim(struct dma *ctx);
 */

#endif
