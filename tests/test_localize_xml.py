"""Run a complete upstream import in an isolated copy with no network."""
import contextlib
import io
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import localize_xml as neo


class ImportTests(unittest.TestCase):
    def setUp(self):
        td = TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.base = Path(td.name)
        for name in ("xml", "xml-zh"):
            shutil.copytree(ROOT / name, self.base / name)
        for name in ("tools/titles-zh.json", "tools/auto-zh.json", "src/patch_text_zh.h",
                     "assets/CUSA01399.xml", "assets/xml-zh-index.json", "docs/GAMES-zh.md"):
            dest = self.base / name
            dest.parent.mkdir(exist_ok=True)
            shutil.copyfile(ROOT / name, dest)
        self.source = self.base / "english"
        self.output = self.base / "xml-zh"
        self.dict = self.base / "neo.json"
        self.dict.write_text(json.dumps({"Title": {"Test Game": "测试游戏 (Test Game)"},
                                         "Name": {"Test mode": "测试模式"},
                                         "Note": {"Some text": "保留说明"}}), encoding="utf8")
        shutil.copytree(self.base / "xml", self.source)
        self.enterContext(patch.object(neo, "ROOT", self.base))
        self.enterContext(patch.object(neo, "OUTPUT", self.output))
        self.enterContext(contextlib.redirect_stdout(io.StringIO()))

    def add_game(self, ids):
        file = self.source / "Game_CUSA99999.xml"
        file.write_text('<Patch><TitleID>' + "".join(f"<ID>{tid}</ID>" for tid in ids) +
                        '</TitleID><Metadata Title="Test Game" Name="Test mode" Note="Some text" '
                        'AppVer="01.01" AppElf="test" NeoRequires="pro" Author="test">'
                        '<PatchList><Line Type="bytes" Address="0" Value="01" /></PatchList>'
                        '</Metadata></Patch>', encoding="utf8")
        return file

    def test_no_change_and_new_game_roundtrip(self):
        baseline, ids = neo.build(check=True)
        self.assertEqual(neo.build(source=self.source, dictionary=self.dict), (baseline, ids))
        game = self.add_game(["CUSA99999", *("CUSA03023", "CUSA06592", "CUSA01399")])
        xml, new_ids = neo.build(source=self.source, dictionary=self.dict)
        self.assertEqual(new_ids, ids | {"CUSA99999"})
        root = ET.fromstring(xml[game.name])
        self.assertEqual([i.text for i in root.findall("TitleID/ID")], ["CUSA99999"])
        node = root.find("Metadata")
        self.assertEqual((node.get("Title"), node.get("Name"), node.get("Note")),
                         ("测试游戏 (Test Game)", "测试模式", "保留说明"))
        self.assertEqual(node.find("PatchList/Line").attrib,
                         ET.parse(game).find("Metadata/PatchList/Line").attrib)
        self.assertTrue(all(xml[name] == data for name, data in baseline.items()))
        self.assertIn("CUSA99999", (self.base / "docs/GAMES-zh.md").read_text("utf8"))
        self.assertEqual(neo.build(check=True), (xml, new_ids))
        self.assertEqual(neo.build(source=self.source, dictionary=self.dict), (xml, new_ids))

    def test_different_source_cannot_change_local_editions(self):
        before = neo.manual()
        for name in (neo.DRAKE_SOURCE, "Bloodborne_CUSA00900.xml"):
            file = self.source / name
            root = ET.parse(file)
            root.find("Metadata/PatchList/Line").set("Value", "01")
            root.write(file, encoding="utf8")
        generated, _ = neo.build(source=self.source, dictionary=self.dict)
        for name, data in before.values():
            self.assertEqual(generated[name], data)
        self.assertNotIn(b"CUSA01399", generated[neo.DRAKE_SOURCE])
        self.assertNotIn(b"CUSA03023", generated["Bloodborne_CUSA00900.xml"])
        neo.build(check=True)

    def test_missing_text_duplicate_and_removed_ids_fail_before_publishing(self):
        before = neo.source_files(self.output)
        new = self.add_game(["CUSA99999"])
        with self.assertRaisesRegex(ValueError, "缺少中文词条"):
            neo.build(source=self.source)
        self.add_game(["CUSA99999", "CUSA99999"])
        with self.assertRaisesRegex(ValueError, "repeated title ID"):
            neo.build(source=self.source, dictionary=self.dict)
        new.unlink()
        (self.source / "AlienIsolation_CUSA00363.xml").unlink()
        with self.assertRaisesRegex(ValueError, "removed IDs"):
            neo.build(source=self.source, dictionary=self.dict)
        self.assertEqual(before, neo.source_files(self.output))
        neo.build(check=True)
