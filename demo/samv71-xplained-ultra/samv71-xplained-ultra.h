#ifndef SAMV71_XPLAINED_ULTRA_H
#define SAMV71_XPLAINED_ULTRA_H

#include <generated/autoconf.h>

#include "gpio-atmel_pio.h"
#include "can-bosch_mcan.h"
#include "adc-atmel_afec.h"
#include "pwm-atsamx7x_tc.h"
#include "uart-atsamx7x_usart.h"
#include "flash-atmel_eefc.h"
#if CONFIG_SPI_ATSAMX7X_DMA == 1
# include "spi-atsamx7x+dma.h"
#else
# include "spi-atsamx7x.h"
#endif

struct samv71_xplained_ultra {
    struct gpio USER_LED0;
    struct can CAN;
    struct adc POT;
    struct pwm PWM;
    struct uart UART;
    struct flash FLASH;
    struct spi SPI;
};

int samv71_xplained_ultra_init(/*@out@*/ struct samv71_xplained_ultra *ctx);

#endif
