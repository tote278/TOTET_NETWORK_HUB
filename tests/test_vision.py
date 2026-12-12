import json, hashlib, unittest, tempfile
from pathlib import Path
from PIL import Image
from scripts.vision_training import prepare,validate_label
ROOT=Path(__file__).resolve().parents[1]

class VisionTests(unittest.TestCase):
    def test_labels(self):
        validate_label("0 .5 .5 1 1",1)
        for line in ("1 .1 .1 .2 .2","0 nan .1 .5 .5","0 .4 .5 0 .1","0 .1 .5 .5 .2"):
            with self.assertRaises(ValueError):validate_label(line,1)

    def test_calibration_train_only(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            for i,s in enumerate(("train","val")):
                for folder in ("images","labels"):(root/folder/s).mkdir(parents=True)
                Image.new("RGB",(160,120),(i*200,50,50)).save(root/"images"/s/(s+".jpg"))
                (root/"labels"/s/(s+".txt")).write_text("0 .5 .5 .25 .25")
            self.assertEqual(prepare(root,["red"]),dict(train=1,val=1))
            self.assertEqual([p.name for p in (root/"calibration").iterdir()],["train.jpg"])

    def test_pinned_catalog(self):
        rows=json.loads((ROOT/"models/catalog/MODEL_CATALOG.json").read_text(encoding="utf8"))
        self.assertEqual(len({m["id"] for m in rows}),25)
        pins=(ROOT/"components/vision/pinned.inc").read_text()
        for m in rows:
            p=ROOT/m['local']
            if p.exists():
                self.assertEqual(hashlib.sha256(p.read_bytes()).hexdigest(),m['sha256'])
            if m.get('adapter'):
                pattern=','.join("0x%02x"%b for b in bytes.fromhex(m["sha256"]))
                self.assertIn('[%d]={%d,{%s}}'%(m["adapter"],m["bytes"],pattern),pins)

    def test_removed_devices(self):
        src=(ROOT/"slave/src/peripherals.cpp").read_text()
        self.assertIn("HasTcs3200=false",src)
        self.assertIn("if (!HasTcs3200) next &= ~IOT_COLOR",src)
        self.assertIn("if (HasTcs3200 && (settings.enabled&IOT_COLOR))",src)
        self.assertIn("if (!HasTcs3200 && (mask&IOT_COLOR))",src)
        self.assertIn("#ifdef TOTET_HAS_HW479",(ROOT/"components/rgb_light/rgb_light.c").read_text())
