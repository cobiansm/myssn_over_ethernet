/*
 * Copyright (c) 2015, Freescale Semiconductor, Inc.
 * Copyright 2016-2020 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 * Practica1: Sandra Marlene Cobian Aquino
 */

#include <stdlib.h>
#include "pin_mux.h"
#include "board.h"
#include "fsl_debug_console.h"
#include "fsl_enet.h"
#include "fsl_phy.h"
#if defined(FSL_FEATURE_MEMORY_HAS_ADDRESS_OFFSET) && FSL_FEATURE_MEMORY_HAS_ADDRESS_OFFSET
#include "fsl_memory.h"
#endif
#include "fsl_enet_mdio.h"
#include "fsl_phyksz8081.h"
#include "fsl_common.h"
#include "fsl_sysmpu.h"

#include "aes.h"     // tiny-AES-c
#define AES_BLOCK_SIZE 16U

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/* ENET base address */
#define EXAMPLE_ENET        ENET
#define EXAMPLE_PHY_ADDRESS 0x00U

/* MDIO operations. */
#define EXAMPLE_MDIO_OPS enet_ops
/* PHY operations. */
#define EXAMPLE_PHY_OPS phyksz8081_ops
/* ENET clock frequency. */
#define EXAMPLE_CLOCK_FREQ CLOCK_GetFreq(kCLOCK_CoreSysClk)
#define ENET_RXBD_NUM          (4)
#define ENET_TXBD_NUM          (4)
#define ENET_RXBUFF_SIZE       (ENET_FRAME_MAX_FRAMELEN)
#define ENET_TXBUFF_SIZE       (ENET_FRAME_MAX_FRAMELEN)
#define ENET_DATA_LENGTH       (1000)
#define ENET_TRANSMIT_DATA_NUM (20)
#ifndef APP_ENET_BUFF_ALIGNMENT
#define APP_ENET_BUFF_ALIGNMENT ENET_BUFF_ALIGNMENT
#endif
#ifndef PHY_AUTONEGO_TIMEOUT_COUNT
#define PHY_AUTONEGO_TIMEOUT_COUNT (100000)
#endif
#ifndef PHY_STABILITY_DELAY_US
#define PHY_STABILITY_DELAY_US (0U)
#endif

/* @TEST_ANCHOR */

#ifndef MAC_K64
#define MAC_K64 {0xd4, 0xbe, 0xd9, 0x45, 0x22, 0x60}
#endif
#ifndef MAC_PC
#define MAC_PC {0x3c, 0x7c, 0x3f, 0x1c, 0x18, 0x94}
#endif

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
/*! @brief Build an Ethernet frame */
void ENET_BuildFrame(const uint8_t *payload, uint32_t payload_len);
/*! @brief Initialize protocol */
status_t ENET_ProtocolInit(void);
/*! @brief Receive an Ethernet frame */
uint8_t *ENET_Receive(uint32_t *frame_len);
/*! @brief Send an Ethernet message */
status_t ENET_Send(uint32_t frame_len);
/*! @brief Send an EnIx message */
void ENIX_send(const uint8_t *message, uint32_t len, const uint8_t *key, const uint8_t *iv);
/*! @brief Receive an EnIx message */
uint8_t *ENIX_receive(uint32_t *out_len, const uint8_t *key, const uint8_t *iv);

/*******************************************************************************
 * Variables
 ******************************************************************************/
/*! @brief Buffer descriptors should be in non-cacheable region and should be align to "ENET_BUFF_ALIGNMENT". */
AT_NONCACHEABLE_SECTION_ALIGN(enet_rx_bd_struct_t g_rxBuffDescrip[ENET_RXBD_NUM], ENET_BUFF_ALIGNMENT);
AT_NONCACHEABLE_SECTION_ALIGN(enet_tx_bd_struct_t g_txBuffDescrip[ENET_TXBD_NUM], ENET_BUFF_ALIGNMENT);
/*! @brief The data buffers can be in cacheable region or in non-cacheable region.
 * If use cacheable region, the alignment size should be the maximum size of "CACHE LINE SIZE" and "ENET_BUFF_ALIGNMENT"
 * If use non-cache region, the alignment size is the "ENET_BUFF_ALIGNMENT".
 */
SDK_ALIGN(uint8_t g_rxDataBuff[ENET_RXBD_NUM][SDK_SIZEALIGN(ENET_RXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT)],
          APP_ENET_BUFF_ALIGNMENT);
SDK_ALIGN(uint8_t g_txDataBuff[ENET_TXBD_NUM][SDK_SIZEALIGN(ENET_TXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT)],
          APP_ENET_BUFF_ALIGNMENT);

enet_handle_t g_handle;
uint8_t g_frame[ENET_DATA_LENGTH + 14];

