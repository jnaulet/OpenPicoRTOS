#ifndef SPI_ATSAMX7X_IRQDRIVEN_H
#define SPI_ATSAMX7X_IRQDRIVEN_H

#include "spi+safety.h"
#include "clock.h"

#include "fifo.h"
#include "picoRTOS_types.h"

#include <stdint.h>
#include <stdbool.h>

struct SPI_ATSAMX7X;

typedef enum {
    SPI_ATSAMX7X_STATE_START,
    SPI_ATSAMX7X_STATE_XFER,
    SPI_ATSAMX7X_STATE_COUNT
} spi_atsamx7x_state_t;

#define SPI_ATSAMX7X_CS_COUNT 4 /* TODO: move to device ? */
#define SPI_ATSAMX7X_FRAME_NBITS_MIN 8
#define SPI_ATSAMX7X_FRAME_NBITS_MAX 16

struct spi {
    /*@temp@*/ struct SPI_ATSAMX7X *base;
    clock_id_t clkid;
    clock_freq_t freq;
    int balance;
    size_t frame_nbits;
    size_t frame_width;
    uint32_t pcs;
    /* IRQ-driven opt */
    struct fifo_head rx_fifo;
    struct fifo_head tx_fifo;
    uint8_t rx_buf[32];     /* FIXME */
    uint8_t tx_buf[32];     /* FIXME */
};

int spi_atsamx7x_irqdriven_init(/*@out@*/ struct spi *ctx, int base, clock_id_t clkid, picoRTOS_irq_t irq);

/* Runtime calls:
 * int spi_setup(struct spi *ctx, const struct spi_settings *settings);
 * int spi_xfer(struct spi *ctx, void *rx, const void *tx, size_t n);
 * struct spi *spi_claim(struct spi *ctx);
 */

#endif
