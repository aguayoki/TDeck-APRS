Import("env")
import datetime
import os
import re
import subprocess


def _read_default_version(project_dir):
    defaults_path = os.path.join(project_dir, "include", "defaults.h")
    with open(defaults_path, "r", encoding="utf-8") as fh:
        content = fh.read()
    m = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', content)
    if not m:
        raise RuntimeError(f"No se encontro FW_VERSION en {defaults_path}")
    return m.group(1).strip().lstrip("v")


def _extract_semver_core(version):
    m = re.match(r"^(\d+\.\d+\.\d+)", version)
    return m.group(1) if m else version


def _sanitize_version(version):
    cleaned = version.strip().lstrip("v")
    cleaned = re.sub(r"[^0-9A-Za-z._-]", "-", cleaned)
    return cleaned


def _git_output(project_dir, args):
    try:
        res = subprocess.run(
            ["git", *args],
            cwd=project_dir,
            capture_output=True,
            text=True,
            check=False,
        )
        return res.returncode, res.stdout.strip()
    except OSError:
        return -1, ""


def _resolve_fw_version(project_dir):
    base_version = _read_default_version(project_dir)

    env_override = os.environ.get("TDECK_FW_VERSION", "").strip()
    if env_override:
        return _sanitize_version(env_override), "env"

    rc_tag, tag_name = _git_output(project_dir, ["describe", "--tags", "--exact-match", "HEAD"])
    rc_status, status_out = _git_output(project_dir, ["status", "--porcelain"])

    # Si no hay Git disponible (ej. tarball fuente), respeta defaults.h
    if rc_status == -1:
        return _sanitize_version(base_version), "defaults.h"

    is_clean = (rc_status == 0 and status_out == "")
    if rc_tag == 0 and re.match(r"^v\d+\.\d+\.\d+([.-][0-9A-Za-z._-]+)?$", tag_name) and is_clean:
        return _sanitize_version(tag_name), f"tag:{tag_name}"

    core = _extract_semver_core(base_version)
    date_str = datetime.datetime.now().strftime("%Y%m%d")
    return f"{core}-dev.{date_str}", "dev"


def _apply_version():
    project_dir = env.subst("$PROJECT_DIR")
    fw_version, source = _resolve_fw_version(project_dir)

    # Remueve cualquier definicion previa de FW_VERSION antes de inyectar la resuelta
    cppdefs = list(env.get("CPPDEFINES", []))
    cppdefs = [
        d for d in cppdefs
        if not (d == "FW_VERSION" or (isinstance(d, (tuple, list)) and len(d) > 0 and d[0] == "FW_VERSION"))
    ]
    cppdefs.append(("FW_VERSION", f'\\"{fw_version}\\"'))
    env.Replace(CPPDEFINES=cppdefs)

    env["TDECK_FW_VERSION"] = fw_version
    print(f"[version] FW_VERSION={fw_version} ({source})")


_apply_version()