/*! @brief The MAC address for ENET device. */
uint8_t g_macFrdm[6] = MAC_K64;
uint8_t g_macPC[6] = MAC_PC;

/*! @brief Changed to global for API. */
status_t status;
uint32_t length = 0;
bool link = false;
bool autonego = false;
phy_speed_t speed;
phy_duplex_t duplex;
uint32_t testTxNum = 0;
enet_data_error_stats_t eErrStatic;

/*! @brief Enet PHY and MDIO interface handler. */
static mdio_handle_t mdioHandle = {.ops = &EXAMPLE_MDIO_OPS};
static phy_handle_t phyHandle   = {.phyAddr = EXAMPLE_PHY_ADDRESS, .mdioHandle = &mdioHandle, .ops = &EXAMPLE_PHY_OPS};

/*******************************************************************************
 * Code
 ******************************************************************************/
/*! @brief Build Frame for transmit. */
void ENET_BuildFrame(const uint8_t *payload, uint32_t payload_len)
{
    memcpy(&g_frame[0], g_macPC, 6U);

    memcpy(&g_frame[6], g_macFrdm, 6U);

    g_frame[12] = 0x88;
	g_frame[13] = 0xB5;

    memcpy(&g_frame[14], payload, payload_len);
}

/*! @brief Initialization function */
status_t ENET_ProtocolInit(void)
{
    enet_config_t config;
    phy_config_t phyConfig = {0};
    volatile uint32_t count = 0;

    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();
    SYSMPU_Enable(SYSMPU, false);

    PRINTF("\r\nENET example start.\r\n");

    enet_buffer_config_t buffConfig[] = { {
        ENET_RXBD_NUM,
        ENET_TXBD_NUM,
        SDK_SIZEALIGN(ENET_RXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT),
        SDK_SIZEALIGN(ENET_TXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT),
        &g_rxBuffDescrip[0],
        &g_txBuffDescrip[0],
        &g_rxDataBuff[0][0],
        &g_txDataBuff[0][0],
        true,
        true,
        NULL,
    } };

    ENET_GetDefaultConfig(&config);

#ifdef EXAMPLE_PHY_INTERFACE_RGMII
    config.miiMode = kENET_RgmiiMode;
#else
    config.miiMode = kENET_RmiiMode;
#endif

    phyConfig.phyAddr               = EXAMPLE_PHY_ADDRESS;
    phyConfig.autoNeg               = true;
    mdioHandle.resource.base        = EXAMPLE_ENET;
    mdioHandle.resource.csrClock_Hz = EXAMPLE_CLOCK_FREQ;

    PRINTF("Wait for PHY init...\r\n");
    do
    {
        status = PHY_Init(&phyHandle, &phyConfig);
        if (status == kStatus_Success)
        {
            PRINTF("Wait for PHY link up...\r\n");
            count = PHY_AUTONEGO_TIMEOUT_COUNT;
            do
            {
                PHY_GetAutoNegotiationStatus(&phyHandle, &autonego);
                PHY_GetLinkStatus(&phyHandle, &link);
                if (autonego && link)
                {
                    break;
                }
            } while (--count);
            if (!autonego)
            {
                PRINTF("PHY Auto-negotiation failed. Please check the cable connection and link partner setting.\r\n");
            }
        }
    } while (!(link && autonego));

#if PHY_STABILITY_DELAY_US
    SDK_DelayAtLeastUs(PHY_STABILITY_DELAY_US, SDK_DEVICE_MAXIMUM_CPU_CLOCK_FREQUENCY);
#endif

    PHY_GetLinkSpeedDuplex(&phyHandle, &speed, &duplex);
    config.miiSpeed  = (enet_mii_speed_t)speed;
    config.miiDuplex = (enet_mii_duplex_t)duplex;

    ENET_Init(EXAMPLE_ENET, &g_handle, &config, &buffConfig[0], &g_macFrdm[0], EXAMPLE_CLOCK_FREQ);
    ENET_ActiveRead(EXAMPLE_ENET);

    return status;
}


/*! @brief Receive frame function, only from PC MAC Address */
uint8_t *ENET_Receive(uint32_t *frame_len)
{
    status_t status = ENET_GetRxFrameSize(&g_handle, &length, 0);

    if (length != 0)
    {
        uint8_t *data = (uint8_t *)malloc(length);
        status        = ENET_ReadFrame(EXAMPLE_ENET, &g_handle, data, length, 0, NULL);
        if (status == kStatus_Success)
        {
        	bool approvedMac = true;
			for (int i = 0; i < 6; i++)
			{
				if (data [i] != g_macFrdm[i])
				{
					approvedMac = false;
					break;
				}
			}
			if (approvedMac)
			{
				PRINTF(" A frame received. the length %d ", length);
				PRINTF(" Dest Address %02x:%02x:%02x:%02x:%02x:%02x Src Address %02x:%02x:%02x:%02x:%02x:%02x \r\n",
						data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7], data[8], data[9], data[10], data[11]);
				*frame_len = length;
				return data;
			}
        }
        free(data);
        *frame_len = 0;
        return NULL;
    }
    else if (status == kStatus_ENET_RxFrameError)
    {
        ENET_GetRxErrBeforeReadFrame(&g_handle, &eErrStatic, 0);
        ENET_ReadFrame(EXAMPLE_ENET, &g_handle, NULL, 0, 0, NULL);
        *frame_len = 0;
        return NULL;
    }
    *frame_len = 0;
    return NULL;
}

