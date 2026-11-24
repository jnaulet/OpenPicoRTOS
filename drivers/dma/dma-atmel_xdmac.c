#include "dma-atmel_xdmac.h"

#include "picoRTOS.h"
#include "picoRTOS_port.h"

struct DMA_ATMEL_XDMAC {
    volatile uint32_t GTYPE;
    volatile uint32_t GCFG;
    volatile uint32_t GWAC;
    volatile uint32_t GIE;
    volatile uint32_t GID;
    volatile uint32_t GIM;
    volatile uint32_t GIS;
    volatile uint32_t GE;
    volatile uint32_t GD;
    volatile uint32_t GS;
    volatile uint32_t GRS;
    volatile uint32_t GWS;
    volatile uint32_t GRWS;
    volatile uint32_t GRWR;
    volatile uint32_t GSWR;
    volatile uint32_t GSWS;
    volatile uint32_t GSWF;
    uint32_t RESERVED0[3];
    struct {
        volatile uint32_t CIE;
        volatile uint32_t CID;
        volatile uint32_t CIM;
        volatile uint32_t CIS;
        volatile uint32_t CSA;
        volatile uint32_t CDA;
        volatile uint32_t CNDA;
        volatile uint32_t CNDC;
        volatile uint32_t CUBC;
        volatile uint32_t CBC;
        volatile uint32_t CC;
        volatile uint32_t CDS_MSP;
        volatile uint32_t CSUS;
        volatile uint32_t CDUS;
        uint32_t RESERVED0[2];
    } C[DMA_ATMEL_XDMAC_CHANNEL_COUNT];
};

#define GCFG_BXKBEN    (1 << 8)
#define GCFG_CGDISIF   (1 << 3)
#define GCFG_CGDISFIFO (1 << 2)
#define GCFG_CGDISPIPE (1 << 1)
#define GCFG_CGDISREG  (1 << 0)

#define GWAC_PW3_M  0xfu
#define GWAC_PW3(x) (((x) & GWAC_PW3_M) << 12)
#define GWAC_PW2_M  0xfu
#define GWAC_PW2(x) (((x) & GWAC_PW2_M) << 8)
#define GWAC_PW1_M  0xfu
#define GWAC_PW1(x) (((x) & GWAC_PW1_M) << 4)
#define GWAC_PW0_M  0xfu
#define GWAC_PW0(x) ((x) & GWAC_PW0_M)

#define CISx_ROIS  (1 << 6)
#define CISx_WBEIS (1 << 5)
#define CISx_RBEIS (1 << 4)
#define CISx_FIS   (1 << 3)
#define CISx_DIS   (1 << 2)
#define CISx_LIS   (1 << 1)
#define CISx_BIS   (1 << 0)

#define CSAx_SA_M  0xffffffffu
#define CSAx_SA(x) ((x) & CSAx_SA_M)

#define CDAx_DA_M  0xffffffffu
#define CDAx_DA(x) ((x) & CDAx_DA_M)

#define CNDAx_NDA_M  0xfffffffdu
#define CNDAx_NDA(x) ((x) & CNDAx_NDA_M)
#define CNDAx_NDAIF  (1 << 0)

#define CNDCx_NDVIEW_M  0x3u
#define CNDCx_NDVIEW(x) (((x) & CNDCx_NDVIEW_M) << 3)
#define CNDCx_NDDUP     (1 << 2)
#define CNDCx_NDSUP     (1 << 1)
#define CNDCx_NDE       (1 << 0)

#define CUBCx_UBLEN_M  0xffffffu
#define CUBCx_UBLEN(x) ((x) & CUBCx_UBLEN_M)

#define CBCx_BLEN_M 0xfffu
#define CBCx_BLEN(x) ((x) & CBCx_BLEN_M)

#define CCx_PERID_M   0x7fu
#define CCx_PERID(x)  (((x) & CCx_PERID_M) << 24)
#define CCx_WRIP      (1 << 23)
#define CCx_RDIP      (1 << 22)
#define CCx_INITD     (1 << 21)
#define CCx_DAM_M     0x3u
#define CCx_DAM(x)    (((x) & CCx_DAM_M) << 18)
#define CCx_SAM_M     0x3u
#define CCx_SAM(x)    (((x) & CCx_SAM_M) << 16)
#define CCx_DIF       (1 << 14)
#define CCx_SIF       (1 << 13)
#define CCx_DWIDTH_M  0x3u
#define CCx_DWIDTH(x) (((x) & CCx_DWIDTH_M) << 11)
#define CCx_CSIZE_M   0x7u
#define CCx_CSIZE(x)  (((x) & CCx_CSIZE_M) << 8)
#define CCx_MEMSET    (1 << 7)
#define CCx_SWREQ     (1 << 6)
#define CCx_DSYNC     (1 << 4)
#define CCx_MBSIZE_M  0x3u
#define CCx_MBSIZE(x) (((x) & CCx_MBSIZE_M) << 1)
#define CCx_TYPE      (1 << 0)

