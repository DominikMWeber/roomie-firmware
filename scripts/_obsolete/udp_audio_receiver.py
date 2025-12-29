import socket
import numpy as np
import sounddevice as sd

# === Configuration ===
UDP_IP = "0.0.0.0"
UDP_PORT = 4210
SAMPLE_RATE = 8000
CHANNELS = 1  # Mono
BUFFER_SIZE = 1024

# === Setup UDP Socket ===
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((UDP_IP, UDP_PORT))


print(f"Listening for UDP packets on port {UDP_PORT}...")

# === Setup Audio Stream ===
stream = sd.OutputStream(
    samplerate=SAMPLE_RATE, channels=CHANNELS, dtype="int16", latency="low"
)
stream.start()

print("Audio playback started!")

try:
    while True:
        data, addr = sock.recvfrom(BUFFER_SIZE)  # Receive UDP packet
        if data:
            audio_array = np.frombuffer(
                data, dtype=np.int16
            )  # Convert bytes to int16 array
            stream.write(audio_array)  # Play to speakers
except KeyboardInterrupt:
    print("Exiting gracefully...")
finally:
    stream.stop()
    stream.close()
    sock.close()
