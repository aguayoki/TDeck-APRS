#!/usr/bin/env python3
"""
Utilidad CLI avanzada para preparar y auditar la MicroSD del firmware CA3EAP T-Deck
(formato RGB565 Big-Endian, 256x256, 131072 bytes).

Dependencia unica:
    pip install pillow

Politica de mapas:
    - Recomendacion para precarga offline: Thunderforest (tf_atlas, tf_outdoors,
      tf_cycle, tf_transport, tf_landscape) con API Key gratuita de thunderforest.com.
      Admite descargas paralelas (--workers 2..4) desde PC/Mac.
    - OpenTopoMap (topo): descarga permitida con 1 solo hilo y pausa >= 1.0 s.
    - OpenStreetMap clasico (osm): DESCARGA DESHABILITADA en este script. La capa
      /maps/osm solo se descarga automaticamente desde el T-Deck por Wi-Fi. Aqui 'osm'
      se conserva exclusivamente para --scan-blocked / --clean-blocked (y diagnostico --probe).

Ejemplos:
    # Auditar en /Volumes/TDECK si quedaron teselas OSM "403 Access blocked" o truncadas
    python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --scan-blocked

    # Borrar solo las teselas OSM "403 Access blocked" ya guardadas en SD
    python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --clean-blocked

    # Descarga rapida multicapa Thunderforest (lee <SD>/maps/apikey.txt)
    python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer tf_atlas,tf_outdoors,tf_cycle --grid FF46qn --radius 10 --zmin 10 --zmax 14 --workers 4

    # Precarga topografica OpenTopoMap (forzada a 1 hilo, pausa 1.0 s)
    python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer topo --grid FF46qn --radius 5 --zmin 10 --zmax 13
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import io
import math
import os
import struct
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path
from typing import Dict, List, Optional, Tuple

try:
    from PIL import Image
except ImportError:
    print("Error: falta la libreria Pillow. Instalala con: pip install pillow", file=sys.stderr)
    sys.exit(1)

TILE_SIZE = 256
EXPECTED_BYTES = TILE_SIZE * TILE_SIZE * 2  # 131072 bytes RGB565 Big-Endian
DEFAULT_USER_AGENT = "CA3EAP-T-Deck-TileTool/1.1 (+https://3eap.cl; Thunderforest/OpenTopoMap SD prep)"

# Vocabulario controlado 1:1 con MapManager.cpp y tools/sd_preparer.html
LAYER_CATALOG: Dict[str, Dict[str, object]] = {
    "osm": {
        "name": "OpenStreetMap clasico",
        "folder": "osm",
        "downloadable": False,  # Solo automatico desde el T-Deck; aqui solo auditar/limpiar
        "requires_key": False,
        "community": True,
        "max_zoom": 18,
        "default_delay": 1.0,
        "min_delay": 0.5,
        "url": "https://tile.openstreetmap.org/{z}/{x}/{y}.png",
    },
    "topo": {
        "name": "OpenTopoMap",
        "folder": "topo",
        "downloadable": True,
        "requires_key": False,
        "community": True,
        "max_zoom": 17,
        "default_delay": 1.0,
        "min_delay": 0.5,
        "url": "https://{s}.tile.opentopomap.org/{z}/{x}/{y}.png",
    },
    "tf_outdoors": {
        "name": "Thunderforest Outdoors",
        "folder": "tf_outdoors",
        "downloadable": True,
        "requires_key": True,
        "community": False,
        "max_zoom": 18,
        "default_delay": 0.15,
        "min_delay": 0.05,
        "url": "https://{s}.tile.thunderforest.com/outdoors/{z}/{x}/{y}.png?apikey={apikey}",
    },
    "tf_atlas": {
        "name": "Thunderforest Atlas",
        "folder": "tf_atlas",
        "downloadable": True,
        "requires_key": True,
        "community": False,
        "max_zoom": 18,
        "default_delay": 0.15,
        "min_delay": 0.05,
        "url": "https://{s}.tile.thunderforest.com/atlas/{z}/{x}/{y}.png?apikey={apikey}",
    },
    "tf_cycle": {
        "name": "Thunderforest OpenCycleMap",
        "folder": "tf_cycle",
        "downloadable": True,
        "requires_key": True,
        "community": False,
        "max_zoom": 18,
        "default_delay": 0.15,
        "min_delay": 0.05,
        "url": "https://{s}.tile.thunderforest.com/cycle/{z}/{x}/{y}.png?apikey={apikey}",
    },
    "tf_transport": {
        "name": "Thunderforest Transport",
        "folder": "tf_transport",
        "downloadable": True,
        "requires_key": True,
        "community": False,
        "max_zoom": 18,
        "default_delay": 0.15,
        "min_delay": 0.05,
        "url": "https://{s}.tile.thunderforest.com/transport/{z}/{x}/{y}.png?apikey={apikey}",
    },
    "tf_landscape": {
        "name": "Thunderforest Landscape",
        "folder": "tf_landscape",
        "downloadable": True,
        "requires_key": True,
        "community": False,
        "max_zoom": 18,
        "default_delay": 0.15,
        "min_delay": 0.05,
        "url": "https://{s}.tile.thunderforest.com/landscape/{z}/{x}/{y}.png?apikey={apikey}",
    },
}

DOWNLOADABLE_LAYERS = tuple(k for k, v in LAYER_CATALOG.items() if v["downloadable"])

# SHA-256 exacto del archivo RGB565 Big-Endian (256x256) generado por el aviso
# "403 Access blocked" de tile.openstreetmap.org (verificado con 9808.rgb565).
OSM_BLOCKED_RGB565_SHA256 = frozenset({
    "b4e8737c10c810ff6d188695cc450078deff6d4c0bc70cdba170b99a44f53121",
})


def maidenhead_to_lat_lon(grid: str) -> Tuple[float, float]:
    g = grid.strip()
    if len(g) not in (4, 6):
        raise ValueError("Grid Maidenhead invalido (usa 4 o 6 caracteres, ej: FF46qn).")
    c0, c1 = ord(g[0].upper()), ord(g[1].upper())
    c2, c3 = ord(g[2]), ord(g[3])
    if not (65 <= c0 <= 82 and 65 <= c1 <= 82 and 48 <= c2 <= 57 and 48 <= c3 <= 57):
        raise ValueError("Grid Maidenhead invalido (ej: FF46qn).")

    lon = (c0 - 65) * 20.0 + (c2 - 48) * 2.0
    lat = (c1 - 65) * 10.0 + (c3 - 48) * 1.0
    if len(g) == 6:
        c4, c5 = ord(g[4].upper()), ord(g[5].upper())
        if not (65 <= c4 <= 88 and 65 <= c5 <= 88):
            raise ValueError("Subcuadro Maidenhead invalido (ej: FF46qn).")
        lon += (c4 - 65) * (2.0 / 24.0) + (1.0 / 24.0)
        lat += (c5 - 65) * (1.0 / 24.0) + (1.0 / 48.0)
    else:
        lon += 1.0
        lat += 0.5
    return lat - 90.0, lon - 180.0


def lat_lon_to_tile(lat: float, lon: float, zoom: int) -> Tuple[int, int]:
    lat = max(-85.05112878, min(85.05112878, lat))
    lon = max(-180.0, min(179.999999, lon))
    n = 1 << zoom
    x = int(math.floor((lon + 180.0) / 360.0 * n))
    lat_rad = math.radians(lat)
    y = int(math.floor((1.0 - math.asinh(math.tan(lat_rad)) / math.pi) / 2.0 * n))
    return max(0, min(n - 1, x)), max(0, min(n - 1, y))


def compute_bounds(lat: float, lon: float, radius_km: float) -> Tuple[float, float, float, float]:
    d_lat = radius_km / 111.32
    d_lon = radius_km / (111.32 * max(0.2, math.cos(math.radians(lat))))
    return lat - d_lat, lat + d_lat, lon - d_lon, lon + d_lon


def build_tile_url(layer_id: str, z: int, x: int, y: int, api_key: str) -> str:
    spec = LAYER_CATALOG[layer_id]
    sub = "abc"[abs(x + y) % 3]
    tmpl = str(spec["url"])
    return tmpl.format(s=sub, z=z, x=x, y=y, apikey=urllib.parse.quote(api_key, safe=""))


def resolve_api_key(cli_key: str, sd_root: Path) -> str:
    if cli_key.strip():
        return cli_key.strip()
    env_key = os.environ.get("THUNDERFOREST_API_KEY", "").strip()
    if env_key:
        return env_key
    key_file = sd_root / "maps" / "apikey.txt"
    if key_file.is_file():
        try:
            first_line = key_file.read_text(encoding="utf-8").splitlines()
            if first_line and first_line[0].strip():
                return first_line[0].strip()
        except OSError:
            pass
    return ""


def png_bytes_to_rgb565_be(raw_bytes: bytes) -> bytes:
    with Image.open(io.BytesIO(raw_bytes)) as img:
        if img.size != (TILE_SIZE, TILE_SIZE):
            raise ValueError(f"Dimensiones inesperadas: {img.size[0]}x{img.size[1]} (esperado 256x256)")
        if img.mode in ("RGBA", "LA") or (img.mode == "P" and "transparency" in img.info):
            rgba = img.convert("RGBA")
            bg = Image.new("RGBA", rgba.size, (255, 255, 255, 255))
            rgb = Image.alpha_composite(bg, rgba).convert("RGB")
        else:
            rgb = img.convert("RGB")

    pixels = rgb.tobytes()
    out = bytearray(EXPECTED_BYTES)
    j = 0
    for i in range(0, len(pixels), 3):
        r = pixels[i]
        g = pixels[i + 1]
        b = pixels[i + 2]
        val = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        out[j] = (val >> 8) & 0xFF
        out[j + 1] = val & 0xFF
        j += 2
    return bytes(out)


def _is_near_white_565(val: int) -> bool:
    return ((val >> 11) & 0x1F) >= 30 and ((val >> 5) & 0x3F) >= 60 and (val & 0x1F) >= 30


def _is_yellow_565(val: int) -> bool:
    return ((val >> 11) & 0x1F) >= 28 and ((val >> 5) & 0x3F) >= 56 and (val & 0x1F) <= 4


def _is_black_565(val: int) -> bool:
    return ((val >> 11) & 0x1F) <= 3 and ((val >> 5) & 0x3F) <= 6 and (val & 0x1F) <= 3


def is_osm_blocked_rgb565(rgb565_data: bytes) -> bool:
    """
    Detecta la imagen "403 Access blocked" de OpenStreetMap (256x256 RGB565 BE):
      1. SHA-256 exacto de 9808.rgb565 (instantaneo).
      2. Firma estructural: margenes blancos (x=0..7, x=20..27, y=0..7, y=240..255),
         franja diagonal amarilla/negra (x=8..19, y=8..239, >=8 alternancias)
         y cuerpo (x=28..255) mayormente blanco (>=65%).
    """
    if len(rgb565_data) != EXPECTED_BYTES:
        return False

    if hashlib.sha256(rgb565_data).hexdigest() in OSM_BLOCKED_RGB565_SHA256:
        return True

    vals = struct.unpack(">" + "H" * (TILE_SIZE * TILE_SIZE), rgb565_data)

    margin_ok = 0
    margin_total = 0
    for y in range(TILE_SIZE):
        row = y * TILE_SIZE
        for x in (2, 5, 22, 25):
            margin_total += 1
            if _is_near_white_565(vals[row + x]):
                margin_ok += 1
    if (margin_ok / margin_total) < 0.90:
        return False

    top_bot_ok = 0
    top_bot_total = 0
    for y in (2, 5, 244, 250):
        row = y * TILE_SIZE
        for x in range(0, TILE_SIZE, 4):
            top_bot_total += 1
            if _is_near_white_565(vals[row + x]):
                top_bot_ok += 1
    if (top_bot_ok / top_bot_total) < 0.90:
        return False

    stripe_y = 0
    stripe_k = 0
    stripe_edge = 0
    stripe_total = 232 * 12
    transitions = 0
    prev_cls = None

    for y in range(8, 240):
        row = y * TILE_SIZE
        for x in range(8, 20):
            v = vals[row + x]
            if _is_yellow_565(v):
                stripe_y += 1
            elif _is_black_565(v):
                stripe_k += 1
            else:
                r = (v >> 11) & 0x1F
                g = (v >> 5) & 0x3F
                b = v & 0x1F
                if abs(r - (g >> 1)) <= 3 and b <= 4:
                    stripe_edge += 1

        v_mid = vals[row + 10]
        if _is_yellow_565(v_mid):
            cls = "Y"
        elif _is_black_565(v_mid):
            cls = "K"
        else:
            cls = None
        if cls is not None:
            if prev_cls is not None and cls != prev_cls:
                transitions += 1
            prev_cls = cls

    if (
        (stripe_y / stripe_total) < 0.35
        or (stripe_k / stripe_total) < 0.35
        or ((stripe_y + stripe_k + stripe_edge) / stripe_total) < 0.85
        or transitions < 8
    ):
        return False

    body_white = 0
    body_total = 0
    for y in range(TILE_SIZE):
        row = y * TILE_SIZE
        for x in range(28, TILE_SIZE, 2):
            body_total += 1
            if _is_near_white_565(vals[row + x]):
                body_white += 1

    return (body_white / body_total) >= 0.65


def fetch_url(
    url: str, user_agent: str, timeout: float = 15.0
) -> Tuple[int, Optional[bytes], str, Dict[str, str]]:
    req = urllib.request.Request(
        url,
        headers={"User-Agent": user_agent, "Accept": "image/png,image/*;q=0.8"},
    )
    for attempt in range(2):
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                status = getattr(resp, "status", 200)
                headers = {k.lower(): v for k, v in resp.headers.items()}
                ctype = headers.get("content-type", "").lower()
                if status != 200:
                    return status, None, f"HTTP {status}", headers
                if not ctype.startswith("image/"):
                    return status, None, f"Content-Type invalido ({ctype or 'vacio'})", headers
                return 200, resp.read(), "", headers
        except urllib.error.HTTPError as exc:
            headers = {k.lower(): v for k, v in exc.headers.items()} if exc.headers else {}
            if exc.code == 429 and attempt == 0:
                retry_after = headers.get("retry-after", "")
                wait_s = 10.0
                if retry_after.isdigit():
                    wait_s = min(30.0, max(5.0, float(retry_after)))
                print(f"  [429] Rate limit, esperando {wait_s:.0f}s antes de reintentar...", flush=True)
                time.sleep(wait_s)
                continue
            return exc.code, None, f"HTTP {exc.code} {exc.reason}", headers
        except Exception as exc:
            return 0, None, str(exc), {}
    return 429, None, "HTTP 429 persistente", {}


def parse_layers(raw_values: List[str], default_layers: List[str]) -> List[str]:
    result: List[str] = []
    for raw in raw_values:
        for part in raw.split(","):
            lid = part.strip().lower()
            if not lid:
                continue
            if lid not in LAYER_CATALOG:
                valid = ", ".join(LAYER_CATALOG.keys())
                raise ValueError(f"Capa desconocida '{lid}'. Validas: {valid}")
            if lid not in result:
                result.append(lid)
    return result or list(default_layers)


def scan_blocked_on_sd(sd_root: Path, layers: List[str], delete: bool) -> int:
    total_checked = 0
    total_blocked = 0
    total_corrupt = 0
    total_deleted = 0
    sample_path: Optional[Path] = None

    for lid in layers:
        folder = sd_root / "maps" / str(LAYER_CATALOG[lid]["folder"])
        if not folder.is_dir():
            print(f"[{lid}] Carpeta inexistente: {folder}")
            continue
        lid_checked = 0
        lid_blocked = 0
        lid_corrupt = 0
        for p in sorted(folder.rglob("*")):
            if not p.is_file():
                continue
            is_tile = p.suffix == ".rgb565"
            is_tmp = p.suffix == ".tmp"
            if not is_tile and not is_tmp:
                continue
            try:
                size = p.stat().st_size
            except OSError as exc:
                print(f"  Error leyendo {p}: {exc}", file=sys.stderr)
                continue
            lid_checked += 1
            total_checked += 1
            if is_tmp or size != EXPECTED_BYTES:
                lid_corrupt += 1
                total_corrupt += 1
                if delete:
                    try:
                        p.unlink()
                        total_deleted += 1
                    except OSError as exc:
                        print(f"  Error borrando {p}: {exc}", file=sys.stderr)
                continue
            if lid == "osm":
                try:
                    data = p.read_bytes()
                except OSError as exc:
                    print(f"  Error leyendo {p}: {exc}", file=sys.stderr)
                    continue
                if is_osm_blocked_rgb565(data):
                    lid_blocked += 1
                    total_blocked += 1
                    if sample_path is None:
                        sample_path = p
                    if delete:
                        try:
                            p.unlink()
                            total_deleted += 1
                        except OSError as exc:
                            print(f"  Error borrando {p}: {exc}", file=sys.stderr)
        print(f"[{lid}] Revisadas: {lid_checked} | Bloqueadas (403): {lid_blocked} | Corruptas/tmp: {lid_corrupt}")

    if sample_path is not None:
        print(f"Ejemplo 403 detectado: {sample_path}")
    total_bad = total_blocked + total_corrupt
    if delete:
        print(f"Total eliminadas: {total_deleted} de {total_bad} detectadas ({total_checked} revisadas).")
    else:
        if total_bad > 0:
            print(f"Sugerencia: vuelve a ejecutar con --clean-blocked para eliminar los {total_bad} archivos.")
        else:
            print(f"SD limpia: 0 teselas 403 y 0 corruptas/tmp en {total_checked} archivos revisados.")
    return 0


def print_probe_report(url: str, user_agent: str, check_osm_sig: bool) -> int:
    print(f"Probe URL: {url}")
    print(f"User-Agent: {user_agent}")
    status, raw, err_msg, headers = fetch_url(url, user_agent)
    print(f"HTTP status: {status} {err_msg}".strip())
    for k in ("content-type", "content-length", "server", "x-blocked", "cache-control", "age", "etag", "via"):
        if k in headers:
            print(f"  {k}: {headers[k]}")
    if raw is None:
        return 1
    digest = hashlib.sha256(raw).hexdigest()
    print(f"Bytes: {len(raw)} | SHA-256: {digest}")
    try:
        rgb565 = png_bytes_to_rgb565_be(raw)
        if check_osm_sig:
            blocked = is_osm_blocked_rgb565(rgb565)
            print(f"Coincide con imagen '403 Access blocked' de OSM: {'SI' if blocked else 'NO'}")
            return 1 if blocked else 0
        print("Imagen PNG 256x256 valida.")
        return 0
    except Exception as exc:
        print(f"Error decodificando PNG: {exc}", file=sys.stderr)
        return 1


def plan_tiles(
    sd_root: Path,
    layers: List[str],
    lat: float,
    lon: float,
    radius_km: float,
    zmin: int,
    zmax: int,
    force: bool,
) -> Tuple[List[Tuple[str, int, int, int, Path]], int, int]:
    min_lat, max_lat, min_lon, max_lon = compute_bounds(lat, lon, radius_km)
    queue: List[Tuple[str, int, int, int, Path]] = []
    already_ok = 0
    corrupt_requeue = 0

    for lid in layers:
        folder = str(LAYER_CATALOG[lid]["folder"])
        max_z = int(LAYER_CATALOG[lid]["max_zoom"])
        for z in range(zmin, min(zmax, max_z) + 1):
            x0, y0 = lat_lon_to_tile(max_lat, min_lon, z)
            x1, y1 = lat_lon_to_tile(min_lat, max_lon, z)
            if x0 > x1:
                x0, x1 = x1, x0
            if y0 > y1:
                y0, y1 = y1, y0
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    dst = sd_root / "maps" / folder / str(z) / str(x) / f"{y}.rgb565"
                    if not force and dst.is_file():
                        if dst.stat().st_size == EXPECTED_BYTES:
                            already_ok += 1
                            continue
                        corrupt_requeue += 1
                    queue.append((lid, z, x, y, dst))
    return queue, already_ok, corrupt_requeue


def download_one_item(
    item: Tuple[str, int, int, int, Path],
    api_key: str,
    user_agent: str,
    delay_override: Optional[float],
    stop_event: threading.Event,
) -> Tuple[bool, bool, str]:
    """Retorna (saved_ok, fatal_abort, message)."""
    if stop_event.is_set():
        return False, False, ""

    lid, z, x, y, dst = item
    spec = LAYER_CATALOG[lid]
    delay = float(spec["default_delay"]) if delay_override is None else max(float(spec["min_delay"]), delay_override)
    url = build_tile_url(lid, z, x, y, api_key)

    status, raw, err_msg, headers = fetch_url(url, user_agent)
    if status == 403 or "x-blocked" in headers:
        detail = err_msg or headers.get("x-blocked", "x-blocked")
        stop_event.set()
        return False, True, f"BLOQUEO 403 en {lid} Z{z}/{x}/{y}: {detail}. Deteniendo."
    if status == 429:
        stop_event.set()
        return False, True, f"RATE LIMIT 429 persistente en {lid} Z{z}/{x}/{y}. Deteniendo."
    if raw is None:
        if not stop_event.is_set():
            time.sleep(delay)
        return False, False, f"ERROR {lid} Z{z}/{x}/{y}: {err_msg}"

    try:
        rgb565_data = png_bytes_to_rgb565_be(raw)
        if len(rgb565_data) != EXPECTED_BYTES:
            raise ValueError(f"Tamano RGB565 inesperado: {len(rgb565_data)}")
        dst.parent.mkdir(parents=True, exist_ok=True)
        tmp_path = dst.with_suffix(".rgb565.tmp")
        tmp_path.write_bytes(rgb565_data)
        os.replace(tmp_path, dst)
        if not stop_event.is_set() and delay > 0:
            time.sleep(delay)
        return True, False, f"OK {lid} Z{z}/{x}/{y} -> {dst.name}"
    except Exception as exc:
        tmp_path = dst.with_suffix(".rgb565.tmp")
        if tmp_path.exists():
            try:
                tmp_path.unlink()
            except OSError:
                pass
        return False, False, f"ERROR conv/SD {lid} Z{z}/{x}/{y}: {exc}"


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "CLI avanzada para precargar capas Thunderforest/OpenTopoMap en RGB565 "
            "y auditar/limpiar teselas OSM 403 o corruptas en la MicroSD de CA3EAP T-Deck."
        )
    )
    parser.add_argument("--sd", required=True, help="Ruta raiz de la MicroSD (ej: E:\\\\ o /Volumes/TDECK)")
    parser.add_argument(
        "--layer",
        action="append",
        default=[],
        help=(
            "Capa(s) separadas por coma o repetidas. Descarga: "
            + ", ".join(DOWNLOADABLE_LAYERS)
            + ". Solo auditoria/limpieza (--scan-blocked/--clean-blocked): osm"
        ),
    )
    parser.add_argument("--grid", help="Grid Maidenhead de 4 o 6 caracteres (ej: FF46qn)")
    parser.add_argument("--lat", type=float, help="Latitud decimal del centro")
    parser.add_argument("--lon", type=float, help="Longitud decimal del centro")
    parser.add_argument("--radius", type=float, default=5.0, help="Radio en km (por defecto: 5.0)")
    parser.add_argument("--zmin", type=int, default=10, help="Zoom minimo (por defecto: 10)")
    parser.add_argument("--zmax", type=int, default=13, help="Zoom maximo (por defecto: 13)")
    parser.add_argument("--api-key", default="", help="API Key Thunderforest (o lee <SD>/maps/apikey.txt)")
    parser.add_argument("--delay", type=float, default=None, help="Pausa en segundos entre teselas")
    parser.add_argument("--workers", type=int, default=2, help="Hilos paralelos para Thunderforest (1-4; topo usa 1)")
    parser.add_argument("--user-agent", default=DEFAULT_USER_AGENT, help="Cabecera User-Agent")
    parser.add_argument("--max-tiles", type=int, default=1200, help="Tope de seguridad de descargas (1200)")
    parser.add_argument("--allow-large", action="store_true", help="Permitir superar --max-tiles")
    parser.add_argument("--force", action="store_true", help="Sobrescribir teselas ya validas en SD")
    parser.add_argument("--dry-run", action="store_true", help="Mostrar plan sin descargar")
    parser.add_argument("--probe", action="store_true", help="Probar 1 sola tesela (sin escribir en SD)")
    parser.add_argument("--scan-blocked", action="store_true", help="Buscar teselas OSM 403 y corruptas/tmp en SD")
    parser.add_argument("--clean-blocked", action="store_true", help="Eliminar teselas OSM 403 y corruptas/tmp en SD")

    args = parser.parse_args()

    default_layers = ["osm"] if (args.scan_blocked or args.clean_blocked or args.probe) else ["tf_atlas"]
    try:
        layers = parse_layers(args.layer, default_layers=default_layers)
    except ValueError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 2

    if not (1 <= args.workers <= 4):
        print("Error: --workers debe estar entre 1 y 4.", file=sys.stderr)
        return 2

    sd_root = Path(args.sd).expanduser()
    if not (args.dry_run or args.probe) and not sd_root.exists():
        print(f"Error: no existe la ruta de MicroSD: {sd_root}", file=sys.stderr)
        return 2

    if args.scan_blocked or args.clean_blocked:
        return scan_blocked_on_sd(sd_root, layers, delete=args.clean_blocked)

    if args.grid:
        try:
            lat, lon = maidenhead_to_lat_lon(args.grid)
        except ValueError as exc:
            print(f"Error: {exc}", file=sys.stderr)
            return 2
    elif args.lat is not None and args.lon is not None:
        lat, lon = args.lat, args.lon
    else:
        print("Error: indica el centro con --grid FF46qn o con --lat y --lon.", file=sys.stderr)
        return 2

    if not (0 <= args.zmin <= args.zmax <= 18):
        print("Error: rango de zoom invalido (0 <= zmin <= zmax <= 18).", file=sys.stderr)
        return 2
    if args.radius <= 0:
        print("Error: --radius debe ser mayor que 0.", file=sys.stderr)
        return 2

    api_key = resolve_api_key(args.api_key, sd_root)

    if args.probe:
        lid = layers[0]
        if LAYER_CATALOG[lid]["requires_key"] and not api_key:
            print(f"Error: '{lid}' requiere API Key de Thunderforest (--api-key o maps/apikey.txt).", file=sys.stderr)
            return 2
        tx, ty = lat_lon_to_tile(lat, lon, args.zmin)
        probe_url = build_tile_url(lid, args.zmin, tx, ty, api_key)
        return print_probe_report(probe_url, args.user_agent, check_osm_sig=(lid == "osm"))

    active_layers: List[str] = []
    for lid in layers:
        spec = LAYER_CATALOG[lid]
        if not spec["downloadable"]:
            print(
                f"Aviso: la descarga de '{lid}' esta deshabilitada en este script. "
                "OSM clasico (/maps/osm) solo se descarga automaticamente desde el T-Deck por Wi-Fi; "
                "usa Thunderforest (tf_atlas, tf_outdoors, tf_cycle, tf_transport, tf_landscape) "
                "para precargar mapas offline. ('osm' si se admite con --scan-blocked / --clean-blocked)."
            )
            continue
        if spec["requires_key"] and not api_key:
            print(f"Aviso: se omite '{lid}' porque falta API Key de Thunderforest (--api-key o maps/apikey.txt).")
            continue
        active_layers.append(lid)

    if not active_layers:
        print(
            "Error: no hay capas descargables. Recomendacion: usa Thunderforest "
            "(ej: --layer tf_atlas,tf_outdoors,tf_cycle) con tu API Key, o --layer topo.",
            file=sys.stderr,
        )
        return 2

    queue, already_ok, corrupt_requeue = plan_tiles(
        sd_root, active_layers, lat, lon, args.radius, args.zmin, args.zmax, args.force
    )

    est_mb = (len(queue) * EXPECTED_BYTES) / (1024.0 * 1024.0)
    print(f"Centro: {lat:.5f}, {lon:.5f} | Radio: {args.radius:.1f} km | Zoom: Z{args.zmin}-Z{args.zmax}")
    print(f"Capas: {', '.join(active_layers)} | SD: {sd_root}")
    print(f"Ya validas en SD: {already_ok} | Corruptas a rehacer: {corrupt_requeue} | A descargar: {len(queue)} (~{est_mb:.1f} MB)")

    if not queue:
        print("Nada pendiente por descargar.")
        return 0

    if args.dry_run:
        lid, z, x, y, dst = queue[0]
        sample_url = build_tile_url(lid, z, x, y, api_key or "API_KEY")
        has_community = any(LAYER_CATALOG[l]["community"] for l in active_layers)
        eff_workers = 1 if has_community else args.workers
        print(f"Hilos efectivos: {eff_workers}")
        print(f"Ejemplo URL: {sample_url}")
        print(f"Ejemplo destino: {dst}")
        print(f"User-Agent: {args.user_agent}")
        return 0

    if len(queue) > args.max_tiles and not args.allow_large:
        print(
            f"Cancelado por seguridad: {len(queue)} teselas superan --max-tiles ({args.max_tiles}). "
            "Reduce radio/zoom o agrega --allow-large.",
            file=sys.stderr,
        )
        return 2

    # OpenTopoMap siempre 1 solo hilo; Thunderforest permite 1..4 hilos
    has_community = any(LAYER_CATALOG[it[0]]["community"] for it in queue)
    eff_workers = 1 if has_community else args.workers
    print(f"Iniciando descarga con {eff_workers} hilo(s)...")

    saved = 0
    errors = 0
    consecutive_errors = 0
    aborted = False
    stop_event = threading.Event()
    total = len(queue)

    try:
        if eff_workers == 1:
            for idx, item in enumerate(queue, start=1):
                if stop_event.is_set():
                    aborted = True
                    break
                ok, fatal, msg = download_one_item(item, api_key, args.user_agent, args.delay, stop_event)
                if ok:
                    saved += 1
                    consecutive_errors = 0
                    print(f"[{idx}/{total}] {msg}")
                else:
                    errors += 1
                    consecutive_errors += 1
                    if msg:
                        print(f"[{idx}/{total}] {msg}", file=sys.stderr)
                    if fatal:
                        aborted = True
                        break
                    if consecutive_errors >= 5:
                        print("Demasiados errores consecutivos (5). Deteniendo.", file=sys.stderr)
                        aborted = True
                        stop_event.set()
                        break
        else:
            done_idx = 0
            with ThreadPoolExecutor(max_workers=eff_workers) as pool:
                futures = [
                    pool.submit(download_one_item, item, api_key, args.user_agent, args.delay, stop_event)
                    for item in queue
                ]
                for fut in as_completed(futures):
                    ok, fatal, msg = fut.result()
                    if not msg and stop_event.is_set():
                        aborted = True
                        continue
                    done_idx += 1
                    if ok:
                        saved += 1
                        consecutive_errors = 0
                        print(f"[{done_idx}/{total}] {msg}")
                    else:
                        errors += 1
                        consecutive_errors += 1
                        if msg:
                            print(f"[{done_idx}/{total}] {msg}", file=sys.stderr)
                        if fatal:
                            aborted = True
                            stop_event.set()
                        elif consecutive_errors >= 5 and not stop_event.is_set():
                            print("Demasiados errores consecutivos (5). Deteniendo.", file=sys.stderr)
                            aborted = True
                            stop_event.set()
    except KeyboardInterrupt:
        stop_event.set()
        print("\nInterrumpido por el usuario.", file=sys.stderr)
        aborted = True

    written_mb = (saved * EXPECTED_BYTES) / (1024.0 * 1024.0)
    estado = "INCOMPLETO" if aborted else "COMPLETO"
    print(f"Resumen [{estado}]: {saved} guardadas ({written_mb:.1f} MB) | {already_ok} ya existian | {errors} errores.")
    return 1 if aborted else 0


if __name__ == "__main__":
    raise SystemExit(main())
