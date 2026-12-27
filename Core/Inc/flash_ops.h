#ifndef FLASH_OPS_H
#define FLASH_OPS_H

#include "main.h"

typedef struct {
    uint16_t addset;
    uint16_t addhld;
    uint16_t datast;
    uint16_t busturn;
} NOR_TimingSpec;

typedef struct {
    uint32_t offset;
    uint16_t expected;
    uint16_t actual;
} NOR_WriteError;

HAL_StatusTypeDef FSMC_ApplyTimings(const NOR_TimingSpec *spec);
HAL_StatusTypeDef ReadFlashID(NOR_IDTypeDef *id);
void ResetFlash(void);
HAL_StatusTypeDef EraseChip(void);

/* Caller validates the byte range and x16 alignment before accessing NOR. */
void ReadWords(uint32_t byteOffset, uint16_t *dst, uint32_t words);
const char *ProgramBlock(uint32_t addr, const uint8_t *block, uint32_t len, NOR_WriteError *error);

#endif
