"""
Sign the SEGGER build output of mcal_tpl (MCAL + Trampoline) for flashing on the
AXERA M57 Safety Island.

    Output/<config>/Exe/mcal_tbl.bin  ->  Output/<config>/Exe/mcal_tpl_signed.img

Run from anywhere:
    python make_img.py                 # signs Output/Debug/Exe/mcal_tbl.bin
    python make_img.py -c Release      # signs Output/Release/Exe/... instead
    python make_img.py -i X.bin -o Y.img

It uses the SDK's own signing script (build/scripts/imgsign/img_sign.py, read-only)
with the same settings as the SDK Demo makefile "install" target (PLAT=demo_nor_nand):
    img_sign.py -i <bin> -o <signed.img> -prv private.pem -pub public.pem
                -cap 0x0 -pre 0x37000 -flash NOR
  * Keys: SDK RSA-2048 keys from the SDK's package/tools.tar.gz (tools/imgsign/*.pem),
    the copy extracted into D:/Jeoffrey/Segger/trampoline_only/keys (only read here).
  * Capability 0x0: no gzip.
  * No -ddrbin: this image has no DDR part (.ddr_text/.ddr_rodata/.ddr_data are empty).
    The script stops with an error if the .elf ever gets DDR content.

Flash the resulting mcal_tpl_signed.img with AXDL into RTOS_A (and RTOS_B if wanted),
the partitions where the SDK puts Mcal_Demo_signed.img.

Note: BIN_NAME is "mcal_tbl" because that is the name in the project's Post-Link Command.
If you rename the .bin there, change BIN_NAME below too.
"""
import argparse
import os
import subprocess
import sys

sys.dont_write_bytecode = True  # do not create __pycache__ inside the SDK folder

HERE = os.path.dirname(os.path.abspath(__file__))
BIN_NAME = "mcal_tbl"          # .bin / .elf name from the SEGGER project
IMG_NAME = "mcal_tpl_signed"   # signed output name

# SDK signing script (used read-only)
IMGSIGN = (r"C:/Users/C-Flux/Documents/Jeoffrey/Jeoffrey/01.Projects/M57_R1.26.350/02.SDK/"
           r"Axera_M57_SDK_V2.0.1_P2_20260813152444_NO60_fusa/Axera_M57_SDK_V2.0.1_P2_20260813152444/"
           r"package/build/build/scripts/imgsign")
# SDK keys (extracted from the SDK tools.tar.gz into trampoline_only/keys)
KEYS = r"D:/Jeoffrey/Segger/trampoline_only/keys/tools/imgsign"
# Toolchain (only used to check the .elf for DDR sections)
OBJDUMP = (r"C:/Users/C-Flux/Documents/Jeoffrey/Jeoffrey/01.Projects/Packages/"
           r"gcc-linaro-7.5.0-2019.12-i686-mingw32_arm-linux-gnueabi/"
           r"gcc-linaro-7.5.0-2019.12-i686-mingw32_arm-linux-gnueabi/bin/arm-linux-gnueabi-objdump.exe")

PRE_IMG_SIZE = 0x37000   # Demo/makefile PRE_IMG_SIZE
SBL_FLASH = "NOR"        # demo_nor_nand: SBL_FLASH
CAPABILITY = 0x0         # RSA-2048, no gzip


def ddr_sections_size(elf):
    """Total size of .ddr_text/.ddr_rodata/.ddr_data in the .elf (0 if none)."""
    if not os.path.exists(OBJDUMP):
        return 0
    out = subprocess.run([OBJDUMP, "-h", elf], capture_output=True, text=True).stdout
    total = 0
    for line in out.splitlines():
        parts = line.split()
        if len(parts) > 2 and parts[1] in (".ddr_text", ".ddr_rodata", ".ddr_data"):
            total += int(parts[2], 16)
    return total


def main():
    ap = argparse.ArgumentParser(description="Sign %s.bin for flashing" % BIN_NAME)
    ap.add_argument("-c", "--config", default="Debug", help="SEGGER build configuration (default: Debug)")
    ap.add_argument("-i", help="input .bin (default: Output/<config>/Exe/%s.bin)" % BIN_NAME)
    ap.add_argument("-o", help="output .img (default: next to the .bin, %s.img)" % IMG_NAME)
    a = ap.parse_args()

    exe_dir = os.path.join(HERE, "Output", a.config, "Exe")
    bin_path = a.i or os.path.join(exe_dir, BIN_NAME + ".bin")
    img_path = a.o or os.path.join(os.path.dirname(bin_path), IMG_NAME + ".img")
    elf_path = os.path.join(os.path.dirname(bin_path), "mcal_tpl.elf")
    pub = os.path.join(KEYS, "public.pem")
    prv = os.path.join(KEYS, "private.pem")

    for path, what in ((bin_path, "input .bin (build the project in SEGGER first)"),
                       (os.path.join(IMGSIGN, "img_sign.py"), "SDK img_sign.py"),
                       (pub, "public key"), (prv, "private key")):
        if not os.path.exists(path):
            sys.exit("ERROR: %s not found: %s" % (what, path))

    if os.path.getsize(bin_path) == 0:
        sys.exit("ERROR: %s is empty (0 bytes). Check the build (entry symbol _start, vectors_tpl.S)." % bin_path)

    if os.path.exists(elf_path) and ddr_sections_size(elf_path) > 0:
        sys.exit("ERROR: %s has DDR sections. The .bin must then be ERAM_BIN (8-byte padded) + "
                 "EDDR_BIN and signed with -ddrbin; this script does not handle that." % elf_path)

    sys.path.insert(0, IMGSIGN)
    import img_sign

    flash_type, flash_buswidth = img_sign.get_flash_info(SBL_FLASH)
    ok = img_sign.do_img(bin_path, pub, prv, img_path, CAPABILITY, PRE_IMG_SIZE, 0,
                         None, flash_type, flash_buswidth)
    if not ok:
        sys.exit("ERROR: signing failed")

    print("input : %s (%d bytes)" % (bin_path, os.path.getsize(bin_path)))
    print("output: %s (%d bytes)" % (img_path, os.path.getsize(img_path)))
    print("flash=%s x%s, capability=0x%x, pre_img_size=0x%x"
          % (flash_type, flash_buswidth, CAPABILITY, PRE_IMG_SIZE))


if __name__ == "__main__":
    main()
