from scapy.all import sniff, Ether, Raw
from Crypto.Cipher import AES

key = b"My16byteKey00000"
iv = b"My16byteIV000000"

def decrypt_payload(encrypted_payload):
    cipher = AES.new(key, AES.MODE_CBC, iv)
    decrypted = cipher.decrypt(encrypted_payload)
    # Remove zero padding (C code pads with zeros)
    return decrypted.rstrip(b'\x00')

def handle_packet(packet):
    print(packet.summary())
    if packet.src == "d4:be:d9:45:22:60" and packet.dst == "3c:7c:3f:1c:18:94":
        if Raw in packet:
            encrypted_payload = bytes(packet[Raw].load)
            print(f"Payload crudo: {encrypted_payload.hex()}")
            print(f"Tamaño del payload recibido: {len(encrypted_payload)} bytes")
            decrypted = decrypt_payload(encrypted_payload)
            print(f"Received from {packet.src}: {decrypted}")
        else:
            print("No Raw payload found in packet.")

iface = r"\Device\NPF_{FF48DC07-627D-4AFB-8B4F-8BB4CDBEE65D}"
print("Listening for AES-encrypted packets...")
sniff(iface=iface, prn=handle_packet, store=0)