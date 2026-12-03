#!/usr/bin/env python3
import sys
import struct
from PIL import Image

def check_qr(img_path):
    try:
        import cv2
        detector = cv2.QRCodeDetector()
        img = cv2.imread(img_path)
        data, _, _ = detector.detectAndDecode(img)
        if data:
            print(f"[PASS] QR Code is 100% SCANNABLE! Decoded text: '{data}'")
            return True
        print("[WARN] QR Code could not be decoded. Check quiet zone / contrast.")
        return False
    except Exception as e:
        print(f"[INFO] OpenCV check skipped ({e})")
        return False

def convert_to_bin(img_path, out_bin, width, height, mode="rgb32"):
    im = Image.open(img_path).convert("RGBA")
    resample = Image.NEAREST if mode == "qr1bit" else Image.LANCZOS
    im = im.resize((width, height), resample)

    raw = bytearray()
    raw += b"ZIMG" + struct.pack("<HH", width, height)

    if mode == "qr1bit":
        gray = im.convert("L")
        for y in range(height):
            for x in range(width):
                raw.append(0 if gray.getpixel((x, y)) < 128 else 1)
    else:
        for y in range(height):
            for x in range(width):
                r, g, b, _ = im.getpixel((x, y))
                raw += bytes([b, g, r, 0])

    with open(out_bin, "wb") as f:
        f.write(raw)
    print(f"[OK] Saved {out_bin} ({len(raw)} bytes, {width}x{height}, mode={mode})")

if __name__ == "__main__":
    if len(sys.argv) < 5:
        print("Usage: python3 tools/img2bin.py <input_image> <output.bin> <width> <height> [rgb32|qr1bit]")
        sys.exit(1)

    in_img = sys.argv[1]
    out_bin = sys.argv[2]
    w = int(sys.argv[3])
    h = int(sys.argv[4])
    mode = sys.argv[5] if len(sys.argv) > 5 else "rgb32"

    if mode == "qr1bit":
        check_qr(in_img)
    convert_to_bin(in_img, out_bin, w, h, mode)
