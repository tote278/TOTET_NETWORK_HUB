"""Fetch only ESP32-S3 deployable models, pinned Git blobs and their source documentation."""
import json, hashlib, urllib.request, time, concurrent.futures
from pathlib import Path
REV = "28b6fa8723f207d9c4e25ad2b4944e25fa905049"
BASE = "https://raw.githubusercontent.com/espressif/esp-dl/"+REV+"/"
ROOT = Path(__file__).resolve().parents[1]/"models"
def get(url):
    for i in range(3):
        try:
            with urllib.request.urlopen(url,timeout=45) as r:
                return r.read()
        except OSError:
            if i==2: raise
            time.sleep(i+1)

def fetch(item):
    src = item["path"]
    dest = ROOT/("espdl" if src.endswith(".espdl") else "pretrained")/src.split("/")[1]/Path(src).name
    dest.parent.mkdir(parents=True,exist_ok=True)
    data = dest.read_bytes() if dest.exists() else get(BASE+src)
    blob = hashlib.sha1(b"blob %d\0"%len(data)+data).hexdigest()
    if len(data)!=item["size"] or blob!=item["sha"]:
        raise ValueError(src)
    if not dest.exists(): dest.write_bytes(data)
    return dest,src,blob

def download():
    for sub in ("catalog","benchmarks","custom","tflite"):
        (ROOT/sub).mkdir(parents=True,exist_ok=True)
    cache=ROOT/"pretrained/tree.json"
    cache.parent.mkdir(exist_ok=True)
    if not cache.exists():
        cache.write_bytes(get(f"https://api.github.com/repos/espressif/esp-dl/git/trees/{REV}?recursive=1"))
    tree=json.loads(cache.read_bytes())
    assert tree['sha']==REV and not tree.get("truncated")
    files=[i for i in tree["tree"] if i["path"].startswith("models/") and "/models/s3/" in i["path"] and i["path"].endswith(".espdl")]
    groups={i["path"].split("/")[1] for i in files}
    files += [i for i in tree["tree"] if i["path"].startswith("models/") and i["path"].split("/")[1] in groups and Path(i["path"]).name in ("README.md","LICENSE","idf_component.yml")]
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        return list(pool.map(fetch,files))
import sys, re, struct
TREV="131773e66a9860ae88a32bde952676af4615f338"
EXAMPLES={
    "person_detection":("person_detect_model_data.cc","7e2c73fc1fb57d2be4d78ba4d029d5181e44ac1c",2),
    "hello_world":("model.cc","f04a9f661c66931e6ebf2b72abcb99c4e8b1203f",None),
    "micro_speech":("model.cc","c6b96b2a7cbbe4cb85f5d1b11ea8a01fc9404d76",4),
}
PROFILES={"espdet_pico_224_224_face":3,"pedestrian_detect_pico_s8_v1":4,
    "espdet_pico_224_224_cat":5,"espdet_pico_224_224_dog":6,"espdet_pico_224_224_hand":7,
    "mobilenetv2_0_5_128_128_gesture":8}

def tiny():
    from flatbuffers.table import Table
    from flatbuffers.number_types import Int8Flags
    for name,(file,expected,classes) in EXAMPLES.items():
        url=f"https://raw.githubusercontent.com/espressif/esp-tflite-micro/{TREV}/examples/{name}/main/{file}"
        src=ROOT/"pretrained"/(name+".cc")
        if not src.exists(): src.write_bytes(get(url))
        code=src.read_bytes()
        if hashlib.sha1(b"blob %d\0"%len(code)+code).hexdigest()!=expected: raise ValueError(name)
        data=bytes(int(h,16) for h in re.findall(rb'0x([a-fA-F0-9]{2})',code))
        if data[4:8]!=b'TFL3': raise ValueError(name)
        def child(t,field,i):
            return Table(data,t.Indirect(t.Vector(t.Offset(field))+4*i))
        model=Table(data,struct.unpack_from('<I',data)[0])
        graph=child(model,8,0)
        tensor=child(graph,4,struct.unpack_from('<i',data,graph.Vector(graph.Offset(6)))[0])
        field=tensor.Offset(4)
        shape=list(struct.unpack_from('<%di'%tensor.VectorLen(field),data,tensor.Vector(field)))
        fmt={9:'INT8',0:'FLOAT32',3:'UINT8'}.get(tensor.GetSlot(6,0,Int8Flags))
        path=ROOT/"tflite"/(name+'.tflite')
        path.write_bytes(data)
        yield dict(id=name,name=name,source=url,commit=TREV,git_blob=expected,license="Apache-2.0",
                   runtime="TFLite Micro",input_shape=shape,input_format={'person_detection':'grayscale','micro_speech':'audio features','hello_world':'scalar'}[name],
                   quantization=fmt,classes=classes,benchmark=None,psram=None,compatibility="HOST_ONLY",**common(path))

def common(p):
    return dict(local=p.relative_to(ROOT.parent).as_posix(),bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest(),
                chip="ESP32-S3",ram=None,stages=["DOWNLOADED","VERIFIED"],hardware_tested=False)

def catalog(files):
    sys.path.insert(0,str(ROOT.parent/"managed_components/espressif__esp-dl"))
    from spec import fbs
    for p,src,blob in files:
        if p.suffix!=".espdl":continue
        group=p.parent.name
        ref=ROOT/"pretrained"/group
        meta=(ref/"idf_component.yml").read_text(encoding="utf8")
        if 'license: "MIT"' not in meta: raise ValueError(group)
        readme=(ref/"README.md").read_text(encoding="utf8")
        nodes,_,values=fbs.parse_espdl_graphs(p)[0]
        vi=values[nodes[0]['inputs'][0]]
        if vi["dtype"]!=3 or not vi["dims"]: raise ValueError(p)
        classes={"coco_detect":80,"coco_seg":80,"yolo26":80,"imagenet_cls":1000,
                 "hand_gesture_recognition":11,"human_face_recognition":None,"person_reid":None}.get(group,1)
        code=PROFILES.get(p.stem)
        compat="EMBED_CANDIDATE" if code==3 else "RAM_ONLY" if code==8 else "RAM_CANDIDATE" if code else "BLOCKED_STORAGE" if p.stat().st_size>730000 else "NO_ADAPTER"
        yield dict(id=p.stem,name=group,source=BASE+src,commit=REV,git_blob=blob,license="MIT (component; review upstream weights)",
            runtime="ESP-DL 3.3.16",input_shape=vi["dims"],input_format="NHWC",quantization="INT8",classes=classes,
            psram="16 MB reference board" if group=="yolo26" else None,
            benchmark="https://github.com/espressif/esp-dl/blob/"+REV+"/models/"+group+"/README.md",
            reference_s3=[line.strip() for line in readme.splitlines() if re.search(r'_s3\s*\|',line,re.I)],
            compatibility=compat,adapter=code,**common(p))

if __name__=="__main__":
    rows=list(catalog(download()))+list(tiny())
    dest=ROOT/"catalog/MODEL_CATALOG.json"
    dest.write_text(json.dumps(rows,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    print(len(rows),sum(row['bytes'] for row in rows))
