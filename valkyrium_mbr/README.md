# Valkyrium Bare-Metal Demoscene & MBR

A freestanding x86 bare-metal demoscene bootloader written in NASM Assembly and C++ (`640×480` VESA TrueColor).

## Features
- **Stage 1 & Stage 2 Bootloader:** Custom 512-byte MBR (`boot.asm`) and 32-bit Protected Mode loader (`stage2.asm`) with progressive BIOS loading animation.
- **Custom Vector Font & Marquee:** Opposite-RGB scrolling banner and 120-second progress countdown.
- **Stage 1 (`120s → 90s`):** True 3D Solid RGB Morphing Geometry (`Cube ↔ Ball ↔ Cylinder ↔ Donut`).
- **Stage 2 (`90s → 60s`):** Interactive 4-Mode RGB Plasma (`WASD` move, `Arrows` rotate/zoom, `H` live hex seed editor, `R` randomize).
- **Stage 3 (`60s → 0s`):** 60-Second Infinite Deep-Zoom 6-Set Fractal Explorer (`Esc` menu, `1–6` sets, `16.48` fixed-point zoom).
- **Finale (`0s`):** Wake-up `"NO SIGNAL"` sequence into a 3D Raycaster Cube Explorer featuring a verified scannable QR code (`tools/gen_qr.py`), liquid-melting `zmkadom` cube, and animated plasma cubes.

## Dependencies (Ubuntu / Debian)
```bash
sudo apt update && sudo apt install -y cmake nasm clang lld qemu-system-x86 python3-qrcode python3-opencv python3-pil
```

## Build & Run
```bash
cmake -B build
cmake --build build --target qemu       # Build and run in QEMU
cmake --build build --target mbr_header # Export C++ mbr.h header (STAGE1_MBR + STAGE2_BIN)
```

## Tools & Examples
See [`tools/EXAMPLES.md`](tools/EXAMPLES.md) for examples on generating verified QR code C++ headers (`tools/gen_qr.py`) and converting PNG/JPG images into raw `.bin` textures (`tools/img2bin.py`).
