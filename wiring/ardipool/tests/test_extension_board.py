import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SCHEMATIC = ROOT / "wiring/ardipool/extensionBoard.kicad_sch"


class ExtensionBoardNetlistTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._tmp = tempfile.TemporaryDirectory()
        xml = Path(cls._tmp.name) / "extensionBoard.xml"
        subprocess.run(
            [
                "kicad-cli", "sch", "export", "netlist", "--format", "kicadxml",
                "--output", str(xml), str(SCHEMATIC),
            ],
            check=True,
            capture_output=True,
            text=True,
        )
        cls.root = ET.parse(xml).getroot()

    @classmethod
    def tearDownClass(cls):
        cls._tmp.cleanup()

    @classmethod
    def components(cls):
        return {
            c.attrib["ref"]: c.findtext("value")
            for c in cls.root.find("components").findall("comp")
        }

    @classmethod
    def nodes(cls, name):
        net = next(
            n for n in cls.root.find("nets").findall("net")
            if n.attrib["name"] == name
        )
        return {(n.attrib["ref"], n.attrib["pin"]) for n in net.findall("node")}

    def test_component_set_and_u1_value(self):
        refs = self.components()
        self.assertEqual(len(refs), 23)
        self.assertTrue({"J4", "J5", "R4", "R5", "R6", "R7"}.isdisjoint(refs))
        self.assertEqual(refs["U1"], "SN74HCT125N")

    def test_gpa_channels_reach_u1_and_pullups(self):
        expected = {
            "GPA0": {("J3", "11"), ("U1", "2"), ("R8", "2")},
            "GPA1": {("J3", "12"), ("U1", "5"), ("R9", "2")},
            "GPA2": {("J3", "13"), ("U1", "9"), ("R10", "2")},
            "GPA3": {("J3", "14"), ("U1", "12"), ("R11", "2")},
        }
        for name, nodes in expected.items():
            with self.subTest(name=name):
                self.assertEqual(self.nodes(name), nodes)
        vin = self.nodes("VIN_5V")
        for ref in ("R8", "R9", "R10", "R11"):
            self.assertIn((ref, "1"), vin)

    def test_relay_outputs_reach_j12_without_output_pullups(self):
        expected = {
            "IN1": {("U1", "3"), ("J12", "2")},
            "IN2": {("U1", "6"), ("J12", "3")},
            "IN3": {("U1", "8"), ("J12", "4")},
            "IN4": {("U1", "11"), ("J12", "5")},
        }
        for name, nodes in expected.items():
            with self.subTest(name=name):
                self.assertEqual(self.nodes(name), nodes)

    def test_u1_power_enable_and_no_legacy_nets(self):
        gnd = self.nodes("GND")
        required_gnd = {("U1", p) for p in ("1", "4", "7", "10", "13")}
        self.assertTrue(required_gnd.issubset(gnd))
        self.assertIn(("U1", "14"), self.nodes("VIN_5V"))
        names = {n.attrib["name"] for n in self.root.find("nets").findall("net")}
        self.assertFalse(any(
            name.startswith("BUF_A")
            or "TXS0108E" in name
            or name.startswith("unconnected-(J4-")
            or name.startswith("unconnected-(J5-")
            for name in names
        ))


if __name__ == "__main__":
    unittest.main()
