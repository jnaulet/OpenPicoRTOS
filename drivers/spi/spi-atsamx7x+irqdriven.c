#include "spi-atsamx7x+irqdriven.h"

#include "picoRTOS.h"
#include "picoRTOS_port.h"

struct SPI_ATSAMX7X {
    volatile uint32_t SPI_CR;
    volatile uint32_t SPI_MR;
    volatile uint32_t SPI_RDR;
    volatile uint32_t SPI_TDR;
    volatile uint32_t SPI_SR;
    volatile uint32_t SPI_IER;
    volatile uint32_t SPI_IDR;
    volatile uint32_t SPI_IMR;
    uint32_t RESERVED0[4];
    volatile uint32_t SPI_CSR[SPI_ATSAMX7X_CS_COUNT];
    uint32_t RESERVED1[41];
    volatile uint32_t SPI_WPMR;
    volatile uint32_t SPI_WPSR;
};

#define SPI_CR_LASTXFER (1 << 24)
#define SPI_CR_SWRST  (1 << 7)
#define SPI_CR_SPIDIS (1 << 1)
#define SPI_CR_SPIEN  (1 << 0)

#define SPI_MR_DLYBCS_M  0xffu
#define SPI_MR_DLYBCS(x) (((x) & SPI_MODE_DLYBCS_M) << 24)
#define SPI_MR_PCS_M     0xfu
#define SPI_MR_PCS(x)    (((x) & SPI_MR_PCS_M) << 16)
#define SPI_MR_LLB       (1 << 7)
#define SPI_MR_WDRBT     (1 << 5)
#define SPI_MR_MODFIS    (1 << 4)
#define SPI_MR_PCSDEC    (1 << 2)
#define SPI_MR_PS        (1 << 1)
#define SPI_MR_MSTR      (1 << 0)

#define SPI_RDR_PCS_M      0xfu
#define SPI_RDR_PCS_GET(x) (((x) >> 16) & SPI_RDR_PCS_M)

#define SPI_TDR_LASTXFER (1 << 24)
#define SPI_TDR_PCS_M    0xfu
#define SPI_TDR_PCS(x)   (((x) & SPI_TDR_PCS_M) << 16)

#define SPI_SR_SPIENS  (1 << 16)
#define SPI_SR_UNDES   (1 << 10)
#define SPI_SR_TXEMPTY (1 << 9)
#define SPI_SR_NSSR    (1 << 8)
#define SPI_SR_OVRES   (1 << 3)
#define SPI_SR_MODF    (1 << 2)
#define SPI_SR_TDRE    (1 << 1)
#define SPI_SR_RDRF    (1 << 0)

#define SPI_CSRn_DLYBCT_M  0xffu
#define SPI_CSRn_DLYBCT(x) (((x) & SPI_CSRn_DLYBCT_M) << 24)
#define SPI_CSRn_DLYBS_M   0xffu
#define SPI_CSRn_DLYBS(x)  (((x) & SPI_CSRn_DLYBS_M) << 16)
#define SPI_CSRn_SCBR_M    0xffu
#define SPI_CSRn_SCBR(x)   (((x) & SPI_CSRn_SCBR_M) << 8)
#define SPI_CSRn_BITS_M    0xfu
#define SPI_CSRn_BITS(x)   (((x) & SPI_CSRn_BITS_M) << 4)
#define SPI_CSRn_CSAAT     (1 << 3)
#define SPI_CSRn_CSNAAT    (1 << 2)
#define SPI_CSRn_NCPHA     (1 << 1)
#define SPI_CSRn_CPOL      (1 << 0)

#define SPI_WPMR_WPKEY_M 0xffffffu
#define SPI_WPMR_WKEY(x) (((x) & SPI_WPMR_WPKEY_M) << 8)
#define SPI_WPMR_WPCREN  (1 << 2)
#define SPI_WPMR_WPITEN  (1 << 1)
#define SPI_WPMR_WPEN    (1 << 0)

static void spi_isr(void *priv)
{
    int deadlock = CONFIG_DEADLOCK_COUNT;
    struct spi *ctx = (struct spi*)priv;

    /* rx */
    while ((ctx->base->SPI_SR & SPI_SR_RDRF) != 0 &&
           deadlock-- != 0) {
        /* store data if possible */
        if (fifo_head_is_writable(&ctx->rx_fifo)) {
            ctx->rx_buf[ctx->rx_fifo.w] = (uint8_t)ctx->base->SPI_RDR;
            fifo_head_push(&ctx->rx_fifo);
        }else{ /* drop */
            /*@i@*/ (void)ctx->base->SPI_RDR;
            break;
        }
    }

    /* check */
    picoRTOS_assert_void(deadlock != -1);

    /* tx */
    while ((ctx->base->SPI_SR & SPI_SR_TDRE) != 0 &&
           deadlock-- != 0) {
        /* unstack data if possible */
        if (fifo_head_is_readable(&ctx->tx_fifo)) {
            fifo_head_pop(&ctx->tx_fifo);
            ctx->base->SPI_TDR = ((uint32_t)SPI_TDR_PCS(ctx->pcs) |
                                  (uint32_t)ctx->tx_buf[ctx->tx_fifo.r]);
        }else{
            /* disable */
            ctx->base->SPI_IDR = (uint32_t)SPI_SR_TDRE;
            break;
        }
    }

    /* check */
    picoRTOS_assert_void(deadlock != -1);
}

