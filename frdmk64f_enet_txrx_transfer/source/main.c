/*
 * APP Layer
 * Layer for user interaction.
 * Practica1: Sandra Marlene Cobian Aquino
 */

#include "board.h"
#include "fsl_debug_console.h"
#include "include/enet_layer.h"
#include "include/enix_layer.h"
#include "include/enix_cfg.h"
#include "fsl_common.h"

static const uint8_t key[AES_BLOCK_SIZE] = ENIX_AES_KEY;
static const uint8_t iv[AES_BLOCK_SIZE]  = ENIX_AES_IV;

static const char *messages[] = {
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

static const size_t n_messages = sizeof(messages) / sizeof(messages[0]);

static void send_message(const char *msg) {
    ENIX_send((const uint8_t *)msg, (uint32_t)strlen(msg), key, iv);
    PRINTF("Sent AES encrypted message: %s\r\n", msg);
}

static void receive_message(void) {
    uint32_t recvd_len = 0;
    uint8_t *reply = NULL;

    // blocking and keep waiting for a reply
    int tries = 0;
    for (int tries = 0; tries < 50 && reply == NULL; tries++) {
    	reply = ENIX_receive(&recvd_len, key, iv);
		if (!reply) {
			SDK_DelayAtLeastUs(100000, SDK_DEVICE_MAXIMUM_CPU_CLOCK_FREQUENCY);
		}
	}

    char *reply_payload = (char *)malloc(recvd_len + 1);
    if (reply_payload) {
        memcpy(reply_payload, reply, recvd_len);
        reply_payload[recvd_len] = '\0';
        PRINTF("Packet arrived (%u bytes): %s\r\n", (unsigned)recvd_len, reply_payload);
        free(reply_payload);
    }
    free(reply);
}


int main(void)
{
	if (ENIX_init() != kStatus_Success) return -1;

    size_t idx = 0;

    while (1)
    {
        PRINTF("\r\nFRDM: Press ENTER for next phrase.\r\n");
        int c;
        do { c = GETCHAR(); } while (c != '\r' && c != '\n');

        // send an encrypted message
        send_message(messages[idx]);
        // receive an encrypted message
		receive_message();
		// next phrase
        idx = (idx + 1) % n_messages;
    }

    return 0;
}
