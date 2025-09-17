/*
 * enix_layer.h
 *
 *  Created on: Sep 16, 2025
 *      Author: mar
 */

#ifndef INCLUDE_ENIX_LAYER_H_
#define INCLUDE_ENIX_LAYER_H_

#include <stdint.h>
#include "include/enet_layer.h"
#include "fsl_crc.h"
#include "aes.h"     // tiny-AES-c

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
/*! @brief EnIx Initialization */
status_t ENIX_init(void);
/*! @brief Send an EnIx message */
void ENIX_send(const uint8_t *message, uint32_t len, const uint8_t *key, const uint8_t *iv);
/*! @brief Receive an EnIx message */
uint8_t *ENIX_receive(uint32_t *out_len, const uint8_t *key, const uint8_t *iv);


#endif /* INCLUDE_ENIX_LAYER_H_ */
