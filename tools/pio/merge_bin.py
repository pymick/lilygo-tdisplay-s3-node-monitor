# PlatformIO post-build step: merge bootloader, partition table, boot_app0 and
# the app into one image, factory.bin, which can be flashed at offset 0x0 with
# any tool (esptool, ESP Web Tools, Espressif's Flash Download Tool).
# firmware.bin stays the file for OTA updates.
import os

Import("env")  # noqa: F821  (provided by PlatformIO)


def merge_bin(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    app = os.path.join(build_dir, env.subst("${PROGNAME}.bin"))
    out = os.path.join(build_dir, "factory.bin")

    images = []
    for offset, path in env.get("FLASH_EXTRA_IMAGES", []):  # bootloader, partitions, boot_app0
        images += [offset, env.subst(path)]
    images += [env.subst("$ESP32_APP_OFFSET"), app]

    esptool = os.path.join(env.PioPlatform().get_package_dir("tool-esptoolpy"), "esptool.py")
    cmd = ['"$PYTHONEXE"', f'"{esptool}"', "--chip", env.subst("$BOARD_MCU"), "merge_bin",
           "-o", f'"{out}"', "--flash_size", env.BoardConfig().get("upload.flash_size", "keep")]
    cmd += [f'"{x}"' for x in images]
    env.Execute(" ".join(cmd))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin)  # noqa: F821
