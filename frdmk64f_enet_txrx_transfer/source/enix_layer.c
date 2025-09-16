/*
 * ENIX Layer
 * Layer for encryption and integration of frames.
 * Practica1: Sandra Marlene Cobian Aquino
 */

#include "include/enix_layer.h"
#include "include/enix_cfg.h"

/*******************************************************************************
 * Code
 ******************************************************************************/
/*! @brief Initialization*/
status_t ENIX_init(void)
{
    status_t st = ENET_ProtocolInit();
    if (st != kStatus_Success)
    {
        PRINTF("ENIX_init: ENET initialization failed!\r\n");
        return st;
    }

    PRINTF("ENIX_init: ENET initialized successfully.\r\n");
    return kStatus_Success;
}

/*! @brief EnIx function to send with encryption*/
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

    // encrypt
    struct AES_ctx ctx;
	AES_init_ctx_iv(&ctx, key, iv);
	AES_CBC_encrypt_buffer(&ctx, encrypted_msg, payload_len);

    ENET_BuildFrame(encrypted_msg, payload_len);
    ENET_Send(payload_len + 14U);
    free(encrypted_msg);
}

/*! @brief EnIx function to receive encrypted messages*/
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
