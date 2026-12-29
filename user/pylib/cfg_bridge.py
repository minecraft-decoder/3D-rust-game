from pathlib import Path


def parse_kv_file(path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    if not path.is_file():
        return data
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or line.startswith(";"):
            continue
        if "=" not in line:
            continue
        k, v = line.split("=", 1)
        data[k.strip()] = v.strip()
    return data


def load_user_configs(user_dir: Path) -> dict[str, str]:
    merged = parse_kv_file(user_dir / "game.gcfg")
    merged.update(parse_kv_file(user_dir / "settings.sss"))
    return merged
