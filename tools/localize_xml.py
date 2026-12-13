"""Build the zh XML library from the original XML and the panel's translation table."""
import argparse
import copy
import hashlib
import html
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "xml-zh"
NIER = "CUSA06592.xml"
BLOODBORNE = "CUSA03023"
DRAKE = "CUSA01399"
DRAKE_SOURCE = "UnchartedTheNathanDrakeCollection_CUSA02320.xml"


def localize(src, root, known):
    for item in root.findall("Metadata"):
        item.set("Title", known["Title"][item.get("Title")])
        name = known["Name"][item.get("Name")].replace(" （", "（").replace("，60 帧）", "，最高 60 帧）")
        # Older managers detect frame-rate alternatives by the FPS token.
        if not item.get("NeoRequires") and "60 帧" in name:
            name = "解锁 60 FPS" if name == "60 帧" else name.replace("60 帧", "60 FPS")
        if item.get("NeoRequires") == "120hz" and name.startswith(("120 帧", "DMC3 120 帧", "解锁 120 帧")):
            name = name.replace("120 帧", "120 FPS")
            if name in ("120 FPS", "DMC3 120 FPS"):
                name = "解锁 " + name
        item.set("Name", name)
        if item.get("Note"):
            note = known["Note"][item.get("Note")]
            if re.fullmatch(r"\d+×\d+", note):
                note = "目标分辨率 " + note + "。"
            if src.startswith("TheOrder1886_") and "最高 60 帧" in name:
                note += "请将 PS5 输出设为 2160p。无需同时开启单独的 60 帧补丁。第 6、9 章的快速按键事件如遇卡关，请暂时改用普通 4K。"
            if src.startswith("RedDeadRedemption2_") and "8gib" in item.get("NeoRequires", ""):
                note += "需要 NeoEnabler 的 PS4 Pro 和 8 GiB 模式。帧率上限需单独设置。"
            item.set("Note", note)


def validate(name, root, seen):
    ids = [e.text for e in root.findall("TitleID/ID")]
    if (not ids or len(ids) != len(set(ids)) or seen.intersection(ids) or len(ids) > 64
            or any(not re.fullmatch(r"CUS[AB][0-9]{5}", tid or "") for tid in ids)
            or root.tag != "Patch" or not root.findall("Metadata")):
        raise ValueError(f"Missing or repeated title ID in {name}")
    seen.update(ids)
    keys = set()
    for m in root.findall("Metadata"):
        # Some 120 Hz entries enable only a mode and have an empty PatchList.
        if (not m.get("AppVer") or not m.get("AppElf") or m.find("PatchList") is None
                or (not m.findall("PatchList/Line") and m.get("NeoRequires") != "120hz")):
            raise ValueError(f"{name}: incomplete entry")
        for key, cap in (("Name", 160), ("Title", 160), ("Note", 640)):
            value = m.get(key, "")
            if key == "Note" and not value:
                continue
            if not re.search("[一-鿿]", value) or len(value.encode()) >= cap:
                raise ValueError(f"{name}: invalid {key}: {value}")
        for version in m.get("AppVer").split(","):
            key = (m.get("Title"), m.get("Name"), m.get("AppElf"), version.strip())
            if key in keys:
                raise ValueError(f"{name}: duplicate {key}")
            keys.add(key)



def dump(root):
    ET.indent(root, space="  ")
    return ET.tostring(root, encoding="utf-8", xml_declaration=True) + b"\n"


def read_xml(path):
    if path.is_symlink() or path.stat().st_size > 16 << 20:
        raise ValueError(f"Invalid XML file {path.name}")
    data = path.read_bytes().replace(b"\r\n", b"\n")
    if b"<!DOCTYPE" in data.upper():
        raise ValueError(f"Unexpected DTD in {path.name}")
    return data


def manual():
    # These three tested files are inputs. Never derive a regional edition from
    # a new upstream revision, even if it starts listing the same title ID.
    result = {}
    for tid, path, version, count in (
        (BLOODBORNE, OUTPUT / "Bloodborne_CUSA03023.xml", "01.10", 4),
        ("CUSA06592", OUTPUT / NIER, "01.04", 3),
        (DRAKE, ROOT / "assets/CUSA01399.xml", "01.02", 15),
    ):
        data = read_xml(path)
        root = ET.fromstring(data)
        versions = [m for m in root.findall("Metadata") if version in m.get("AppVer").split(",")
                    and "pro" in m.get("NeoRequires", "").split(",")]
        if [x.text for x in root.findall("TitleID/ID")] != [tid] or len(versions) < count:
            raise ValueError(f"Check custom XML {tid} {version}")
        if path.name == NIER and (len(root.findall("Metadata")) != 4 or
                                  any(m.get("AppVer") != "01.04,1.04" for m in versions)):
            raise ValueError("Expected HK 1.04 and offline Ending E")
        result[tid] = (path.name, data)
    return result


