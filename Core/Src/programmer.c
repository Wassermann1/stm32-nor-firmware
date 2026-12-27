#include "programmer.h"
#include "flash_ops.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <string.h>

static void Reply(const char *text)
{
    CDC_SendAndWait((const uint8_t *)text, (uint16_t)strlen(text));
}

/* IEEE CRC-32 over little-endian byte address followed by the payload.
 * Include the address so a stale block cannot be mistaken for the next one. */
static uint32_t BlockCRC(uint32_t address, const uint8_t *data, uint32_t length)
{
    static uint32_t table[256];
    if (!table[1]) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t v = i;
            for (unsigned bit = 0; bit < 8; ++bit)
                v = (v >> 1) ^ ((v & 1U) ? 0xEDB88320U : 0U);
            table[i] = v;
        }
    }
    uint32_t crc = 0xFFFFFFFFU ^ address;
    for (unsigned i = 0; i < 4; ++i)
        crc = table[crc & 255U] ^ (crc >> 8);
    for (uint32_t i = 0; i < length; ++i)
        crc = table[(crc ^ data[i]) & 255U] ^ (crc >> 8);
    return ~crc;
}

#define MAX_READ_BYTES 8192U
#define MAX_WRITE_BYTES 512U

static uint8_t ValidRange(uint32_t addr, uint32_t count, uint32_t limit)
{
    return count && count <= limit && !((addr | count) & 1U) &&
           addr <= 0x04000000U - count;
}

/* Static storage remains valid if a TX times out. Don't touch this buffer
 * again until the previous IN transfer has completed. */
static uint16_t txWords[MAX_READ_BYTES / 2 + 2];

static uint8_t SendWords(uint32_t addr, uint32_t count, uint8_t checked)
{
    if (!CDC_TxIdle()) return 0;
    FlashActivity();
    ReadWords(addr, txWords, count / 2);
    uint8_t *payload = (uint8_t *)txWords;
    if (checked) {
        uint32_t crc = BlockCRC(addr, payload, count);
        memcpy(payload + count, &crc, sizeof(crc));
        count += sizeof(crc);
    }
    return CDC_SendAndWait(payload, count);
}

static void Identify(void)
{
    NOR_IDTypeDef id;
    static char response[32];
    if (ReadFlashID(&id) != HAL_OK) {
        Reply("ERR\r\n");
        return;
    }
    snprintf(response, sizeof(response), "%02X %04X %04X %04X\r\n",
             id.Manufacturer_Code & 0xFFU, id.Device_Code1, id.Device_Code2, id.Device_Code3);
    Reply(response);
}

static void ReadBlock(const char *cmd)
{
    uint32_t addr, count;
    char extra;
    if (sscanf(cmd + 11, "%lx %lx %c", &addr, &count, &extra) != 2 ||
        !ValidRange(addr, count, MAX_READ_BYTES)) {
        Reply("Error range\r\n");
        return;
    }
    if (!addr) ResetFlash();
    SendWords(addr, count, 1);
}

static void ReadStream(const char *cmd)
{
    uint32_t total = 1048576, chunk = 512;
    char extra;
    if (strncmp(cmd, "READ_TEST ", 10) == 0) {
        if (sscanf(cmd + 10, "%lu %lu %c", &total, &chunk, &extra) != 2 ||
            !ValidRange(0, chunk, MAX_READ_BYTES)) {
            Reply("Error chunk\r\n");
            return;
        }
    } else if (cmd[9] && sscanf(cmd + 9, " %lu %c", &total, &extra) != 1) {
        Reply("Error size\r\n");
        return;
    }
    if (!ValidRange(0, total, 0x04000000U)) {
        Reply("Error invalid dump size\r\n");
        return;
    }
    ResetFlash();
    static const uint8_t start[] = "START_DUMP\r\n";
    if (!CDC_SendAndWait(start, sizeof(start) - 1)) return;
    for (uint32_t addr = 0; addr < total; ) {
        uint32_t count = total - addr;
        if (count > chunk) count = chunk;
        if (!SendWords(addr, count, 0)) return;
        addr += count;
    }
    Reply("END_DUMP\r\n");
    FlashActivityEnd();
}

