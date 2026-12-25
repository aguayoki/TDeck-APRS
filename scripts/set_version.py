Import("env")
import datetime
import os
import re
import subprocess

_SEMVER_TAG_RE = re.compile(r"^v\d+\.\d+\.\d+(?:-[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*)?$")
_HEX_RE = re.compile(r"^[0-9a-fA-F]{7,40}$")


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
    cleaned = cleaned.strip(".-")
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


def _resolve_build_now():
    if os.environ.get("GITHUB_ACTIONS", "").lower() == "true":
        return datetime.datetime.now(datetime.timezone.utc)
    return datetime.datetime.now()


def _resolve_fw_version(project_dir):
    base_version = _sanitize_version(_read_default_version(project_dir))

    env_override = os.environ.get("TDECK_FW_VERSION", "").strip()
    if env_override:
        return _sanitize_version(env_override), "env", base_version

    # Si no hay Git o no es un repositorio (ej. tarball/ZIP sin .git), respeta defaults.h
    rc_repo, in_work_tree = _git_output(project_dir, ["rev-parse", "--is-inside-work-tree"])
    if rc_repo != 0 or in_work_tree != "true":
        return base_version, "defaults.h", base_version

    rc_status, status_out = _git_output(project_dir, ["status", "--porcelain"])
    if rc_status != 0:
        return base_version, "defaults.h", base_version

    is_clean = (status_out == "")
    rc_tag, tag_name = _git_output(project_dir, ["describe", "--tags", "--exact-match", "HEAD"])
    tag_source = "tag"

    # Fallback para clones superficiales en GitHub Actions cuando se compila un tag
    if (rc_tag != 0 or not tag_name) and os.environ.get("GITHUB_REF_TYPE") == "tag":
        ci_tag = os.environ.get("GITHUB_REF_NAME", "").strip()
        if ci_tag:
            rc_tag, tag_name = 0, ci_tag
            tag_source = "ci-tag"

    if rc_tag == 0 and _SEMVER_TAG_RE.match(tag_name):
        if is_clean:
            tag_ver = _sanitize_version(tag_name)
            if base_version != tag_ver:
                print(
                    f"[version][warn] defaults.h ({base_version}) != {tag_name}; "
                    f"se usa el tag Git"
                )
            return tag_ver, f"{tag_source}:{tag_name}", base_version
        print(
            f"[version][warn] arbol sucio sobre {tag_name}; "
            f"se compila como -dev"
        )

    core = _extract_semver_core(base_version)
    now = _resolve_build_now()
    date_str = now.strftime("%Y%m%d")

    parts = [f"{core}-dev.{date_str}"]
    rc_hash, short_hash = _git_output(project_dir, ["rev-parse", "--short=7", "HEAD"])
    if rc_hash == 0 and _HEX_RE.match(short_hash):
        # Prefijo 'g' evita identificadores numericos con ceros a la izquierda (SemVer 2.0.0)
        parts.append(f"g{short_hash.lower()}")

    if not is_clean:
        parts.append(f"d{now.strftime('%H%M')}")
        source = "dev:dirty"
    else:
        source = "dev:clean"

    return ".".join(parts), source, base_version


def _has_cppdef(cppdefs, name):
    for d in cppdefs:
        if d == name or (isinstance(d, (tuple, list)) and len(d) > 0 and d[0] == name):
            return True
    return False


def _remove_cppdef(cppdefs, name):
    return [
        d for d in cppdefs
        if not (d == name or (isinstance(d, (tuple, list)) and len(d) > 0 and d[0] == name))
    ]


def _resolve_auto_debug_log(fw_version, cppdefs):
    env_flag = os.environ.get("TDECK_AUTO_DEBUG_LOG", "").strip().lower()
    if env_flag in ("1", "true", "on", "yes"):
        return 1, "env"
    if env_flag in ("0", "false", "off", "no"):
        return 0, "env"
    if env_flag:
        print(f"[version][warn] TDECK_AUTO_DEBUG_LOG='{env_flag}' invalido; se usa deteccion auto")

    if _has_cppdef(cppdefs, "ENABLE_AUTO_DEBUG_LOG"):
        return None, "build_flags"

    low = fw_version.lower()
    enabled = 1 if ("-dev" in low or "-beta" in low) else 0
    return enabled, ("auto:dev/beta" if enabled else "auto:release")


def _apply_version():
    project_dir = env.subst("$PROJECT_DIR")
    fw_version, source, base_version = _resolve_fw_version(project_dir)

    cppdefs = list(env.get("CPPDEFINES", []))
    auto_log_val, auto_log_src = _resolve_auto_debug_log(fw_version, cppdefs)

    cppdefs = _remove_cppdef(cppdefs, "FW_VERSION")
    cppdefs.append(("FW_VERSION", f'\\"{fw_version}\\"'))

    if auto_log_val is not None:
        cppdefs = _remove_cppdef(cppdefs, "ENABLE_AUTO_DEBUG_LOG")
        cppdefs.append(("ENABLE_AUTO_DEBUG_LOG", auto_log_val))
        auto_log_txt = f"{'ON' if auto_log_val else 'OFF'} ({auto_log_src})"
    else:
        auto_log_txt = f"externo ({auto_log_src})"

    env.Replace(CPPDEFINES=cppdefs)
    env["TDECK_FW_VERSION"] = fw_version
    print(f"[version] FW_VERSION={fw_version} ({source} | base={base_version}) | AutoLog={auto_log_txt}")


_apply_version()