def dictionaries():
    titles = json.loads((ROOT / "tools/titles-zh.json").read_text("utf-8"))
    lines = (ROOT / "src/patch_text_zh.h").read_text("utf-8").splitlines()
    text = dict(json.loads("[" + line.split("{", 1)[1].rsplit("}", 1)[0] + "]")
                for line in lines if line.strip().startswith('{ "'))
    return {"Title": titles, "Name": text, "Note": text}


def catalog(sources, extra):
    protected = manual()
    known = dictionaries()
    for kind, table in known.items():
        known[kind] = {**extra.get(kind, {}), **table}
    files = {name: data for name, data in protected.values()}
    for name, data in sources.items():
        if name in files:
            raise ValueError(f"Upstream filename conflicts with local XML: {name}")
        root = ET.fromstring(data)
        ids = root.find("TitleID")
        if ids is None or not ids.findall("ID"):
            raise ValueError(f"Missing title IDs in {name}")
        for node in ids.findall("ID"):
            if node.text in protected:
                ids.remove(node)
        if not ids.findall("ID"):
            continue
        try:
            localize(name, root, known)
        except KeyError as exc:
            raise ValueError(f"{name} 缺少中文词条，等待翻译后重试 {str(exc)[:120]}") from exc
        if name == DRAKE_SOURCE:
            for m in root.findall("Metadata"):
                if m.get("Note"):
                    m.set("Note", m.get("Note").replace("NeoEnabler 0.3.3 会自动启用第一部的对应选项。",
                                                        "请确认第一部已勾选相同档位。"))
            # Share the existing catalog entry only while it matches the tested
            # Asian XML exactly. Otherwise publish that XML on its own.
            region = copy.deepcopy(root)
            region.find("TitleID").clear()
            ET.SubElement(region.find("TitleID"), "ID").text = DRAKE
            file, custom = protected[DRAKE]
            if dump(region) == custom:
                ET.SubElement(ids, "ID").text = DRAKE
                del files[file]
        files[name] = dump(root)
    seen = set()
    for name, data in files.items():
        validate(name, ET.fromstring(data), seen)
    if len(seen) > 1024 or len(set(n.casefold() for n in files)) != len(files):
        raise ValueError("Too many title IDs or conflicting XML names")
    if not sources or len(files) > 1000:
        raise ValueError("Empty upstream or too many files for the GitHub contents API")
    return files, seen


def index_data(files):
    manifest = []
    for name, blob in sorted(files.items()):
        oid = hashlib.sha1(b"blob %d\0" % len(blob) + blob).hexdigest()
        manifest.append({"sha": oid, "download_url":
                         f"https://raw.githubusercontent.com/lx8s8/NeoEnabler-zh/main/xml-zh/{name}"})
    return (json.dumps(manifest, indent=2) + "\n").encode()


def source_files(directory):
    result = {}
    for path in sorted(directory.glob("*.xml"), key=lambda p: p.name):
        if not re.fullmatch(r"[a-zA-Z0-9_.-]{1,90}\.xml", path.name):
            raise ValueError(f"Invalid filename {path.name}")
        result[path.name] = read_xml(path)
    if len(set(n.casefold() for n in result)) != len(result):
        raise ValueError("Case-insensitive filename conflict")
    return result