static void Configure(const char *cmd)
{
    unsigned addset, addhld, datast, busturn;
    /* newlib-nano does not reliably support the hh scanf modifier. */
    if (sscanf(cmd + 7, "%u %u %u %u", &addset, &addhld, &datast, &busturn) == 4 &&
        IS_FMC_ADDRESS_SETUP_TIME(addset) && IS_FMC_ADDRESS_HOLD_TIME(addhld) &&
        IS_FMC_DATASETUP_TIME(datast) && IS_FMC_TURNAROUND_TIME(busturn)) {
        NOR_TimingSpec spec = {addset, addhld, datast, busturn};
        Reply(FSMC_ApplyTimings(&spec) == HAL_OK ?
                  "FSMC timing updated\r\n" : "FSMC timing update failed\r\n");
    } else {
        Reply("Error invalid CONFIG parameters\r\n");
    }
}

static void Erase(void)
{
    Reply("Starting chip erase\r\n");
    FlashEraseStart();
    HAL_StatusTypeDef status = EraseChip();
    FlashActivityEnd();
    if (status == HAL_TIMEOUT) {
        Reply("ChipErase ERROR - timeout\r\n");
    } else if (status == HAL_ERROR) {
        Reply("ChipErase ERROR\r\n");
    } else {
        Reply("ChipErase SUCCESS\r\n");
    }
}

static void WriteBlock(const char *cmd, uint8_t checked, uint8_t diagnostic)
{
    uint32_t addr, len, expected = 0;
    char extra;
    int valid = checked ?
        sscanf(cmd + 10, "%lx %lx %lx %c", &addr, &len, &expected, &extra) == 3 :
        sscanf(cmd + 10, "%lx %lx %c", &addr, &len, &extra) == 2;
    if (!valid || !ValidRange(addr, len, MAX_WRITE_BYTES)) {
        Reply("Error range\r\n");
        return;
    }
    static uint8_t block[MAX_WRITE_BYTES];
    if (!CDC_ReceiveBin(block, len, 1500)) {
        Reply("Error RX incomplete or overrun\r\n");
        return;
    }
    if (checked && BlockCRC(addr, block, len) != expected) {
        Reply("Error CRC\r\n");
        return;
    }
    FlashActivity();
    if (diagnostic) {
        Reply("CHECK_OK\r\n");
        return;
    }

    NOR_WriteError error;
    const char *reason = ProgramBlock(addr, block, len, &error);

    if (reason == NULL) {
        Reply("WRITE_OK\r\n");
    } else {
        static char message[96];
        snprintf(message, sizeof(message),
                 "Error %s addr=0x%08lX expected=0x%04X actual=0x%04X\r\n",
                 reason, (unsigned long)error.offset, error.expected, error.actual);
        Reply(message);
    }
}

void Programmer_Execute(const char *cmd)
{
    if (strncmp(cmd, "READ_ID", 7) == 0) {
        Identify();
    } else if (strcmp(cmd, "CDC_INFO") == 0) {
        Reply("CDC1 CRC32 8192 512\r\n");
    } else if (strncmp(cmd, "READ_BLOCK ", 11) == 0) {
        ReadBlock(cmd);
    } else if (strncmp(cmd, "READ_FULL", 9) == 0 || strncmp(cmd, "READ_TEST ", 10) == 0) {
        ReadStream(cmd);
    } else if (strncmp(cmd, "CONFIG ", 7) == 0) {
        Configure(cmd);
    } else if (strcmp(cmd, "CHIP_ERASE") == 0) {
        Erase();
    } else if (strncmp(cmd, "WRITE_BIN ", 10) == 0) {
        WriteBlock(cmd, 0, 0);
    } else if (strncmp(cmd, "WRITE_CRC ", 10) == 0) {
        WriteBlock(cmd, 1, 0);
    } else if (strncmp(cmd, "CHECK_CRC ", 10) == 0) {
        WriteBlock(cmd, 1, 1);
    } else if (strcmp(cmd, "RESET_FLASH") == 0) {
        FlashActivityEnd();
        ResetFlash();
        Reply("OK\r\n");
    } else if (*cmd) {
        Reply("Unknown command\r\n");
    }
}
