/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : usbd_cdc_if.c
  * @version        : v1.0_Cube
  * @brief          : Usb device for Virtual Com Port.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "usbd_cdc_if.h"

/* USER CODE BEGIN INCLUDE */
#include <string.h>
#include "main.h"
/* USER CODE END INCLUDE */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* Private variables ---------------------------------------------------------*/

/* USER CODE END PV */

/** @addtogroup STM32_USB_OTG_DEVICE_LIBRARY
  * @brief Usb device library.
  * @{
  */

/** @addtogroup USBD_CDC_IF
  * @{
  */

/** @defgroup USBD_CDC_IF_Private_TypesDefinitions USBD_CDC_IF_Private_TypesDefinitions
  * @brief Private types.
  * @{
  */

/* USER CODE BEGIN PRIVATE_TYPES */

/* USER CODE END PRIVATE_TYPES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Defines USBD_CDC_IF_Private_Defines
  * @brief Private defines.
  * @{
  */

/* USER CODE BEGIN PRIVATE_DEFINES */
/* USER CODE END PRIVATE_DEFINES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Macros USBD_CDC_IF_Private_Macros
  * @brief Private macros.
  * @{
  */

/* USER CODE BEGIN PRIVATE_MACRO */

/* USER CODE END PRIVATE_MACRO */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Variables USBD_CDC_IF_Private_Variables
  * @brief Private variables.
  * @{
  */

/* Create buffer for reception and transmission           */
/* It's up to user to redefine and/or remove those define */
/** Received data over USB are stored in this buffer      */
uint8_t UserRxBufferHS[APP_RX_DATA_SIZE];

/** Data to send over USB CDC are stored in this buffer   */
uint8_t UserTxBufferHS[APP_TX_DATA_SIZE];

/* USER CODE BEGIN PRIVATE_VARIABLES */

/* USB IRQ owns the active line. Main processes the other one in place. */
#define CMD_BUFFER_SIZE APP_RX_DATA_SIZE
static char lines[2][CMD_BUFFER_SIZE];
static volatile uint8_t activeLine;
static volatile uint16_t cmdLen;
static volatile uint8_t cmdReady;

enum { RX_PENDING, RX_COMPLETE, RX_OVERRUN };
static uint8_t *volatile bin_rx_buf = NULL;
static volatile uint32_t bin_rx_expected = 0;
static volatile uint32_t bin_rx_received = 0;
static volatile uint8_t rxState = RX_PENDING;
static volatile uint8_t badLine = 0;

static void ResetReceiver(void)
{
    bin_rx_buf = NULL;
    bin_rx_expected = bin_rx_received = 0;
    rxState = RX_PENDING;
    cmdLen = cmdReady = badLine = 0;
}


/* USER CODE END PRIVATE_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Exported_Variables USBD_CDC_IF_Exported_Variables
  * @brief Public variables.
  * @{
  */

extern USBD_HandleTypeDef hUsbDeviceHS;

/* USER CODE BEGIN EXPORTED_VARIABLES */
/* USER CODE END EXPORTED_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_FunctionPrototypes USBD_CDC_IF_Private_FunctionPrototypes
  * @brief Private functions declaration.
  * @{
  */

static int8_t CDC_Init_HS(void);
static int8_t CDC_DeInit_HS(void);
static int8_t CDC_Control_HS(uint8_t cmd, uint8_t* pbuf, uint16_t length);
static int8_t CDC_Receive_HS(uint8_t* pbuf, uint32_t *Len);
static int8_t CDC_TransmitCplt_HS(uint8_t *pbuf, uint32_t *Len, uint8_t epnum);

/* USER CODE BEGIN PRIVATE_FUNCTIONS_DECLARATION */
/* USER CODE END PRIVATE_FUNCTIONS_DECLARATION */

/**
  * @}
  */

USBD_CDC_ItfTypeDef USBD_Interface_fops_HS =
{
  CDC_Init_HS,
  CDC_DeInit_HS,
  CDC_Control_HS,
  CDC_Receive_HS,
  CDC_TransmitCplt_HS
};

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  Initializes the CDC media low layer over the USB HS IP
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_Init_HS(void)
{
  /* USER CODE BEGIN 8 */
  ResetReceiver();
  /* Set Application Buffers */
  USBD_CDC_SetTxBuffer(&hUsbDeviceHS, UserTxBufferHS, 0);
  USBD_CDC_SetRxBuffer(&hUsbDeviceHS, UserRxBufferHS);
  return (USBD_OK);
  /* USER CODE END 8 */
}

/**
  * @brief  DeInitializes the CDC media low layer
  * @param  None
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_DeInit_HS(void)
{
  /* USER CODE BEGIN 9 */
  ResetReceiver();
  return (USBD_OK);
  /* USER CODE END 9 */
}

