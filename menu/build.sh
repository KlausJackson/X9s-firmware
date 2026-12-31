#!/bin/sh
# Run inside the x9s-mips image: sh build.sh SDK_DIR OUT_DIR   (SDK_DIR = atj2273sdk/sdk)
set -e
S=$1; O=$2; P=$S/psp_rel; C=$S/case; T=mipsel-linux-gnu-; L=$P/lib; mkdir -p $O
F="-O2 -G0 -Wall -Wno-unknown-pragmas -fsigned-char -EL -mips32r2 -mtune=24kec -msoft-float -mno-abicalls -fno-pic -fno-stack-protector -fcommon -ffreestanding -fno-builtin -fno-asynchronous-unwind-tables"
for f in core backup x9s_main; do ${T}gcc $F -DGUI_FONT_TTF -I$P/include -I$P/include/libc -I$C/include -c $f.c -o $O/$f.o; done
R="$L/libcrt/crti.o $L/libcrt/crtbegin.o $L/libcrt/crtbegin1.o $L/libcrt/crtend1.o $L/libcrt/crtend.o $L/libcrt/crtn.o"
A="$C/lib/commonui_api.a $C/lib/style_api.a $C/lib/fusion_api.a $C/lib/applib_api.a $L/libcom.a $R $L/ime_api.a $L/mlang_api.a $L/mnavi_api.a $L/plist_api.a $L/sqlite_api.a $L/libc_sys_api.a $L/libc_fs_api.a $L/libc/libc_sysindep.a $L/gui_api.a $L/mmm_api.a $L/transimage.a $L/apconfig_api.a $L/syscall_api.a $L/kmodule_api.a"
# stock apps have exactly two LOAD segments packed close together: drop the sections that add header entries
tr -d '\r' < $P/include/xn/exe.xn | awk '{print} /^SECTIONS/{s=1} s==1&&/^\{/{print "\t/DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.comment) *(.gnu.attributes) *(.note*) *(.debug*) *(.eh_frame) }"; s=2}' | sed 's/^\t \*(\.text)/\t *(.text .text.*)/' > $O/app.ld
${T}ld -EL -G 0 -n -z max-page-size=16 -T $O/app.ld --section-start .init=0x67800000 $O/core.o $O/backup.o $O/x9s_main.o $A -o $O/ebook.app -Map $O/menu.map
${T}readelf -hlS $O/ebook.app
