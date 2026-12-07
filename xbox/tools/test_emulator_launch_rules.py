"""Regression tests for original-Xbox emulator catalog handoffs."""
import io
import runpy
import unittest
import zipfile
from pathlib import Path

from emustation_library import import_lists, surreal_ready

disc_payload = runpy.run_path(str(Path(__file__).with_name("index-emulators.py")))["disc_payload"]


class Files:
    def __init__(self, files):
        self.files = files

    def names(self, folder):
        prefix = folder + "/"
        return sorted({p[len(prefix):].split("/")[0] for p in self.files if p.startswith(prefix)})

    def cwd(self, folder):
        self.folder = folder

    def retrbinary(self, cmd, write, blocksize=8192):
        write(self.files[self.folder + "/" + cmd.removeprefix("RETR ")])

    def voidcmd(self, cmd):
        assert cmd == "TYPE I"

    def size(self, name):
        return len(self.files[self.folder + "/" + name])


class LaunchRules(unittest.TestCase):
    def test_installed_pairs_and_crc(self):
        def item(title, arg):
            return (f'<item id="0">\n<name>{title}</name>\n<synopsis>B & C < D</synopsis>\n'
                    f'<onclick>RunScript(special://emustation_scripts/launcher.py,core.xbe,{arg},,0)</onclick>\n</item>\n')
        xml = item("A & B", "a,b.zip") + item("Absent", "absent.zip") + item("Escape", "../a,b.zip")
        data = Files({"/app/gamelists/snes/gamelist.xml": xml.encode(),
                      "/app/gamelists/n64/gamelist.xml": (item("Good", "game.zip-CRC-FE001234") +
                                                         item("Bad CRC", "game.zip-CRC-xxxx")).encode(),
                      "/E/emu/snes/Core.xbe": b"", "/G/media/snes/A,B.zip": b"",
                      "/E/emu/n64/surreal.ini": b"Rom Path=G:/MEDIA/n64",
                      "/E/TDATA/64ce64ce/surreal-ce.ini": b"PathRoms=G:/media/n64/",
                      "/E/emu/n64/core.xbe": b"", "/G/media/n64/game.zip": b""})
        rows = list(import_lists(data, data.names, "/app", "/E/emu", "/G/media"))
        self.assertCountEqual(rows, [("Super Nintendo", "A & B", "/G/media/snes/A,B.zip",
                                      "/E/emu/snes/Core.xbe", "absolute"),
                                     ("Nintendo 64", "Good", "/G/media/n64/game.zip",
                                      "/E/emu/n64/core.xbe", "surreal64:fe001234")])

        data.files["/E/TDATA/64ce64ce/surreal-ce.ini"] = b"PathRoms=D:/Roms/"
        self.assertFalse(surreal_ready(data, "/E/emu/n64", "/G/media/n64"))
        self.assertEqual([r[0] for r in import_lists(data, data.names, "/app", "/E/emu", "/G/media")],
                         ["Super Nintendo"])

    def test_shared_n64_directory_resolves_only_one_matching_install(self):
        xml = b"<item id='1'>\n<name>Airboarder</name>\n<onclick>RunScript(special://emustation_scripts/launcher.py,default.xbe,Air.zip-CRC-27C425D0,,7)</onclick>\n</item>"
        base = "/F/Emulators/Standalone"
        data = Files({"/app/gamelists/n64/gamelist.xml": xml,
                      "/E/emu/n64/default.xbe": b"", "/E/emu/n64/surreal.ini": b"Rom Path=G:/media/n64",
                      "/G/media/n64/Air.zip": b"", "/E/TDATA/64ce64ce/surreal-ce.ini": b"PathRoms=D:/Roms",
                      base+"/default.xbe": b"", base+"/Roms/AIR.zip": b"",
                      base+"/surreal.ini": b"Rom Path=D:/Roms\n[27C425D0-8C2D99C1-C:50]\nGame Name=Air"})
        def matches():
            return list(import_lists(data, data.names, "/app", "/E/emu", "/G/media"))
        self.assertEqual(matches(), [("Nintendo 64", "Airboarder", base+"/Roms/AIR.zip",
                                      base+"/default.xbe", "surreal64:27c425d0")])
        original = data.files[base+"/surreal.ini"]
        data.files[base+"/surreal.ini"] = original.replace(b"27C425D0", b"12345678")
        self.assertEqual(matches(), [])
        data.files[base+"/surreal.ini"] = original
        for key, val in list(data.files.items()):
            if key.startswith(base+"/"):
                data.files[key.replace(base, base+"2", 1)] = val
        self.assertEqual(matches(), [])

    def test_disc_media_and_fallbacks(self):
        base = "/F/Emu"
        sheet = base + "/roms/PCD_Test/MP3.cue"
        marker = base + "/roms/PCD_Test.zip"
        empty = io.BytesIO()
        with zipfile.ZipFile(empty, "w"):
            pass
        files = {marker: empty.getvalue(), sheet: b'FILE "one.iso" BINARY\nFILE "two.wav" WAVE\n',
                 base + "/roms/PCD_Test/one.iso": b"data", base + "/roms/PCD_Test/two.wav": b"audio"}
        data = Files(files)
        core = r"F:\Emu\PCEcore.xbe"
        def resolve(known=True):
            return disc_payload(data, data.names, "PC Engine CD", r"F:\Emu\roms\PCD_Test.zip",
                                r"F:\Emu\default.xbe", {core: known})
        self.assertEqual(resolve(), (r"F:\Emu\roms\PCD_Test\MP3.cue", core, "pointer"))
        self.assertIsNone(resolve(False))
        files[marker] = b"not a marker"
        self.assertIsNone(resolve())
        files[marker] = b""
        files[sheet + ".cue"] = files[sheet]
        self.assertIsNone(resolve())
        del files[sheet + ".cue"], files[base + "/roms/PCD_Test/two.wav"]
        self.assertIsNone(resolve())


if __name__ == "__main__":
    unittest.main()