int dma_atmel_xdmac_init(struct dma *ctx, int base, size_t channel)
{
    picoRTOS_assert(channel < (size_t)DMA_ATMEL_XDMAC_CHANNEL_COUNT,
                    return -EINVAL);

    ctx->base = (struct DMA_ATMEL_XDMAC*)base; // NOLINT
    ctx->channel = channel;
    ctx->CC = 0;

    return 0;
}

int dma_atmel_xdmac_setup(struct dma *ctx, const struct dma_atmel_xdmac_settings *settings)
{
    picoRTOS_assert(settings->perid <= CCx_PERID_M, return -EINVAL);
    picoRTOS_assert(settings->swreq < DMA_ATMEL_XDMAC_SWREQ_COUNT, return -EINVAL);
    picoRTOS_assert(settings->dsync < DMA_ATMEL_XDMAC_DSYNC_COUNT, return -EINVAL);
    picoRTOS_assert(settings->type < DMA_ATMEL_XDMAC_TYPE_COUNT, return -EINVAL);

    ctx->CC = (uint32_t)(CCx_PERID(settings->perid) |
                         ((int)settings->swreq != 0 ? CCx_SWREQ : 0) |
                         ((int)settings->dsync != 0 ? CCx_DSYNC : 0) |
                         ((int)settings->type != 0 ? CCx_TYPE : 0) |
                         ((settings->perid & 0x1) != 0 ? CCx_DIF : CCx_SIF));
    /* nothing to say */
    return 0;
}

/* hooks */

int dma_setup(struct dma *ctx, const struct dma_xfer *xfer)
{
    picoRTOS_assert(xfer->size <= sizeof(uint32_t), return -EINVAL);

    uint32_t CC = 0;

    /* clear status */
    /*@i@*/ (void)ctx->base->C[ctx->channel].CIS;

    /* addresses */
    ctx->base->C[ctx->channel].CSA = (uint32_t)xfer->saddr;
    ctx->base->C[ctx->channel].CDA = (uint32_t)xfer->daddr;
    /* attributes */
    if (xfer->incr_read != DMA_XFER_INCREMENT_OFF) CC |= CCx_SAM(1);
    if (xfer->incr_write != DMA_XFER_INCREMENT_OFF) CC |= CCx_DAM(1);
    CC |= CCx_DWIDTH(xfer->size >> 1);
    ctx->base->C[ctx->channel].CUBC = (uint32_t)(xfer->byte_count / xfer->size);
    /* program CC */
    ctx->base->C[ctx->channel].CC = CC | ctx->CC;

    /* according to documentation */
    ctx->base->C[ctx->channel].CNDC = 0;
    ctx->base->C[ctx->channel].CBC = 0;
    ctx->base->C[ctx->channel].CDS_MSP = 0;
    ctx->base->C[ctx->channel].CSUS = 0;
    ctx->base->C[ctx->channel].CDUS = 0;

    ctx->base->GE = (uint32_t)(1 << ctx->channel);
    return 0;
}

int dma_xfer(struct dma *ctx, const struct dma_xfer *xfer)
{
    int res;

    if ((res = dma_setup(ctx, xfer)) < 0)
        return res;

    /* start */
    ctx->base->GSWR = (uint32_t)(1 << ctx->channel);
    return 0;
}

int dma_xfer_done(struct dma *ctx)
{
    if ((ctx->base->C[ctx->channel].CIS & CISx_BIS) == 0)
        return -EAGAIN;

    /* debatable */
    ctx->base->GD = (uint32_t)(1 << ctx->channel);
    return 0;
}

struct dma *dma_claim(struct dma *ctx)
{
    picoRTOS_mpu_add_region(ctx->base, sizeof(*ctx->base),
                            MM_URW | MM_NON_CACHEABLE);
    return ctx;
}
