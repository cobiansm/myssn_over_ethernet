/*
 * main.c
 *
 *  Created on: Sep 16, 2025
 *      Author: mar
 */

#include "board.h"
#include "fsl_debug_console.h"
#include "include/enet_layer.h"
#include "include/enix_layer.h"
#include "include/enix_cfg.h"
#include "fsl_common.h"

int main(void)
{

	if (ENIX_init() != kStatus_Success)
	    {
	        return -1;
	    }

    // keys and initialization vector
    static const uint8_t key[AES_BLOCK_SIZE] = ENIX_AES_KEY;
    static const uint8_t iv[AES_BLOCK_SIZE]  = ENIX_AES_IV;

    const char *messages[] = {
        "No todo lo que es oro reluce...",
        "Aún en la oscuridad...",
        "¿Qué es la vida?",
        "No temas a la oscuridad...",
        "Hasta los más pequeños...",
        "No digas que el sol se ha puesto...",
        "El coraje se encuentra...",
        "No todos los tesoros...",
        "Es peligroso...",
        "Un mago nunca llega tarde...",
        "Aún hay esperanza...",
        "El mundo está cambiando...",
        "Las raíces profundas...",
        "No se puede...",
        "Y sobre todo...",
        "De las cenizas, un fuego..."
    };
    const size_t n_messages = sizeof(messages) / sizeof(messages[0]);
    size_t idx = 0;

    while (1)
    {
        PRINTF("\r\nFRDM: presiona Enter para enviar la siguiente frase.\r\n");

        int c;
        do { c = GETCHAR(); } while (c != '\r' && c != '\n');

        // send an encrypted message
        const char *msg = messages[idx];
        ENIX_send((const uint8_t *)msg, (uint32_t)strlen(msg), key, iv);
        PRINTF("Sent AES encrypted message: %s\r\n", msg);

        // receive an encrypted message
        uint32_t out_len = 0;
        uint8_t *plain = NULL;
        const int max_tries = 50;
        for (int try = 0; try < max_tries; try++)
        {
            plain = ENIX_receive(&out_len, key, iv);
            if (plain != NULL) break;
            SDK_DelayAtLeastUs(100000, SDK_DEVICE_MAXIMUM_CPU_CLOCK_FREQUENCY);
        }

        if (plain == NULL)
        {
            PRINTF("No reply received within timeout.\r\n");
        }
        else
        {
            char *s = (char *)malloc(out_len + 1);
            if (s)
            {
                memcpy(s, plain, out_len);
                s[out_len] = '\0';
                PRINTF("Packet arrived (%u bytes): %s\r\n", (unsigned)out_len, s);
                free(s);
            }
            free(plain);
        }

        // next phrase
        idx = (idx + 1) % n_messages;
    }

    return 0;
}
