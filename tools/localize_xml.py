"""Build the zh XML library from the original XML and the panel's translation table."""
import argparse
import copy
import hashlib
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


def localize(src, titles, text):
    root = ET.parse(src).getroot()
    for item in root.findall("Metadata"):
        item.set("Title", titles[item.get("Title")])
        name = text[item.get("Name")].replace(" （", "（").replace("，60 帧）", "，最高 60 帧）")
        # Older managers detect frame-rate alternatives by the FPS token.
        if not item.get("NeoRequires") and "60 帧" in name:
            name = "解锁 60 FPS" if name == "60 帧" else name.replace("60 帧", "60 FPS")
        if item.get("NeoRequires") == "120hz" and name.startswith(("120 帧", "DMC3 120 帧", "解锁 120 帧")):
            name = name.replace("120 帧", "120 FPS")
            if name in ("120 FPS", "DMC3 120 FPS"):
                name = "解锁 " + name
        item.set("Name", name)
        if item.get("Note"):
            note = text[item.get("Note")]
            if re.fullmatch(r"\d+×\d+", note):
                note = "目标分辨率 " + note + "。"
            if src.name.startswith("TheOrder1886_") and "最高 60 帧" in name:
                note += "请将 PS5 输出设为 2160p。无需同时开启单独的 60 帧补丁。第 6、9 章的快速按键事件如遇卡关，请暂时改用普通 4K。"
            if src.name.startswith("RedDeadRedemption2_") and "8gib" in item.get("NeoRequires", ""):
                note += "需要 NeoEnabler 的 PS4 Pro 和 8 GiB 模式。帧率上限需单独设置。"
            item.set("Note", note)
    return root


def split_bloodborne(root):
    # The 1.10 repack was tested on one title ID only.
    ids = root.find("TitleID")
    ids.remove(ids.find(f"ID[.='{BLOODBORNE}']"))
    hk = copy.deepcopy(root)
    hk.find("TitleID").clear()
    ET.SubElement(hk.find("TitleID"), "ID").text = BLOODBORNE
    for item in hk.findall("Metadata"):
        if item.get("AppVer") == "01.09" and item.get("NeoRequires", "").startswith("pro"):
            alias = copy.deepcopy(item)
            alias.set("AppVer", "01.10,1.10")
            alias.set("Name", "【1.10 实验 · 沿用 1.09】" + item.get("Name"))
            hk.append(alias)
    return hk


def add_drake_asia(root):
    # Keep the same per-game settings keys and patch lists as the locally tested XML.
    ids = root.find("TitleID")
    if not any(node.text == DRAKE for node in ids.findall("ID")):
        ET.SubElement(ids, "ID").text = DRAKE
    entries = root.findall("Metadata")
    for elf in ("eboot.bin", "big2-ps4_Shipping.elf", "big3-ps4_Shipping.elf"):
        group = [m for m in entries if m.get("AppElf") == elf]
        if len(group) != 5 or any(m.get("AppVer") != "01.02" for m in group):
            raise ValueError(f"Review {DRAKE} compatibility for {elf}")
    if len(entries) != 15:
        raise ValueError(f"Review the new collection options before including {DRAKE}")
    for m in entries:
        note = m.get("Note", "").replace("NeoEnabler 0.3.3 会自动启用第一部的对应选项。",
                                         "请确认第一部已勾选相同档位。")
        if "4K" in m.get("Name") and m.get("NeoRequires") == "pro":
            note = "亚洲版曾在仅开第一部普通 4K 时切换第三部闪退。切换前请退出合集，给要玩的作品和第一部选同档。"+note
        m.set("Note", note)


def validate(name, root, seen):
    ids = [e.text for e in root.findall("TitleID/ID")]
    if not ids or not root.findall("Metadata") or seen.intersection(ids):
        raise ValueError(f"Missing or repeated title ID in {name}")
    seen.update(ids)
    keys = set()
    for m in root.findall("Metadata"):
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


def build(check):
    titles = json.loads((ROOT / "tools/titles-zh.json").read_text("utf-8"))
    lines = (ROOT / "src/patch_text_zh.h").read_text("utf-8").splitlines()
    text = dict(json.loads("[" + line.split("{", 1)[1].rsplit("}", 1)[0] + "]")
                for line in lines if line.strip().startswith('{ "'))
    files = {}
    for src in sorted((ROOT / "xml").glob("*.xml")):
        root = localize(src, titles, text)
        if src.name == "Bloodborne_CUSA00900.xml":
            files[f"Bloodborne_{BLOODBORNE}.xml"] = split_bloodborne(root)
        if src.name == DRAKE_SOURCE:
            add_drake_asia(root)
        files[src.name] = root
    seen = set()
    for name, root in files.items():
        validate(name, root, seen)
        ET.indent(root, space="  ")
        out = ET.tostring(root, encoding="utf-8", xml_declaration=True) + b"\n"
        path = OUTPUT / name
        if check:
            if path.read_bytes().replace(b"\r\n", b"\n") != out:
                raise ValueError(f"Run tools/localize_xml.py to update {name}")
        else:
            path.write_bytes(out)
    # Offer a one-ID copy for offline users without listing the same game twice in xml-zh.
    single = copy.deepcopy(files[DRAKE_SOURCE])
    single.find("TitleID").clear()
    ET.SubElement(single.find("TitleID"), "ID").text = DRAKE
    ET.indent(single, space="  ")
    standalone = ROOT / "assets" / f"{DRAKE}.xml"
    data = ET.tostring(single, encoding="utf-8", xml_declaration=True) + b"\n"
    if check:
        if not standalone.is_file() or standalone.read_bytes().replace(b"\r\n", b"\n") != data:
            raise ValueError(f"Refresh {standalone.name} with tools/localize_xml.py")
    else:
        standalone.write_bytes(data)
    # The HK edition has its own game layout and must never be derived from 1.06/1.07.
    hk = ET.parse(OUTPUT / NIER).getroot()
    validate(NIER, hk, seen)
    options = hk.findall("Metadata[@NeoRequires='pro']")
    if ([e.text for e in hk.findall("TitleID/ID")] != ["CUSA06592"]
            or len(hk.findall("Metadata")) != 4 or len(options) != 3
            or any(m.get("AppVer") != "01.04,1.04" for m in options)):
        raise ValueError("Expected HK 1.04 and offline Ending E")
    if {p.name for p in OUTPUT.glob("*.xml")} != set(files) | {NIER}:
        raise ValueError("Unexpected files in xml-zh")
    # The console can use the raw index when the GitHub Contents API is unreachable.
    # Match the API's git blob IDs so switching sources never invalidates the cache.
    manifest = []
    # WindowsPath and PosixPath sort mixed-case file names differently.
    for path in sorted(OUTPUT.glob("*.xml"), key=lambda p: p.name):
        blob = path.read_bytes().replace(b"\r\n", b"\n")
        oid = hashlib.sha1(b"blob %d\0" % len(blob) + blob).hexdigest()
        manifest.append({"sha": oid, "download_url":
                         f"https://raw.githubusercontent.com/lx8s8/NeoEnabler-zh/main/xml-zh/{path.name}"})
    index = ROOT / "assets/xml-zh-index.json"
    data = json.dumps(manifest, indent=2) + "\n"
    if check:
        if not index.exists() or index.read_text("utf-8") != data:
            raise ValueError("Run tools/localize_xml.py to refresh the raw patch index")
    else:
        index.write_text(data, encoding="utf-8", newline="\n")
    print(f"{len(files)+1} Chinese XMLs, {len(seen)} title IDs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    build(parser.parse_args().check)