/**
  * @brief  Manage the CDC class requests
  * @param  cmd: Command code
  * @param  pbuf: Buffer containing command data (request parameters)
  * @param  length: Number of data to be sent (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_Control_HS(uint8_t cmd, uint8_t* pbuf, uint16_t length)
{
  /* USER CODE BEGIN 10 */
  switch(cmd)
  {
  case CDC_SEND_ENCAPSULATED_COMMAND:

    break;

  case CDC_GET_ENCAPSULATED_RESPONSE:

    break;

  case CDC_SET_COMM_FEATURE:

    break;

  case CDC_GET_COMM_FEATURE:

    break;

  case CDC_CLEAR_COMM_FEATURE:

    break;

  /*******************************************************************************/
  /* Line Coding Structure                                                       */
  /*-----------------------------------------------------------------------------*/
  /* Offset | Field       | Size | Value  | Description                          */
  /* 0      | dwDTERate   |   4  | Number |Data terminal rate, in bits per second*/
  /* 4      | bCharFormat |   1  | Number | Stop bits                            */
  /*                                        0 - 1 Stop bit                       */
  /*                                        1 - 1.5 Stop bits                    */
  /*                                        2 - 2 Stop bits                      */
  /* 5      | bParityType |  1   | Number | Parity                               */
  /*                                        0 - None                             */
  /*                                        1 - Odd                              */
  /*                                        2 - Even                             */
  /*                                        3 - Mark                             */
  /*                                        4 - Space                            */
  /* 6      | bDataBits  |   1   | Number Data bits (5, 6, 7, 8 or 16).          */
  /*******************************************************************************/
  case CDC_SET_LINE_CODING:

    break;

  case CDC_GET_LINE_CODING:

    break;

  case CDC_SET_CONTROL_LINE_STATE:
    break;

case CDC_SEND_BREAK:

    break;

  default:
    break;
  }

  return (USBD_OK);
  /* USER CODE END 10 */
}

/**
  * @brief Data received over USB OUT endpoint are sent over CDC interface
  *         through this function.
  *
  *         @note
  *         This function will issue a NAK packet on any OUT packet received on
  *         USB endpoint until exiting this function. If you exit this function
  *         before transfer is complete on CDC interface (ie. using DMA controller)
  *         it will result in receiving more data while previous ones are still
  *         not sent.
  *
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAILL
  */
static int8_t CDC_Receive_HS(uint8_t* Buf, uint32_t *Len)
{
  /* USER CODE BEGIN 11 */
    char *cmdBuffer = lines[activeLine];
    if (bin_rx_buf != NULL) {
        uint32_t left = bin_rx_expected - bin_rx_received;
        if (rxState == RX_OVERRUN || *Len > left) {
            rxState = RX_OVERRUN;  /* Reject overrun, never program a prefix. */
        } else {
            memcpy(bin_rx_buf + bin_rx_received, Buf, *Len);
            bin_rx_received += *Len;
            if (bin_rx_received == bin_rx_expected) rxState = RX_COMPLETE;
        }
    } else {
        /* One outstanding command. CRLF may be split across USB packets.
         * Do not turn the LF of a header into the first byte of payload. */
        for (uint32_t i = 0; i < *Len && !cmdReady; ++i) {
            uint8_t c = Buf[i];
            if (c == '\n') {
                if (badLine) {
                    cmdBuffer[0] = '?';
                    cmdLen = 1;
                    badLine = 0;
                }
                if (cmdLen) {
                    cmdBuffer[cmdLen] = 0;
                    cmdReady = 1;
                }
            } else if (c != '\r') {
                if (c < 32 || c > 126 || cmdLen >= CMD_BUFFER_SIZE - 1) badLine = 1;
                else cmdBuffer[cmdLen++] = (char)c;
            }
        }
    }
    USBD_CDC_SetRxBuffer(&hUsbDeviceHS, UserRxBufferHS);
    return USBD_CDC_ReceivePacket(&hUsbDeviceHS);
  /* USER CODE END 11 */
}

