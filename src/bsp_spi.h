#pragma once

#include <Arduino.h>
#include <SPI.h>

extern SPIClass bsp_spi;

void bsp_spi_init(void);
bool bsp_spi_lock(int timeout_ms);
void bsp_spi_unlock(void);
