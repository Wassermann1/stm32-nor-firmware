#include "flash_ops.h"

extern NOR_HandleTypeDef hnor1;

#define FSMC_NOR_BANK_ADDR 0x60000000U
#define NOR_ERASE_TIMEOUT 1200000U  /* HAL ticks, 20 minutes at 1 kHz */
#define NOR_PROG_TIMEOUT 10U
#define NOR_MASK_STATUS_DQ6 0x0040U
#define NOR_MASK_STATUS_DQ5 0x0020U

/* Command addresses are word indices. CDC offsets are bytes. */
#define NOR_WORD(index) (((volatile uint16_t *)FSMC_NOR_BANK_ADDR)[(index)])
#define NOR_AT(offset)  (*(volatile uint16_t *)(FSMC_NOR_BANK_ADDR + (offset)))

HAL_StatusTypeDef FSMC_ApplyTimings(const NOR_TimingSpec *spec) {

    /* Update only BTR1. Preserve NWAIT, GPIO and the detected command set. */
    FMC_NORSRAM_TimingTypeDef Timing = {0};
    Timing.AddressSetupTime      = spec->addset;
    Timing.AddressHoldTime       = spec->addhld;
    Timing.DataSetupTime         = spec->datast;
    Timing.BusTurnAroundDuration = spec->busturn;
    Timing.CLKDivision           = 16;
    Timing.DataLatency           = 17;
    Timing.AccessMode            = FMC_ACCESS_MODE_A;

    __DSB();
    __FMC_NORSRAM_DISABLE(hnor1.Instance, hnor1.Init.NSBank);
    HAL_StatusTypeDef status = FMC_NORSRAM_Timing_Init(hnor1.Instance, &Timing, hnor1.Init.NSBank);
    __FMC_NORSRAM_ENABLE(hnor1.Instance, hnor1.Init.NSBank);
    __DSB();
    uint32_t expected = spec->addset | (spec->addhld << 4) |
                        (spec->datast << 8) | (spec->busturn << 16);
    if ((hnor1.Instance->BTCR[hnor1.Init.NSBank + 1] & 0xFFFFFU) != expected)
        return HAL_ERROR;
    return status;
}

HAL_StatusTypeDef ReadFlashID(NOR_IDTypeDef *id)
{
    KickTheDog();
    HAL_StatusTypeDef status = HAL_NOR_Read_ID(&hnor1, id);
    if (HAL_NOR_ReturnToReadMode(&hnor1) != HAL_OK || status != HAL_OK)
        return HAL_ERROR;
    return HAL_OK;
}

void ReadWords(uint32_t byteOffset, uint16_t *dst, uint32_t words)
{
    const volatile uint16_t *src = &NOR_AT(byteOffset);
    for (uint32_t i = 0; i < words; ++i)
        dst[i] = src[i];
}

void ResetFlash(void)
{
    NOR_WORD(0) = 0x00F0U;
}

static HAL_StatusTypeDef WaitForErase(void)
{
    uint32_t start = HAL_GetTick();
    do {
        KickTheDog();
        HAL_Delay(1);
        uint16_t a = NOR_WORD(0);
        uint16_t b = NOR_WORD(0);
        if (!((a ^ b) & NOR_MASK_STATUS_DQ6)) return HAL_OK;
        if (b & NOR_MASK_STATUS_DQ5) {
            /* DQ5 may rise just as the array becomes readable. */
            a = NOR_WORD(0);
            b = NOR_WORD(0);
            return ((a ^ b) & NOR_MASK_STATUS_DQ6) ? HAL_ERROR : HAL_OK;
        }
    } while (HAL_GetTick() - start < NOR_ERASE_TIMEOUT);
    return HAL_TIMEOUT;
}

HAL_StatusTypeDef EraseChip(void)
{
    /* A low RY/BY# must not stall a status read past the IWDG period.
     * Only change ASYNCWAIT while the bank is disabled. */
    volatile uint32_t *control = &hnor1.Instance->BTCR[hnor1.Init.NSBank];
    uint32_t saved = *control;
    __DSB();
    __FMC_NORSRAM_DISABLE(hnor1.Instance, hnor1.Init.NSBank);
    *control = saved & ~FMC_ASYNCHRONOUS_WAIT_ENABLE;
    __DSB();
    ResetFlash();
    HAL_StatusTypeDef result = HAL_NOR_Erase_Chip(&hnor1, FSMC_NOR_BANK_ADDR);
    if (result == HAL_OK) result = WaitForErase();
    ResetFlash();
    __DSB();
    __FMC_NORSRAM_DISABLE(hnor1.Instance, hnor1.Init.NSBank);
    *control = saved;
    __DSB();
    return result;
}

static HAL_StatusTypeDef ProgramWord(uint32_t offset, uint16_t data)
{
    uint32_t start = HAL_GetTick();
    NOR_WORD(0x555U) = 0xAAU;
    NOR_WORD(0x2AAU) = 0x55U;
    NOR_WORD(0x555U) = 0xA0U;
    NOR_AT(offset) = data;

    /* Poll DQ6 at the programmed address. Never repeat the program pulse. */
    TimerDelay_us(50);
    do {
        uint16_t first = NOR_AT(offset);
        uint16_t second = NOR_AT(offset);
        if (((first ^ second) & NOR_MASK_STATUS_DQ6) == 0) {
            return HAL_OK;
        }
    } while ((HAL_GetTick() - start) < NOR_PROG_TIMEOUT);
    ResetFlash();
    return HAL_TIMEOUT;
}

const char *ProgramBlock(uint32_t addr, const uint8_t *block, uint32_t len, NOR_WriteError *error)
{
    ResetFlash();
    /* Check the entire incoming block before changing any word in it. */
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (uint32_t i = 0; i < len; i += 2) {
            uint32_t offset = addr + i;
            uint16_t data = block[i] | ((uint16_t)block[i + 1] << 8);
            uint16_t actual = NOR_AT(offset);
            if (actual == data) continue;
            *error = (NOR_WriteError){offset, data, actual};
            if ((actual & data) != data) return "ERASE_REQUIRED";
            if (pass == 0) continue;

            HAL_StatusTypeDef status = ProgramWord(offset, data);
            error->actual = NOR_AT(offset);
            if (status == HAL_TIMEOUT) return "TIMEOUT";
            if (error->actual != data) {
                ResetFlash();
                return "VERIFY";
            }
        }
    }
    return NULL;
}
