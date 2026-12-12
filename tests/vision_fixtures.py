"""Host-only JPEG fixtures. Does not provide a backend to the board."""
from pathlib import Path
import cv2
import numpy as np
import json, sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"managed_components/espressif__esp-dl"))
from spec.fbs import parse_espdl_graphs

def check_graphs():
    found=set()
    for m in json.loads((root/"models/catalog/MODEL_CATALOG.json").read_text(encoding="utf8")):
        adapter=m.get("adapter")
        if not adapter:continue
        nodes,_,shapes=parse_espdl_graphs(root/m['local'])[0]
        outputs={x for n in nodes for x in n['outputs']}-{x for n in nodes for x in n['inputs']}
        if adapter==8:
            assert outputs=={"output"} and shapes["output"]["dims"]==[1,11]
        else:
            prefix="bbox" if adapter==4 else "box"
            for i,w in enumerate([28,14,7]):
                for key,n in [(prefix,32 if adapter==4 else 4),("score",1)]:
                    name=key+str(i)
                    assert name in outputs and shapes[name]["dims"]==[1,w,w,n] and shapes[name]["dtype"]==3
        found.add(adapter)
    assert found==set(range(3,9))

def write_frame(img,name,out):
    dest=out/(name+".jpg")
    assert cv2.imwrite(str(dest),img,[cv2.IMWRITE_JPEG_QUALITY,80])
    data=dest.read_bytes()
    assert data[:2]==b"\xff\xd8" and data[-2:]==b"\xff\xd9" and len(data)<=65536
    decoded=cv2.imread(str(dest))
    assert img.shape==decoded.shape
    with (out/"frames.rgb").open("ab") as f:
        f.write(cv2.cvtColor(decoded,cv2.COLOR_BGR2RGB).tobytes())

if __name__=="__main__":
    check_graphs()
    out=root/".local/vision-fixtures"
    out.mkdir(exist_ok=True)
    (out/"frames.rgb").write_bytes(b"")
    for w,h in [(160,120),(320,240)]:
        for i,color in enumerate([(0,0,255),(0,255,0),(255,0,0),(255,255,255)]):
            for step in range(3):
                bgr=np.full((h,w,3),15,np.uint8)
                x=w*(4+step*2)//10
                if step<2:bgr[h//4:3*h//4,x:x+w//5]=color
                write_frame(bgr,f"{w}-{i}-{step}",out)
        qr=cv2.QRCodeEncoder_create().encode("TOTET")
        scale=(h-16)//qr.shape[0]
        side=qr.shape[0]*scale
        qr=cv2.resize(qr,(side,side),interpolation=cv2.INTER_NEAREST)
        gray=np.full((h,w),255,np.uint8)
        x,y=(w-side)//2,(h-side)//2
        gray[y:y+side,x:x+side]=qr
        write_frame(cv2.cvtColor(gray,cv2.COLOR_GRAY2BGR),f"{w}-qr",out)
    print("PASS 6 ESP-DL output contracts and 26 JPEG fixtures")
