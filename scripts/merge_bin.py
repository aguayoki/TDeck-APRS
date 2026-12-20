Import("env")
import os
import shutil

def merge_bin_action(source, target, env):
    platform = env.PioPlatform()
    esptool_py = os.path.join(platform.get_package_dir("tool-esptoolpy"), "esptool.py")
    framework_dir = platform.get_package_dir("framework-arduinoespressif32")
    boot_app0 = os.path.join(framework_dir, "tools", "partitions", "boot_app0.bin")

    build_dir = env.subst("$BUILD_DIR")
    bootloader = os.path.join(build_dir, "bootloader.bin")
    partitions = os.path.join(build_dir, "partitions.bin")
    app_bin = str(target[0])
    merged_bin = os.path.join(build_dir, "CA3EAP-TDeck-merged.bin")

    cmd = (
        f'"{env.subst("$PYTHONEXE")}" "{esptool_py}" --chip esp32s3 merge_bin '
        f'-o "{merged_bin}" --flash_mode dio --flash_freq 80m --flash_size 16MB '
        f'0x0 "{bootloader}" 0x8000 "{partitions}" 0xe000 "{boot_app0}" 0x10000 "{app_bin}"'
    )
    print("Generando binario unificado para Web Serial (0x0)...")
    env.Execute(cmd)

    fw_version = str(env.get("TDECK_FW_VERSION", "")).strip().lstrip("v")
    if fw_version and os.path.exists(merged_bin):
        versioned_name = f"CA3EAP-TDeck-v{fw_version}-merged.bin"
        versioned_bin = os.path.join(build_dir, versioned_name)
        shutil.copy2(merged_bin, versioned_bin)
        print(f"[version] Artefacto versionado: {versioned_bin}")

        # Respaldo local de todos los binarios generados (ignorado por Git)
        project_dir = env.subst("$PROJECT_DIR")
        backup_dir = os.path.join(project_dir, "firmwares")
        os.makedirs(backup_dir, exist_ok=True)
        backup_bin = os.path.join(backup_dir, versioned_name)
        shutil.copy2(merged_bin, backup_bin)
        print(f"[version] Respaldo local: {backup_bin}")

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin_action)