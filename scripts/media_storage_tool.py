#!/usr/bin/env python3
"""ImageNote media storage integrity checks and legacy-key migration.

Commands:
  check                 Compare media_objects with files under storage.root
  migrate-keys [--apply]  Add image extensions to legacy 34-character keys

The tool is stdlib-only and uses the local mysql CLI. It never prints the
database password. Run a backup before `migrate-keys --apply`.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CONFIG = ROOT / "config" / "imagenote.conf"
EXTENSIONS = {
    "image/jpeg": "jpg",
    "image/png": "png",
    "image/gif": "gif",
    "image/webp": "webp",
}
LEGACY_KEY_LENGTH = 34


def load_test_env() -> None:
    path = ROOT / ".deps" / "mysql-data" / "test.env"
    if not path.is_file():
        return
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("export "):
            line = line[7:]
        key, separator, value = line.partition("=")
        if not separator:
            continue
        value = value.strip().strip('"').strip("'")
        os.environ.setdefault(key, value)


def config_value(key: str, fallback: str) -> str:
    if not CONFIG.is_file():
        return fallback
    value = fallback
    for raw in CONFIG.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        name, _, candidate = line.partition("=")
        if name == key:
            value = candidate
    return value


def mysql_binary() -> str:
    for candidate in (shutil.which("mysql"), str(ROOT / ".deps/root/usr/bin/mysql")):
        if candidate and pathlib.Path(candidate).is_file():
            return candidate
    raise SystemExit("error: mysql client not found (PATH or .deps/root/usr/bin)")


def database_settings() -> tuple[str, str, str, str, str]:
    load_test_env()
    password = os.environ.get("IMAGENOTE_MYSQL_PASSWORD") or os.environ.get(
        "IMAGENOTE_TEST_MYSQL_PASSWORD", ""
    )
    if not password:
        raise SystemExit("error: set IMAGENOTE_MYSQL_PASSWORD or provide test.env")
    host = os.environ.get("IMAGENOTE_MYSQL_HOST", config_value("mysql.host", "127.0.0.1"))
    port = os.environ.get("IMAGENOTE_MYSQL_PORT", config_value("mysql.port", "3306"))
    user = os.environ.get("IMAGENOTE_MYSQL_USER", config_value("mysql.user", "imagenote"))
    database = os.environ.get(
        "IMAGENOTE_MYSQL_DATABASE", config_value("mysql.database", "imagenote")
    )
    return host, port, user, database, password


def mysql_run(sql: str) -> str:
    host, port, user, database, password = database_settings()
    command = [
        mysql_binary(),
        "--protocol=tcp",
        "-h",
        host,
        "-P",
        port,
        "-u",
        user,
        "--batch",
        "--raw",
        "--skip-column-names",
        database,
        "-e",
        sql,
    ]
    environment = os.environ.copy()
    environment["MYSQL_PWD"] = password
    result = subprocess.run(command, capture_output=True, text=True, env=environment)
    if result.returncode != 0:
        detail = (result.stderr or result.stdout).strip()
        raise SystemExit(f"error: mysql command failed: {detail[:300]}")
    return result.stdout


def storage_root() -> pathlib.Path:
    value = config_value("storage.root", "./var/uploads")
    path = pathlib.Path(value)
    return path if path.is_absolute() else ROOT / path


def media_rows() -> list[dict]:
    output = mysql_run(
        "SELECT id, object_key, mime_type, size_bytes, sha256, status "
        "FROM media_objects ORDER BY id"
    )
    rows = []
    for line in output.splitlines():
        fields = line.split("\t")
        if len(fields) != 6:
            continue
        rows.append(
            {
                "id": int(fields[0]),
                "object_key": fields[1],
                "mime_type": fields[2],
                "size_bytes": int(fields[3] or 0),
                "sha256": fields[4],
                "status": int(fields[5] or 0),
            }
        )
    return rows


def sha256_file(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def check(skip_checksum: bool, as_json: bool) -> int:
    root = storage_root()
    rows = media_rows()
    row_keys = {row["object_key"] for row in rows}
    missing: list[dict] = []
    mismatches: list[dict] = []
    missing_checksums: list[int] = []
    legacy_keys: list[str] = []
    files = 0

    for row in rows:
        path = root / row["object_key"]
        if not path.is_file():
            if row["status"] == 1:
                missing.append({"id": row["id"], "key": row["object_key"]})
            continue
        if len(row["object_key"]) == LEGACY_KEY_LENGTH:
            legacy_keys.append(row["object_key"])
        if path.stat().st_size != row["size_bytes"]:
            mismatches.append(
                {
                    "id": row["id"],
                    "key": row["object_key"],
                    "reason": "size",
                    "expected": row["size_bytes"],
                    "actual": path.stat().st_size,
                }
            )
            continue
        if not row["sha256"]:
            missing_checksums.append(row["id"])
            continue
        if not skip_checksum:
            actual = sha256_file(path)
            if actual != row["sha256"]:
                mismatches.append(
                    {
                        "id": row["id"],
                        "key": row["object_key"],
                        "reason": "sha256",
                        "expected": row["sha256"],
                        "actual": actual,
                    }
                )

    for path in root.rglob("*"):
        if not path.is_file():
            continue
        if ".tmp" in path.parts:
            continue
        key = path.relative_to(root).as_posix()
        files += 1
        if key not in row_keys:
            mismatches.append({"key": key, "reason": "untracked"})

    result = {
        "database": database_settings()[3],
        "storage_root": str(root),
        "rows": len(rows),
        "files": files,
        "missing": missing,
        "mismatches": mismatches,
        "missing_checksums": missing_checksums,
        "legacy_extensionless_keys": legacy_keys,
        "ok": not missing and not mismatches,
    }
    if as_json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        print(
            f"media integrity: rows={len(rows)} files={files} "
            f"missing={len(missing)} mismatches={len(mismatches)} "
            f"missing_checksums={len(missing_checksums)} "
            f"legacy_keys={len(legacy_keys)}"
        )
        for item in missing:
            print(f"MISSING id={item['id']} key={item['key']}")
        for item in mismatches:
            print(f"MISMATCH {item}")
        if legacy_keys:
            print("Run: scripts/media_storage_tool.py migrate-keys --apply")
        if missing_checksums:
            print("Rows without sha256 need re-upload or a checksum backfill.")
    return 0 if result["ok"] else 1


def migrate_keys(apply: bool) -> int:
    root = storage_root()
    rows = [
        row
        for row in media_rows()
        if len(row["object_key"]) == LEGACY_KEY_LENGTH
    ]
    if not rows:
        print("no legacy 34-character object keys")
        return 0
    changed = 0
    errors = 0
    for row in rows:
        extension = EXTENSIONS.get(row["mime_type"])
        if extension is None:
            print(f"SKIP id={row['id']} key={row['object_key']} unsupported mime={row['mime_type']}")
            errors += 1
            continue
        old_path = root / row["object_key"]
        new_key = f"{row['object_key']}.{extension}"
        new_path = root / new_key
        if not old_path.is_file():
            print(f"SKIP id={row['id']} key={row['object_key']} file missing")
            errors += 1
            continue
        if new_path.exists():
            print(f"SKIP id={row['id']} new key already exists: {new_key}")
            errors += 1
            continue
        if not apply:
            print(f"PLAN id={row['id']} {row['object_key']} -> {new_key}")
            changed += 1
            continue

        shutil.copy2(old_path, new_path)
        sql = (
            f"UPDATE media_objects SET object_key='{new_key}', "
            f"storage_schema_version=2 WHERE id={row['id']}"
        )
        try:
            mysql_run(sql)
        except SystemExit:
            new_path.unlink(missing_ok=True)
            raise
        old_path.unlink()
        changed += 1
        print(f"MIGRATED id={row['id']} {row['object_key']} -> {new_key}")

    if not apply:
        print(f"dry-run: {changed} key(s) would migrate; re-run with --apply")
    else:
        print(f"migrated={changed} errors={errors}")
    return 1 if errors else 0


def main() -> int:
    parser = argparse.ArgumentParser(description="ImageNote media storage tool")
    subparsers = parser.add_subparsers(dest="command", required=True)
    check_parser = subparsers.add_parser("check", help="compare DB rows with storage files")
    check_parser.add_argument("--json", action="store_true", help="JSON output")
    check_parser.add_argument(
        "--skip-checksum", action="store_true", help="skip sha256 hashing"
    )
    migrate = subparsers.add_parser(
        "migrate-keys", help="add image extensions to legacy object keys"
    )
    migrate.add_argument(
        "--apply", action="store_true", help="apply changes (default: dry-run)"
    )
    backfill = subparsers.add_parser(
        "backfill-checksums", help="compute sha256 for rows created before integrity support"
    )
    backfill.add_argument(
        "--apply", action="store_true", help="apply changes (default: dry-run)"
    )
    args = parser.parse_args()

    if args.command == "check":
        return check(args.skip_checksum, args.json)
    if args.command == "migrate-keys":
        return migrate_keys(args.apply)
    return backfill_checksums(args.apply)


def backfill_checksums(apply: bool) -> int:
    root = storage_root()
    rows = [row for row in media_rows() if not row["sha256"]]
    if not rows:
        print("all media rows have sha256")
        return 0
    changed = 0
    errors = 0
    for row in rows:
        path = root / row["object_key"]
        if not path.is_file():
            print(f"SKIP id={row['id']} file missing")
            errors += 1
            continue
        digest = sha256_file(path)
        if not apply:
            print(f"PLAN id={row['id']} sha256={digest}")
            changed += 1
            continue
        mysql_run(f"UPDATE media_objects SET sha256='{digest}' WHERE id={row['id']}")
        changed += 1
        print(f"BACKFILLED id={row['id']} sha256={digest}")
    if not apply:
        print(f"dry-run: {changed} checksum(s) would be backfilled; re-run with --apply")
    else:
        print(f"backfilled={changed} errors={errors}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
