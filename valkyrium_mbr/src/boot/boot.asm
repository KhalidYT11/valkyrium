[BITS 16]
[ORG 0x7C00]

start:
    cli
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    mov [boot_drive], dl
    sti

    mov ax, 0x0003
    int 0x10

    mov si, msg_s1
    call print_str

    ; Animate 5 dots progressively
    mov cx, 5
    call print_dots

    ; Load Stage 2 via LBA Extended Read (INT 13h AH=42h)
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jnc .load_ok

    ; CHS Fallback
    xor ax, ax
    mov dl, [boot_drive]
    int 0x13
    mov ax, 0x0280
    mov cx, 0x0002
    xor dh, dh
    mov dl, [boot_drive]
    xor bx, bx
    mov es, bx
    mov bx, 0x7E00
    int 0x13
    jc .disk_err

.load_ok:
    mov si, msg_done
    call print_str
    jmp 0x0000:0x7E00

.disk_err:
    mov si, msg_err
    call print_str
    cli
    hlt

print_dots:
.dot_loop:
    push cx
    mov ah, 0x0E
    mov al, '.'
    xor bx, bx
    int 0x10
    ; Delay ~120ms per dot (0x0001D4C0 us)
    mov ah, 0x86
    mov cx, 0x0001
    mov dx, 0xD4C0
    int 0x15
    pop cx
    loop .dot_loop
    ret

print_str:
    mov ah, 0x0E
    xor bx, bx
.loop:
    lodsb
    test al, al
    jz .done
    int 0x10
    jmp .loop
.done:
    ret

boot_drive db 0
msg_s1     db "valkyrium mbr stage 1 ", 0
msg_done   db " done", 13, 10, 0
msg_err    db " error", 13, 10, 0

align 4
dap:
    db 0x10
    db 0x00
    dw 128
    dw 0x7E00
    dw 0x0000
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
