cmake_minimum_required(VERSION 3.16)
project(ValkyriumBoot NONE)

set(CXXFLAGS -target i386-elf -ffreestanding -fno-exceptions -fno-rtti -mno-sse -mno-sse2 -mno-mmx -O2)

set(BOOT_ASM   ${CMAKE_SOURCE_DIR}/src/boot/boot.asm)
set(STAGE2_ASM ${CMAKE_SOURCE_DIR}/src/boot/stage2.asm)
set(LINKER_LD  ${CMAKE_SOURCE_DIR}/linker.ld)

set(CPP_SOURCES
    ${CMAKE_SOURCE_DIR}/src/kernel/gfx.cpp
    ${CMAKE_SOURCE_DIR}/src/kernel/math.cpp
    ${CMAKE_SOURCE_DIR}/src/kernel/timer.cpp
    ${CMAKE_SOURCE_DIR}/src/kernel/input.cpp
    ${CMAKE_SOURCE_DIR}/src/demo/font.cpp
    ${CMAKE_SOURCE_DIR}/src/demo/morph3d.cpp
    ${CMAKE_SOURCE_DIR}/src/demo/plasma.cpp
    ${CMAKE_SOURCE_DIR}/src/demo/fractal.cpp
    ${CMAKE_SOURCE_DIR}/src/demo/cube3d.cpp
    ${CMAKE_SOURCE_DIR}/src/kernel/kernel.cpp
)

set(BOOT_BIN   ${CMAKE_BINARY_DIR}/boot.bin)
set(STAGE2_OBJ ${CMAKE_BINARY_DIR}/stage2.o)
set(STAGE2_BIN ${CMAKE_BINARY_DIR}/stage2.bin)
set(DISK_IMG   ${CMAKE_BINARY_DIR}/disk.img)
set(VMDK_OUT   ${CMAKE_BINARY_DIR}/valkyrium.vmdk)

add_custom_command(
    OUTPUT ${BOOT_BIN}
    COMMAND nasm -f bin ${BOOT_ASM} -o ${BOOT_BIN}
    DEPENDS ${BOOT_ASM}
    COMMENT "Assembling Stage 1 MBR (boot.asm)"
)

add_custom_command(
    OUTPUT ${STAGE2_OBJ}
    COMMAND nasm -f elf32 ${STAGE2_ASM} -o ${STAGE2_OBJ}
    DEPENDS ${STAGE2_ASM}
    COMMENT "Assembling Stage 2 ELF32 (stage2.asm)"
)

set(CPP_OBJS "")
foreach(SRC ${CPP_SOURCES})
    get_filename_component(NAME ${SRC} NAME_WE)
    set(OBJ ${CMAKE_BINARY_DIR}/${NAME}.o)
    add_custom_command(
        OUTPUT ${OBJ}
        COMMAND clang++ ${CXXFLAGS} -c ${SRC} -o ${OBJ}
        DEPENDS ${SRC}
        COMMENT "Compiling ${NAME}.cpp"
    )
    list(APPEND CPP_OBJS ${OBJ})
endforeach()

add_custom_command(
    OUTPUT ${STAGE2_BIN}
    COMMAND ld.lld -T ${LINKER_LD} --oformat binary ${STAGE2_OBJ} ${CPP_OBJS} -o ${STAGE2_BIN}
    DEPENDS ${LINKER_LD} ${STAGE2_OBJ} ${CPP_OBJS}
    COMMENT "Linking Stage 2 Binary"
)

add_custom_command(
    OUTPUT ${VMDK_OUT}
    COMMAND dd if=/dev/zero of=${DISK_IMG} bs=512 count=2880 status=none
    COMMAND dd if=${BOOT_BIN} of=${DISK_IMG} conv=notrunc status=none
    COMMAND dd if=${STAGE2_BIN} of=${DISK_IMG} bs=512 seek=1 conv=notrunc status=none
    COMMAND qemu-img convert -f raw -O vmdk ${DISK_IMG} ${VMDK_OUT}
    DEPENDS ${BOOT_BIN} ${STAGE2_BIN}
    COMMENT "Building VMware disk: ${VMDK_OUT}"
)

add_custom_target(image ALL DEPENDS ${VMDK_OUT})

add_custom_target(vmware
    COMMAND ${CMAKE_SOURCE_DIR}/scripts/deploy_vmware.sh ${VMDK_OUT}
    DEPENDS ${VMDK_OUT}
    USES_TERMINAL
)

add_custom_target(qemu
    COMMAND qemu-system-x86_64 -drive format=raw,file=${DISK_IMG}
    DEPENDS ${DISK_IMG}
    USES_TERMINAL
)

set(MBR_HEADER_OUT ${CMAKE_BINARY_DIR}/mbr.h)
add_custom_target(mbr_header
    COMMAND ${CMAKE_SOURCE_DIR}/scripts/gen_mbr_header.sh ${DISK_IMG} ${STAGE2_BIN} ${MBR_HEADER_OUT}
    DEPENDS ${DISK_IMG} ${STAGE2_BIN}
    USES_TERMINAL
)