/* Function: spi_atsamx7x_irqdriven_init
 * Initializes a SPI
 *
 * Parameters:
 *  ctx - The SPI to init
 *  base - The SPI base address
 *  clkid - The clock id for this SPI
 *  irq - The IRQ for this SPI
 *
 * Returns:
 * 0 if success, -errno otherwise
 */
int spi_atsamx7x_irqdriven_init(struct spi *ctx, int base, clock_id_t clkid, picoRTOS_irq_t irq)
{
    ctx->base = (struct SPI_ATSAMX7X*)base; // NOLINT
    ctx->clkid = clkid;
    ctx->frame_nbits = (size_t)8;
    ctx->frame_width = (size_t)1;
    ctx->balance = 0;
    ctx->pcs = 0;

    ctx->freq = clock_get_freq(clkid);
    picoRTOS_assert(ctx->freq > 0, return -EIO);

    fifo_head_init(&ctx->rx_fifo, sizeof(ctx->rx_buf) - 1);
    fifo_head_init(&ctx->tx_fifo, sizeof(ctx->tx_buf) - 1);

    /* register interrupt */
    picoRTOS_register_interrupt(irq, spi_isr, ctx);

    /* reset & enable */
    ctx->base->SPI_CR = (uint32_t)SPI_CR_SWRST;
    ctx->base->SPI_CR = (uint32_t)SPI_CR_SPIEN;

    /* wait data read before transfer */
    ctx->base->SPI_MR |= SPI_MR_WDRBT;
    ctx->base->SPI_MR |= SPI_MR_PS;

    /* interrupts signals */
    ctx->base->SPI_IDR = (uint32_t)-1;
    arch_enable_interrupt(irq);

    /* mpu */
    arch_mpu_add_region(PID_IRQ((int)irq), ctx->base, sizeof(*ctx->base), MM_PRW | MM_NON_CACHEABLE);
    arch_mpu_add_region(PID_IRQ((int)irq), ctx, sizeof(*ctx), MM_PRW);

    return 0;
}

static int set_bitrate(struct spi *ctx, size_t cs, unsigned long bitrate)
{
    picoRTOS_assert(cs < (size_t)SPI_ATSAMX7X_CS_COUNT, return -EINVAL);
    picoRTOS_assert(bitrate > 0, return -EINVAL);

    ctx->base->SPI_CSR[cs] &= SPI_CSRn_SCBR(SPI_CSRn_SCBR_M);
    ctx->base->SPI_CSR[cs] |= SPI_CSRn_SCBR((unsigned long)ctx->freq / bitrate);

    return 0;
}

static int set_clkmode(struct spi *ctx, size_t cs, spi_clock_mode_t clkmode)
{
    picoRTOS_assert(cs < (size_t)SPI_ATSAMX7X_CS_COUNT, return -EINVAL);
    picoRTOS_assert(clkmode != SPI_CLOCK_MODE_IGNORE, return -EINVAL);
    picoRTOS_assert(clkmode < SPI_CLOCK_MODE_COUNT, return -EINVAL);

    switch (clkmode) {
    case SPI_CLOCK_MODE_0:
        ctx->base->SPI_CSR[cs] &= ~SPI_CSRn_CPOL;
        ctx->base->SPI_CSR[cs] |= SPI_CSRn_NCPHA;
        break;

    case SPI_CLOCK_MODE_1:
        ctx->base->SPI_CSR[cs] &= ~SPI_CSRn_CPOL;
        ctx->base->SPI_CSR[cs] &= ~SPI_CSRn_NCPHA;
        break;

    case SPI_CLOCK_MODE_2:
        ctx->base->SPI_CSR[cs] |= SPI_CSRn_CPOL;
        ctx->base->SPI_CSR[cs] |= SPI_CSRn_NCPHA;
        break;

    case SPI_CLOCK_MODE_3:
        ctx->base->SPI_CSR[cs] |= SPI_CSRn_CPOL;
        ctx->base->SPI_CSR[cs] &= ~SPI_CSRn_NCPHA;
        break;

    default:
        picoRTOS_assert_void(false);
        /*@notreached@*/
        return -EINVAL;
    }

    return 0;
}

