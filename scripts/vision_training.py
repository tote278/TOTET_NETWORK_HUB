"""Local dataset preparation and explicit ESP-Detection opt-in. Never contact the board."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from zipfile import ZipFile, ZIP_DEFLATED
from PIL import Image

DETECTION_REV="28de5902a357d99dd9a5db0f52905255641c5a78"
ROOT=Path(__file__).resolve().parents[1]
DL=ROOT/'managed_components/espressif__esp-dl'
def validate_label(line, classes):
    fields=line.split()
    if len(fields)!=5 or not fields[0].isdigit() or int(fields[0])>=classes:
        raise ValueError("Bad class or YOLO field count")
    x,y,w,h=map(float,fields[1:])
    if not (w>0 and h>0 and 0<=x-w/2 and x+w/2<=1 and 0<=y-h/2 and y+h/2<=1):
        raise ValueError("Invalid bounding box")

def prepare(root,names):
    if not all(names) or len(set(names))!=len(names):raise ValueError("Class list")
    counts={}
    hashes=set()
    for split in ("train","val"):
        images=sorted((root/"images"/split).glob("*.jpg"))
        files={p.stem for p in (root/"labels"/split).glob("*.txt")}
        if not images or {p.stem for p in images}!=files:raise ValueError("Unmatched labels: "+split)
        for p in images:
            with Image.open(p) as image:
                if image.format!="JPEG" or image.mode!="RGB":raise ValueError("RGB JPEG required")
                image.verify()
            digest=hashlib.sha256(p.read_bytes()).digest()
            if digest in hashes:raise ValueError("Duplicate sample")
            hashes.add(digest)
            for line in (root/"labels"/split/(p.stem+".txt")).read_text().splitlines():
                validate_label(line,len(names))
        counts[split]=len(images)
    calib=root/"calibration"
    calib.mkdir(exist_ok=True)
    samples=sorted((root/"images/train").glob("*.jpg"))
    chosen=[samples[i*len(samples)//min(128,len(samples))] for i in range(min(128,len(samples)))]
    if {f.name for f in calib.iterdir()}-{f.name for f in chosen}:raise ValueError("Stale calibration directory")
    for p in chosen:shutil.copyfile(p,calib/p.name)
    spec=dict(path=root.as_posix(),train="images/train",val="images/val",names=names,nc=len(names))
    (root/"data.yaml").write_text(json.dumps(spec,indent=2),encoding="utf8")
    return counts

def package(model,labels,license_name):
    if not license_name:raise ValueError("Supply license")
    req=model.with_suffix(".req.yml")
    subprocess.run([sys.executable,str(DL/"spec/resolve.py"),"--target","esp32s3","--espdl",str(model),"-o",str(req)],check=True)
    sys.path.insert(0,str(DL))
    from spec.fbs import parse_espdl_graphs
    nodes,_,info=parse_espdl_graphs(model)[0]
    vi=info[nodes[0]["inputs"][0]]
    if vi["dtype"]!=3 or vi["dims"]!=[1,224,224,3]:raise ValueError("Expected INT8 NHWC 224")
    data=model.read_bytes()
    manifest=dict(id=model.stem,classes=labels,chip="ESP32-S3",runtime="ESP-DL",input=vi,license=license_name,
                  sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),status="REVIEW_REQUIRED",trainer=DETECTION_REV)
    with ZipFile(model.with_suffix(".zip"),"x",ZIP_DEFLATED) as z:
        z.write(req,req.name)
        z.writestr(model.name,data)
        z.writestr("manifest.json",json.dumps(manifest,indent=2))

def train(repo,root,epochs,labels,license_name):
    if not license_name or not 1<=epochs<=100:raise ValueError("Set license and epochs")
    if len(list((root/"calibration").glob("*.jpg")))<32:raise ValueError("Need 32+ training samples for calibration")
    if subprocess.check_output(["git","-C",str(repo),"rev-parse","HEAD"],text=True).strip()!=DETECTION_REV:
        raise ValueError("Review ESP-Detection revision")
    os.chdir(repo)
    sys.path.insert(0,str(repo))
    from train import Train
    from deploy.export import Export
    from deploy.quantize import quant_espdet
    result=Train(None,str(root/"data.yaml"),[224,224],epochs=epochs,batch=4,device="cpu",project=str(root/"runs"))
    pt=Path(result.save_dir)/"weights/best.pt"
    Export(str(pt),[224,224])
    target=pt.with_suffix(".espdl")
    quant_espdet(onnx_path=str(pt.with_suffix(".onnx")),target="esp32s3",num_of_bits=8,device="cpu",
                 batchsz=1,imgsz=[224,224],calib_dir=str(root/"calibration"),espdl_model_path=str(target))
    package(target,labels,license_name)

if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("dataset",type=Path)
    ap.add_argument("--labels",nargs="+",required=True)
    ap.add_argument("--license")
    ap.add_argument("--train",type=Path,help="Explicit path to reviewed ESP-Detection checkout")
    ap.add_argument("--epochs",type=int,default=1)
    args=ap.parse_args()
    root=args.dataset.resolve()
    print(prepare(root,args.labels))
    if args.train:train(args.train.resolve(),root,args.epochs,args.labels,args.license)