/**
  * @brief  Data to send over USB IN endpoint are sent over CDC interface
  *         through this function.
  * @param  Buf: Buffer of data to be sent
  * @param  Len: Number of data to be sent (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL or USBD_BUSY
  */
uint8_t CDC_Transmit_HS(uint8_t* Buf, uint16_t Len)
{
  uint8_t result = USBD_OK;
  /* USER CODE BEGIN 12 */
  
  // Защита от null-указателя
  if (Buf == NULL || Len == 0) {
    return USBD_FAIL;
  }
  
  USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceHS.pClassData;
  
  // Проверяем валидность структуры
  if (hcdc == NULL) {
    return USBD_FAIL;
  }
  
  if (hcdc->TxState != 0){
    return USBD_BUSY;
  }
  USBD_CDC_SetTxBuffer(&hUsbDeviceHS, Buf, Len);
  result = USBD_CDC_TransmitPacket(&hUsbDeviceHS);
  /* USER CODE END 12 */
  return result;
}

/**
  * @brief  CDC_TransmitCplt_HS
  *         Data transmitted callback
  *
  *         @note
  *         This function is IN transfer complete callback used to inform user that
  *         the submitted Data is successfully sent over USB.
  *
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_TransmitCplt_HS(uint8_t *Buf, uint32_t *Len, uint8_t epnum)
{
  uint8_t result = USBD_OK;
  /* USER CODE BEGIN 14 */

  UNUSED(Buf);
  UNUSED(Len);
  UNUSED(epnum);
  /* USER CODE END 14 */
  return result;
}

/* USER CODE BEGIN PRIVATE_FUNCTIONS_IMPLEMENTATION */
/* A successful return means USB has released the buffer, including the ZLP. */
uint8_t CDC_SendAndWait(const uint8_t *data, uint16_t len)
{
    uint32_t start = HAL_GetTick();
    uint8_t queued = 0;
    while (HAL_GetTick() - start < 2000U) {
        USBD_CDC_HandleTypeDef *cdc = hUsbDeviceHS.pClassData;
        if (!cdc || hUsbDeviceHS.dev_state != USBD_STATE_CONFIGURED) return 0;
        if (queued) {
            if (cdc->TxState == 0) return 1;
        } else {
            uint8_t result = CDC_Transmit_HS((uint8_t *)data, len);
            if (result == USBD_OK) queued = 1;
            else if (result != USBD_BUSY) return 0;
        }
        KickTheDog();
    }
    return 0;
}

/**
 * @brief  Принять ровно len байт с таймаутом в мс.
 * @param  buf: буфер назначения
 * @param  len: ожидаемое число байт
 * @param  timeout_ms: максимальное время ожидания
 * @retval true в случае успеха, false при таймауте
 */
uint8_t CDC_ReceiveBin(uint8_t *buf, uint32_t len, uint32_t timeout_ms) {
    bin_rx_expected = len;
    bin_rx_received = 0;
    rxState = RX_PENDING;
    __DMB();
    bin_rx_buf = buf;
    static const uint8_t ready[] = "READY\r\n";
    uint8_t started = CDC_SendAndWait(ready, sizeof(ready) - 1);
    uint32_t start = HAL_GetTick();
    while (started && rxState == RX_PENDING && bin_rx_buf &&
           HAL_GetTick() - start < timeout_ms) {
        KickTheDog();
    }
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    uint8_t ok = started && bin_rx_buf && rxState == RX_COMPLETE && bin_rx_received == len;
    ResetReceiver();
    __set_PRIMASK(mask);
    return ok;
}

const char *CDC_TakeCommand(void)
{
    if (!cmdReady) return NULL;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    const char *line = NULL;
    /* USB reset may have cleared cmdReady since the first test. */
    if (cmdReady) {
        line = lines[activeLine];
        activeLine ^= 1U;
        cmdLen = 0;
        cmdReady = 0;
    }
    __set_PRIMASK(mask);
    return line;
}

uint8_t CDC_TxIdle(void)
{
    USBD_CDC_HandleTypeDef *cdc = hUsbDeviceHS.pClassData;
    return cdc != NULL && cdc->TxState == 0;
}
/* USER CODE END PRIVATE_FUNCTIONS_IMPLEMENTATION */

/**
  * @}
  */

/**
  * @}
  */
