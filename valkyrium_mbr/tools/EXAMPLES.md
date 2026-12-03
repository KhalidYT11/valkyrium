# Valkyrium Asset & QR Tools

## 1. Generate a Verified QR Code C++ Header (`gen_qr.py`)
Generates a 31×31 QR matrix (including a 3-module quiet zone) and verifies scannability using OpenCV before writing `src/demo/qr_data.hpp`:

```bash
python3 tools/gen_qr.py "subscribe to zmkadom :D" src/demo/qr_data.hpp
```

### Custom URL or Message Example
```bash
python3 tools/gen_qr.py "https://github.com" src/demo/qr_data.hpp
```

---

## 2. Convert Any Image to Raw `.bin` Texture (`img2bin.py`)
Converts a PNG/JPG image into a `ZIMG` raw binary file (`8-byte header` + pixel data):

### Example A: Convert a 32×32 TrueColor Logo Texture (`rgb32`)
```bash
python3 tools/img2bin.py logo.png logo.bin 32 32 rgb32
```

### Example B: Convert & Verify a QR Code Image (`qr1bit`)
```bash
python3 tools/img2bin.py qr.png qr.bin 64 64 qr1bit
```