def update_game_table(prior, files, seen):
    """Keep the curated rows and refresh only games with new options or IDs."""
    path = ROOT / "docs/GAMES-zh.md"
    doc = path.read_text("utf-8")
    fields = ("Title", "Name", "AppVer", "NeoRequires", "AppElf")

    def summary(xml):
        r = ET.fromstring(xml)
        return ([n.text for n in r.findall("TitleID/ID")],
                [[m.get(k) for k in fields] for m in r.findall("Metadata")])

    for name in sorted(prior.keys() | files.keys()):
        if name in prior and name in files and summary(prior[name]) == summary(files[name]):
            continue
        # The hand-written HK rows describe both the original and repack.
        if name in (NIER, "Bloodborne_CUSA03023.xml"):
            continue
        link = f"(../xml-zh/{name})"
        pattern = r"^\| .*?" + re.escape(link) + r" .*?\n"
        row = ""
        if name in files:
            ids, entries = summary(files[name])
            title = entries[0][0].split(" (")[0]
            if DRAKE in ids or name == DRAKE_SOURCE:
                title = "神秘海域：德雷克合集" + (" · 亚洲版" if name == DRAKE + ".xml" else "")
            if name == "Bloodborne_CUSA00900.xml":
                ids.append(BLOODBORNE)
            versions, modes = [], []
            for _, option, version, requires, _ in entries:
                if not requires or "pro" not in requires:
                    continue
                versions.extend(version.split(","))
                label = option.split("（PS4 Pro 模式")[0].split(" - ")[-1]
                modes.append(label + ("⁸" if "8gib" in requires else ""))
            def display(text):
                return html.escape(text, quote=False).replace("|", "&#124;").replace("\n", " ")
            id_text = "<br>".join(f"`{i}`" for i in ids)
            ver_text = display("、".join(dict.fromkeys(versions)) or "见 XML")
            mode_text = display("、".join(dict.fromkeys(modes)) or "见 XML")
            row = f"| [{display(title)}]{link} | {id_text} | {ver_text} | {mode_text} |\n"
        doc, replaced = re.subn(pattern, lambda _: row, doc, flags=re.M)
        if not replaced:
            doc += row
    doc = re.sub(r"覆盖 \d+ 个游戏 ID", f"覆盖 {len(seen)} 个游戏 ID", doc)
    return doc.encode()


def save(path, data, check):
    if path.is_file() and path.read_bytes().replace(b"\r\n", b"\n") == data:
        return
    if check:
        raise ValueError(f"Run tools/localize_xml.py to refresh {path.name}")
    path.write_bytes(data)


def build(check=False, source=None, dictionary=None):
    current = source_files(ROOT / "xml")
    sources = source_files(source) if source else current
    cache = ROOT / "tools/auto-zh.json"
    extra = json.loads(cache.read_text("utf-8"))
    if dictionary:
        incoming = json.loads(dictionary.read_text("utf-8"))
        for kind in ("Name", "Title", "Note"):
            terms = {m.get(kind) for data in sources.values() for m in ET.fromstring(data).findall("Metadata")}
            for key, value in incoming[kind].items():
                if key in terms:
                    extra[kind].setdefault(key, value)
    files, seen = catalog(sources, extra)
    prior = source_files(OUTPUT)
    if source:
        old_ids = {e.text for d in prior.values() for e in ET.fromstring(d).findall("TitleID/ID")}
        if old_ids - seen:
            raise ValueError(f"Review removed IDs before importing {sorted(old_ids - seen)}")
        # Allow upstream renames, but never remove an unrecognized local file.
        for n in prior.keys() - files.keys():
            if n not in current and n != DRAKE + ".xml":
                raise ValueError(f"Unknown local file {n}")
    elif prior.keys() - files.keys():
        raise ValueError(f"Unexpected files in xml-zh: {sorted(prior.keys() - files.keys())}")
    if source:
        save(ROOT / "docs/GAMES-zh.md", update_game_table(prior, files, seen), check)
        for name, data in sources.items():
            save(ROOT / "xml" / name, data, check)
        for n in current.keys() - sources.keys():
            (ROOT / "xml" / n).unlink()
        for n in prior.keys() - files.keys():
            (OUTPUT / n).unlink()
        save(cache, (json.dumps(extra, ensure_ascii=False, indent=2, sort_keys=True) + "\n").encode(), check)
    for name, data in files.items():
        save(OUTPUT / name, data, check)
    save(ROOT / "assets/xml-zh-index.json", index_data(files), check)
    print(f"{len(files)} Chinese XMLs, {len(seen)} title IDs")
    return files, seen


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--sync", type=Path, help="directory containing the upstream XML snapshot")
    parser.add_argument("--dictionary", type=Path)
    args = parser.parse_args()
    if args.dictionary and not args.sync:
        parser.error("--dictionary requires --sync")
    build(args.check, args.sync, args.dictionary)
