#!/usr/bin/env python3
import sys
import qrcode
import cv2
import numpy as np

text = sys.argv[1] if len(sys.argv) > 1 else "subscribe to zmkadom :D"
out_hpp = sys.argv[2] if len(sys.argv) > 2 else "src/demo/qr_data.hpp"

# Generate exact Version 2 (25x25) QR matrix with Low error correction
qr = qrcode.QRCode(
    version=2,
    error_correction=qrcode.constants.ERROR_CORRECT_L,
    box_size=10,
    border=3,
)
qr.add_data(text)
qr.make(fit=False)

# Verify scannability using OpenCV QRCodeDetector before exporting C++ header
img = qr.make_image(fill_color="black", back_color="white").convert("RGB")
cv_img = np.array(img)
decoded, _, _ = cv2.QRCodeDetector().detectAndDecode(cv_img)

if decoded != text:
    print(f"[ERROR] QR verification failed! Got: '{decoded}'")
    sys.exit(1)

print(f"[PASS] QR Code is 100% SCANNABLE! Verified text: '{decoded}'")

matrix = qr.get_matrix() # 31x31 including 3-module quiet zone on every side
size = len(matrix)

with open(out_hpp, "w") as f:
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(f"// Auto-generated & OpenCV-verified {size}x{size} QR matrix for: \"{text}\"\n")
    f.write(f"constexpr int QR_GRID_SIZE = {size};\n")
    f.write(f"static const uint32_t QR_MATRIX[{size}] = {{\n")
    for row in matrix:
        bits = 0
        for col_idx, val in enumerate(row):
            if val:
                bits |= (1 << (size - 1 - col_idx))
        f.write(f"    0x{bits:08X}u,\n")
    f.write("};\n")

print(f"[OK] Wrote verified {size}x{size} C++ header -> {out_hpp}")
