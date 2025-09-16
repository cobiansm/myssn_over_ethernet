from scapy.all import Ether, sendp
from Crypto.Cipher import AES
from Crypto.Util.Padding import pad

pc_eth_mac = "3c:7c:3f:1c:18:94"  # PC MAC
k64_mac = "d4:be:d9:45:22:60"     # K64 MAC
iface = r"\Device\NPF_{FF48DC07-627D-4AFB-8B4F-8BB4CDBEE65D}"  # Adjust to match Ethernet interface

key = b"My16byteKey00000"
iv = b"My16byteIV000000"

payload = b"TEST_WITH_AES"
padded_data = pad(payload, AES.block_size)

cipher = AES.new(key, AES.MODE_CBC, iv)
encrypted_payload = cipher.encrypt(padded_data)

frame = Ether(src=pc_eth_mac, dst=k64_mac) / encrypted_payload
sendp(frame, iface=iface, count=3, verbose=True)