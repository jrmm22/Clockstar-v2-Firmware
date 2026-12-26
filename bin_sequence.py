import struct

f0, f1, f2 = 81, 32, 0
frame_delays = [10] * 12  # count automatically becomes len(frame_delays) = 16

blob = struct.pack(f">4H{len(frame_delays)}H", f0, f1, f2, len(frame_delays), *frame_delays)
with open("spiffs_image/menu/orko/desc.bin", "wb") as f:
    f.write(blob)

print(f"Wrote {len(blob)} bytes")