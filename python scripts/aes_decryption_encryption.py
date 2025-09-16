from scapy.all import *
from Crypto.Cipher import AES
import zlib
import sys, signal

pc_eth_mac = "3c:7c:3f:1c:18:94"
frdm_eth_mac = "d4:be:d9:45:22:60"
aes_key = b"My16byteKey00000"
aes_iv = b"My16byteIV000000"

messages_and_replies = { "No todo lo que es oro reluce...": "...Ni todos los que vagan están perdidos.",
                         "Aún en la oscuridad...":"...brilla una luz.",
                         "¿Qué es la vida?":"Nada más que un breve caminar a la luz del sol.",
                         "No temas a la oscuridad...":"...pues en ella se esconden las estrellas.",
                         "Hasta los más pequeños...":"...pueden cambiar el curso del futuro.",
                         "No digas que el sol se ha puesto...":"...si aún te queda la luna.",
                         "El coraje se encuentra...":"...en los lugares más inesperados.",
                         "No todos los tesoros...":"...son oro y plata.",
                         "Es peligroso...":"...cruzar tu puerta.",
                         "Un mago nunca llega tarde...":"...ni pronto, Frodo Bolsón. Llega precisamente cuando se lo propone.",
                         "Aún hay esperanza...":"...mientras la Compañía permanezca fiel.",
                         "El mundo está cambiando...":"...Siento que algo se avecina.",
                          "Las raíces profundas...":"...no alcanzan las heladas.",
                         "No se puede...":"...pasar.",
                         "Y sobre todo...":"...cuidado con el Anillo.",
                         "De las cenizas, un fuego...":"...se despertará.",
}

def signal_handler(signal, frame):
    print("\nprogram exiting gracefully")
    sys.exit(0)
signal.signal(signal.SIGINT, signal_handler)

def zero_pad_for_aes_and_min(payload_bytes):
    # zero-pad to AES block multiple
    rem = len(payload_bytes) % AES.block_size
    if rem:
        payload_bytes = payload_bytes + b'\x00' * (AES.block_size - rem)
    # ensure >= 48 bytes so NIC won't add non-block padding (48 is next multiple of 16 >= 46)
    if len(payload_bytes) < 48:
        payload_bytes = payload_bytes + b'\x00' * (48 - len(payload_bytes))
    return payload_bytes

def encrypt_zero_pad(data, key):
    padded = zero_pad_for_aes_and_min(data)
    cipher = AES.new(key, AES.MODE_CBC, aes_iv)
    return cipher.encrypt(padded)

def decrypt_zero_pad(ciphertext, key):
    if len(ciphertext) % AES.block_size != 0:
        raise ValueError("ciphertext length not multiple of AES block size")
    cipher = AES.new(key, AES.MODE_CBC, aes_iv)
    pt = cipher.decrypt(ciphertext)
    # remove trailing zero padding
    return pt.rstrip(b'\x00')

# pick interface that has our PC MAC
for iface_name, iface_info in conf.ifaces.items():
    if getattr(iface_info, "mac", None) == pc_eth_mac:
        conf.iface = iface_name
        break

print("Using interface:", conf.iface)

try:
    while True:
        pkts = sniff(count=1, lfilter=lambda p: getattr(p, "src", "") == frdm_eth_mac)
        if not pkts:
            continue
        pkt = pkts[0]
        print("\n>>> >>> Received packet:")
        print(pkt.summary())

        # extract payload bytes robustly
        if Raw in pkt:
            payload = bytes(pkt[Raw].load)
        elif Dot3 in pkt:
            payload = bytes(pkt[Dot3].payload)
        elif Ether in pkt:
            payload = bytes(pkt[Ether].payload)
        else:
            print("Unsupported packet format")
            continue

        print(f"Payload crudo: {payload.hex()}")
        print(f"Tamaño del payload recibido: {len(payload)} bytes")

        # use only whole AES blocks
        if len(payload) % AES.block_size != 0:
            print("ERROR: recibido con longitud no múltiplo de 16, ignorando paquete")
            continue

        try:
            decrypted = decrypt_zero_pad(payload, aes_key)
        except Exception as e:
            print("Decryption failed:", e)
            continue

        try:
            decrypted_text = decrypted.decode('utf-8', errors='replace')
        except Exception:
            decrypted_text = str(decrypted)
        print("Decrypted data:", decrypted_text)

        if decrypted_text in messages_and_replies:
            reply = messages_and_replies[decrypted_text]
        else:
            reply = "No comprendo"

        reply_bytes = reply.encode('utf-8')
        encrypted_reply = encrypt_zero_pad(reply_bytes, aes_key)
        print(f"Encrypted reply len: {len(encrypted_reply)} bytes")

        # send ciphertext, use EtherType 0x88B5 so FRDM sees Ethernet II
        ether = Ether(dst=frdm_eth_mac, src=pc_eth_mac, type=0x88B5)
        packet = ether / Raw(load=encrypted_reply)
        sendp(packet, iface=conf.iface, verbose=False)
        print("Reply sent")

except KeyboardInterrupt:
    print("Exiting...")