#!/usr/bin/env python3
import struct
from PIL import Image
from argparse import ArgumentParser

def build_args():
    args = ArgumentParser()
    args.add_argument('--input', type=str)
    args.add_argument('--output', type=str)
    args.add_argument('--target', help='The device target filename', type=str, required=True)
    args.add_argument('--invert_color', action='store_true')
    return args

def dump_indexed4(bin_path, png_path):
    data = open(bin_path, "rb").read()
    hdr, = struct.unpack("<I", data[:4])
    w, h = (hdr >> 10) & 0x7FF, (hdr >> 21) & 0x7FF
    pal_raw = data[4 : 4 + 64]
    palette = []
    for i in range(16):
        b, g, r, _a = pal_raw[i * 4 : i * 4 + 4]
        palette.append((r, g, b))
    im = Image.new("RGB", (w, h))
    px = im.load()
    idx_data = data[4 + 64 :]
    for i, byte in enumerate(idx_data):
        x0 = (i * 2) % w
        y0 = (i * 2) // w
        px[x0, y0] = palette[(byte >> 4) & 0x0F]
        px[x0 + 1, y0] = palette[byte & 0x0F]
    im.save(png_path)
    print(f"Saved {png_path} ({w}x{h})")
    return

def dump_lvgl_bin(bin_path, png_path, swap16=False):
    data = open(bin_path, "rb").read()
    (hdr,) = struct.unpack("<I", data[:4])
    cf = hdr & 0x1F
    w = (hdr >> 10) & 0x7FF
    h = (hdr >> 21) & 0x7FF
    payload = data[4:]
    print(f"{bin_path}: cf={cf}, {w}x{h}, payload={len(payload)} bytes")

    if cf in (7, 8, 9, 10):
        bpp = {7: 1, 8: 2, 9: 4, 10: 8}[cf]
        n_colors = 1 << bpp
        pal_size = n_colors * 4
        palette = [
            (payload[i * 4 + 2], payload[i * 4 + 1], payload[i * 4], payload[i * 4 + 3])
            for i in range(n_colors)
        ]
        pix = payload[pal_size:]
        stride = (w * bpp + 7) // 8
        mask = (1 << bpp) - 1
        im = Image.new("RGBA", (w, h))
        px = im.load()
        for y in range(h):
            row = pix[y * stride : (y + 1) * stride]
            for x in range(w):
                bit_pos = x * bpp
                byte = row[bit_pos // 8]
                shift = 8 - bpp - (bit_pos % 8)
                px[x, y] = palette[(byte >> shift) & mask]
        im.save(png_path)
        return

    if cf in (4, 5):
        step = 2 if cf == 4 else 3
        fmt = ">H" if swap16 else "<H"
        im = Image.new("RGBA", (w, h))
        px = im.load()
        for idx in range(w * h):
            off = idx * step
            (c,) = struct.unpack(fmt, payload[off : off + 2])
            r = ((c >> 11) & 0x1F) * 255 // 31
            g = ((c >> 5) & 0x3F) * 255 // 63
            b = (c & 0x1F) * 255 // 31
            a = payload[off + 2] if cf == 5 else 255
            px[idx % w, idx // w] = (r, g, b, a)
        im.save(png_path)
        return

    raise ValueError(f"Unsupported LVGL color format cf={cf}")

def write_indexed4(src_path, dst_path, w=128, h=128, dither=True, resize=False, invert_color=False):
    if resize:
        rgb = Image.open(src_path).convert("RGBA").resize((w, h), Image.Resampling.LANCZOS)
    else:
        rgb = Image.open(src_path).convert("RGBA")
    CF_TRUE_COLOR_ALPHA = 5
    w, h = rgb.size
    out = bytearray(struct.pack("<I", CF_TRUE_COLOR_ALPHA | (w << 10) | (h << 21)))
    swap16=invert_color

    fmt = ">H" if swap16 else "<H"
    for r, g, b, a in rgb.getdata():
        rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        out += struct.pack(fmt, rgb565)
        out.append(a)

    with open(dst_path, "wb") as f:
        f.write(out)
    print(f"Wrote {dst_path}: {len(out)} bytes (expected 8260)")
    return

#write_indexed4("my_bg.png", "spiffs_image/bg.bin")
#write_indexed4("my_bg_bot.png", "spiffs_image/bg_bot.bin")

def main():
    args = build_args().parse_args()
    if args.output:
        #dump_indexed4(args.target, args.output)
        dump_lvgl_bin(args.target, args.output)
        return 0
    elif args.input:
        invert = args.invert_color
        write_indexed4(args.input, args.target, invert_color=invert)
        return 0
    else:
        print("Need an input to read or output to write the target")
    return 1

if __name__ == '__main__':
    exit(main() or 0)