static int set_frame_nbits(struct spi *ctx, size_t cs, size_t frame_nbits)
{
#define div_ceil(x, y) (((x) + ((y) - 1)) / (y))
    picoRTOS_assert(cs < (size_t)SPI_ATSAMX7X_CS_COUNT, return -EINVAL);
    picoRTOS_assert(frame_nbits >= (size_t)SPI_ATSAMX7X_FRAME_NBITS_MIN, return -EINVAL);
    picoRTOS_assert(frame_nbits <= (size_t)SPI_ATSAMX7X_FRAME_NBITS_MAX, return -EINVAL);

    size_t bits = frame_nbits - (size_t)SPI_ATSAMX7X_FRAME_NBITS_MIN;

    ctx->base->SPI_CSR[cs] &= ~SPI_CSRn_BITS(SPI_CSRn_BITS_M);
    ctx->base->SPI_CSR[cs] |= SPI_CSRn_BITS(bits);

    ctx->frame_nbits = frame_nbits;
    ctx->frame_width = div_ceil(frame_nbits, (size_t)8);

#undef div_ceil
    return 0;
}

static int set_mode(struct spi *ctx, spi_mode_t mode)
{
    picoRTOS_assert(mode != SPI_MODE_IGNORE, return -EINVAL);
    picoRTOS_assert(mode < SPI_MODE_COUNT, return -EINVAL);

    if (mode == SPI_MODE_MASTER) ctx->base->SPI_MR |= SPI_MR_MSTR;
    else ctx->base->SPI_MR &= ~SPI_MR_MSTR;

    return 0;
}

int spi_setup(struct spi *ctx, const struct spi_settings *settings)
{
    picoRTOS_assert(settings->cs < (size_t)SPI_ATSAMX7X_CS_COUNT,
                    return -EINVAL);

    int res;

    if (settings->bitrate != 0 &&
        (res = set_bitrate(ctx, settings->cs, settings->bitrate)) < 0)
        return res;

    if (settings->clkmode != SPI_CLOCK_MODE_IGNORE &&
        (res = set_clkmode(ctx, settings->cs, settings->clkmode)) < 0)
        return res;

    if (settings->frame_nbits != 0 &&
        (res = set_frame_nbits(ctx, settings->cs, settings->frame_nbits)) < 0)
        return res;

    if (settings->mode != SPI_MODE_IGNORE &&
        (res = set_mode(ctx, settings->mode)) < 0)
        return res;

    /* ignore cs_pol */

    /* cs */
    ctx->pcs = (uint32_t) ~(1 << settings->cs);
    ctx->base->SPI_CSR[settings->cs] |= SPI_CSRn_CSAAT;

    return 0;
}

int spi_xfer(struct spi *ctx, void *rx, const void *tx, size_t n)
{
    picoRTOS_assert(n > 0, return -EINVAL);
    picoRTOS_assert((n & (ctx->frame_width - 1)) == 0, return -EINVAL);

    size_t recv = 0;
    uint8_t *rx8 = (uint8_t*)rx;
    const uint8_t *tx8 = (const uint8_t*)tx;

    while (recv != n) {

        int res;
        bool xfer_occurred = false;
        size_t tx_n = recv + ctx->balance;

        if (tx_n < n) {
            /* fill up TX FIFO */
            if (fifo_head_is_writable(&ctx->tx_fifo)) {
                ctx->tx_buf[ctx->tx_fifo.w] = tx8[tx_n];
                fifo_head_push(&ctx->tx_fifo);
                /* sync */
                ctx->balance += 1;
                xfer_occurred = true;
                /* trigger tx isr */
                ctx->base->SPI_IER = (uint32_t)SPI_SR_TDRE;
            }
        }

        if (fifo_head_is_readable(&ctx->rx_fifo)) {
            fifo_head_pop(&ctx->rx_fifo);
            rx8[recv] = ctx->rx_buf[ctx->rx_fifo.r];
            /* sync */
            recv += (size_t)1;
            ctx->balance -= 1;
            xfer_occurred = true;
            /* de-assert CS as fast as possible */
            if (recv == n)
                ctx->base->SPI_CR = (uint32_t)SPI_CR_LASTXFER;
        }

        /* nothing was xfered, out */
        if (!xfer_occurred)
            break;
    }

    if (recv == 0)
        return -EAGAIN;

    return (int)recv;
}

struct spi *spi_claim(struct spi *ctx)
{
    picoRTOS_mpu_add_region(ctx->base, sizeof(*ctx->base),
                            MM_URW | MM_NON_CACHEABLE);
    return ctx;
}
