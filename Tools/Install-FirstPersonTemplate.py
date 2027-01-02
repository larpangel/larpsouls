"""Install the official, locally installed UE5.9 first-person pose assets.
No download, no third-party binaries in source control. Run from project root:
python Tools/Install-FirstPersonTemplate.py --engine "C:/Program Files/Epic Games/UE_5.9"
"""
import argparse
import hashlib
from pathlib import Path
import shutil
parser=argparse.ArgumentParser()
parser.add_argument("--engine",required=True,type=Path,help="Unreal Engine 5.9 install directory")
parser.add_argument("--project",type=Path,default=Path(__file__).resolve().parent.parent)
args=parser.parse_args()
root=args.project.resolve()
if not (root/"Larpsouls.uproject").is_file():
    raise SystemExit("Not Larpsouls project root")
source=args.engine.resolve()/"Templates/TP_FirstPerson/Content/FirstPerson/Anims"
dest=root/"Content/FirstPerson/Anims"
names=("ABP_FP_Copy.uasset","CtrlRig_FPWarp.uasset")
def hash_file(path):return hashlib.sha256(path.read_bytes()).hexdigest()
for name in names:
    if not (source/name).is_file():
        raise SystemExit(f"Official installed template asset missing: {name}. Install UE template content in Epic Launcher.")
    if (dest/name).exists() and hash_file(dest/name)!=hash_file(source/name):
        raise SystemExit(f"Existing destination differs: {name}; refusing to overwrite.")
dest.mkdir(parents=True,exist_ok=True)
for name in names:
    if not (dest/name).exists():shutil.copy2(source/name,dest/name)
    assert hash_file(dest/name)==hash_file(source/name)
    print(f"{name} sha256={hash_file(dest/name)}")
exclude=root/".git/info/exclude"
if exclude.is_file():
    previous=exclude.read_text(encoding="utf-8-sig")
    rules=[f"/Content/FirstPerson/Anims/{n}" for n in names]
    missing=[x for x in rules if x not in previous.splitlines()]
    if missing:
        with exclude.open("a",encoding="utf-8") as f:f.write("\n"+"\n".join(missing)+"\n")
print("Verified 2 local template assets. Never commit these .uasset binaries.")