/*! @brief Receive frame function, only to PC MAC Address */
status_t ENET_Send(uint32_t frame_len)
{
	if (kStatus_Success == PHY_GetLinkStatus(&phyHandle, &link))
	{
		if (link)
		{
			testTxNum++;
			if (kStatus_Success == ENET_SendFrame(EXAMPLE_ENET, &g_handle, &g_frame[0],
													frame_len, 0, false, NULL))
			{
				PRINTF("The %d frame transmitted success!\r\n", testTxNum);
			}
			else
			{
				PRINTF(" \r\nTransmit frame failed!\r\n");
				return kStatus_Fail;
			}
		}
	}
	return kStatus_Fail;
}

/*! @brief Testing EnIx layer to send with encryption*/
void ENIX_send(const uint8_t *message, uint32_t len,
                    const uint8_t *key, const uint8_t *iv)
{
	uint32_t padding_len = ((len + AES_BLOCK_SIZE - 1) / AES_BLOCK_SIZE) * AES_BLOCK_SIZE;
	uint32_t payload_len = padding_len;
	if (payload_len < 46U) {
		payload_len = 46U;
	}
	if (payload_len % AES_BLOCK_SIZE) {
		payload_len = ((payload_len / AES_BLOCK_SIZE) + 1U) * AES_BLOCK_SIZE;
	}

	uint8_t *encrypted_msg = (uint8_t *)malloc(payload_len);

	memset(encrypted_msg, 0, payload_len);
	memcpy(encrypted_msg, message, len);

    // Encrypt
    struct AES_ctx ctx;
	AES_init_ctx_iv(&ctx, key, iv);
	AES_CBC_encrypt_buffer(&ctx, encrypted_msg, payload_len);

    ENET_BuildFrame(encrypted_msg, payload_len);
    ENET_Send(payload_len + 14U);
    free(encrypted_msg);
}

/*! @brief Testing EnIx layer to receive encrypted messages*/
uint8_t *ENIX_receive(uint32_t *out_len, const uint8_t *key, const uint8_t *iv)
{
    uint32_t frame_len = 0;
    uint8_t *frame = ENET_Receive(&frame_len);
    if (!frame || frame_len <= 14) {
        *out_len = 0;
        return NULL;
    }

    // strip Ethernet header
    uint32_t payload_len = frame_len - 14;
    uint8_t *payload_enc = (uint8_t *)malloc(payload_len);
    if (!payload_enc) {
        free(frame);
        *out_len = 0;
        return NULL;
    }
    memcpy(payload_enc, frame + 14, payload_len);
    free(frame);

    // decrypt
    struct AES_ctx ctx;
    AES_init_ctx_iv(&ctx, key, iv);
    AES_CBC_decrypt_buffer(&ctx, payload_enc, payload_len);

    // remove padding
    uint32_t orig_len = payload_len;
    while (orig_len > 0 && payload_enc[orig_len - 1] == 0) {
        orig_len--;
    }

    *out_len = orig_len;
    return payload_enc;
}

/*! @brief Testing main to send encrypted messages */
int main(void)
{
    status_t st = ENET_ProtocolInit();
    if (st != kStatus_Success) {
        PRINTF("ENET initialization failed!\r\n");
        return -1;
    }

    PRINTF("FRDM ready.\r\n");

    // 2AES key and IV
    const uint8_t key[16] = "My16byteKey00000";
    const uint8_t iv[16]  = "My16byteIV000000";

    while (1)
    {
        uint32_t rxLen = 0;
        uint8_t *rxPayload = ENIX_receive(&rxLen, key, iv);

        if (rxPayload != NULL)
        {
            PRINTF("Received decrypted payload (%d bytes): ", rxLen);
            for (uint32_t i = 0; i < rxLen; i++)
                PRINTF("%c", rxPayload[i]);
            PRINTF("\r\n");
            free(rxPayload);
        }

        // delay
        SDK_DelayAtLeastUs(1000000U, SDK_DEVICE_MAXIMUM_CPU_CLOCK_FREQUENCY);
    }
}



