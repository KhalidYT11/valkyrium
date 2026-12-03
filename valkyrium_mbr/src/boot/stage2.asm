section .text.boot
[BITS 16]
extern kmain
extern __bss_start
extern __bss_end

global _start
_start:
    cli
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7000
    sti

    ; 1. Print "loading stage 2 " and animate 7 dots progressively
    mov si, msg_s2
    call print_bios

    mov cx, 7
.dot_loop:
    push cx
    mov ah, 0x0E
    mov al, '.'
    xor bx, bx
    int 0x10
    ; Delay ~250ms per dot (7 * 250ms = ~1.75s)
    mov ah, 0x86
    mov cx, 0x0003
    mov dx, 0xD090
    int 0x15
    pop cx
    loop .dot_loop

    mov si, msg_s2_done
    call print_bios

    ; Brief 250ms pause so "done" is clearly visible before switching to VESA graphics
    mov ah, 0x86
    mov cx, 0x0003
    mov dx, 0xD090
    int 0x15

    ; 2. Query VBE Controller Info into 0x4000
    mov dword [0x4000], 'VBE2'
    mov ax, 0x4F00
    mov di, 0x4000
    int 0x10
    cmp ax, 0x004F
    jne .fallback_vga

    mov si, [0x400E]
    mov fs, [0x4010]

.find_mode:
    mov cx, [fs:si]
    cmp cx, 0xFFFF
    je .fallback_vga
    add si, 2

    push si
    push fs
    mov ax, 0x4F01
    mov di, 0x5000
    int 0x10
    pop fs
    pop si
    cmp ax, 0x004F
    jne .find_mode

    test word [0x5000], 0x0080
    jz .find_mode
    cmp word [0x5012], 640
    jne .find_mode
    cmp word [0x5014], 480
    jne .find_mode

    mov al, [0x5019]
    cmp al, 32
    je .found_mode
    cmp al, 24
    je .found_mode
    jmp .find_mode

.found_mode:
    mov eax, [0x5028]
    test eax, eax
    jz .find_mode
    mov [0x6000], eax
    movzx eax, word [0x5010]
    mov [0x6004], eax
    movzx eax, byte [0x5019]
    mov [0x6008], eax

    mov ax, 0x4F02
    mov bx, cx
    or bx, 0x4000
    int 0x10
    cmp ax, 0x004F
    je .video_ok

.fallback_vga:
    mov dword [0x6000], 0
    mov ax, 0x0013
    int 0x10

.video_ok:
    mov ax, 0x2401
    int 0x15
    jnc .a20_done
    in al, 0x92
    test al, 2
    jnz .a20_done
    or al, 2
    and al, 0xFE
    out 0x92, al
.a20_done:

    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:init_pm

print_bios:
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

msg_s2      db "loading stage 2 ", 0
msg_s2_done db " done", 13, 10, 0

align 8
gdt_start:
    dq 0x0000000000000000
gdt_code:
    dw 0xFFFF, 0x0000
    db 0x00, 10011010b, 11001111b, 0x00
gdt_data:
    dw 0xFFFF, 0x0000
    db 0x00, 10010010b, 11001111b, 0x00
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

[BITS 32]
init_pm:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    call kmain
    jmp $
