/*
 * ENET Layer
 * Protocol layer for receiving, transmitting and building ethernet frames.
 * Practica1: Sandra Marlene Cobian Aquino
 */

#include "include/enet_layer.h"

/* Buffer descriptors and data */
enet_rx_bd_struct_t g_rxBuffDescrip[ENET_RXBD_NUM] __attribute__((aligned(ENET_BUFF_ALIGNMENT)));
enet_tx_bd_struct_t g_txBuffDescrip[ENET_TXBD_NUM] __attribute__((aligned(ENET_BUFF_ALIGNMENT)));

uint8_t g_rxDataBuff[ENET_RXBD_NUM][SDK_SIZEALIGN(ENET_RXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT)] __attribute__((aligned(APP_ENET_BUFF_ALIGNMENT)));
uint8_t g_txDataBuff[ENET_TXBD_NUM][SDK_SIZEALIGN(ENET_TXBUFF_SIZE, APP_ENET_BUFF_ALIGNMENT)] __attribute__((aligned(APP_ENET_BUFF_ALIGNMENT)));

enet_handle_t g_handle;
uint8_t g_frame[ENET_DATA_LENGTH + 14];

uint8_t g_macFrdm[6] = MAC_K64;
uint8_t g_macPC[6] = MAC_PC;

status_t status;
uint32_t length = 0;
bool link = false;
bool autonego = false;
phy_speed_t speed;
phy_duplex_t duplex;
uint32_t testTxNum = 0;
enet_data_error_stats_t eErrStatic;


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






