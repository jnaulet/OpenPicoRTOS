#ifndef SPI_ATSAMX7X_DMA_H
#define SPI_ATSAMX7X_DMA_H

#include "spi+safety.h"
#include "clock.h"
#include "dma.h"

#include <stdint.h>
#include <stdbool.h>

struct SPI_ATSAMX7X;

#define SPI_ATSAMX7X_CS_COUNT 4 /* TODO: move to device ? */
#define SPI_ATSAMX7X_FRAME_NBITS_MIN 8
#define SPI_ATSAMX7X_FRAME_NBITS_MAX 16

struct spi {
    /*@temp@*/ struct SPI_ATSAMX7X *base;
    clock_id_t clkid;
    clock_freq_t freq;
    size_t frame_nbits;
    size_t frame_width;
    /* dma */
    /*@temp@*/ struct dma *tx_dma;
    /*@temp@*/ struct dma *rx_dma;
    bool pending;
    uint32_t tx_buf[32] __attribute__((aligned(4)));    /* FIXME */
    uint32_t rx_buf[32] __attribute__((aligned(4)));    /* FIXME */
};

int spi_atsamx7x_dma_init(/*@out@*/ struct spi *ctx, int base, clock_id_t clkid,
                          struct dma *rx_dma, struct dma *tx_dma);

/* Runtime calls:
 * int spi_setup(struct spi *ctx, const struct spi_settings *settings);
 * int spi_xfer(struct spi *ctx, void *rx, const void *tx, size_t n);
 * struct spi *spi_claim(struct spi *ctx);
 */

#endif
