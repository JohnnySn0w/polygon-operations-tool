"""Check a pinned portable kit, create a draft and publish only verified assets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile

REPOSITORY = "JohnnySn0w/polygon-operations-tool"
SEED = "v0.1.0-beta.2"
SEED_HASH = "f304737cff7e58fc8d0590b9181dc2109b711776ef38446b62367db0a55203a8"
LAB = "Polygon-Operations-Lab.zip"
TAG = r"v[0-9]+\.[0-9]+\.[0-9]+-beta\.[0-9]+"
REQUIRED = {"Polygon.com", "polygon.sh", "runtime/linux/desktop", "runtime/linux/ape",
            "runtime/windows/desktop.exe", "runtime/windows/SDL3.dll", "START-HERE.md",
            "FIRMWARE-REVIEW.md", "firmware/review.json", "tools/windows/putty/putty.exe",
            "tools/windows/blueeye/BlueEye-Toolbox-WPF.exe",
            "tools/windows/modbus/Polygon Device Configurator.exe",
            "tools/linux/modbus/modbus-configurator"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(*args):
    return subprocess.check_output(args, text=True).strip()


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def config(tag):
    require(re.fullmatch(TAG, tag), "Expected vMAJOR.MINOR.PATCH-beta.N")
    details = json.loads(Path(f"releases/{tag}.json").read_text(encoding="utf-8"))
    require(details["tag"] == tag and re.fullmatch("[0-9a-f]{40}", details["build_commit"])
            and re.fullmatch("[0-9a-f]{64}", details["sha256"])
            and 0 < details["bytes"] < 2_000_000_000, "Invalid release metadata")
    return details


def verify(path, details):
    require(path.stat().st_size == details["bytes"] and digest(path) == details["sha256"],
            "ZIP does not match the pinned lab build")
    with zipfile.ZipFile(path) as z:
        names = set(z.namelist())
        require(len(names) == len(z.infolist()) and REQUIRED <= names, "Missing or duplicate members")
        lines = z.read("SHA256SUMS").decode("ascii").splitlines()
        require(lines[0] == f"# Polygon kit v1 {len(names)-1}" and len(lines) == len(names),
                "Invalid manifest length")
        for name, line in zip(sorted(names-{"SHA256SUMS"}), lines[1:]):
            require(re.fullmatch(r"[A-Za-z0-9 ._+/()-]+", name) and ".." not in name
                    and not name.startswith("/"), "Unsupported ZIP path")
            require(line == hashlib.sha256(z.read(name)).hexdigest()+"  "+name,
                    f"Manifest mismatch for {name}")
        for name in ("Polygon.com", "polygon.sh", "runtime/linux/ape", "runtime/linux/desktop",
                     "tools/linux/modbus/modbus-configurator"):
            require((z.getinfo(name).external_attr >> 16) & 0o111, f"Missing execute bit on {name}")
    print(f"Verified {len(names)-1} files and ZIP SHA-256 {details['sha256']}")


def api(endpoint, *args):
    return json.loads(run("gh", "api", f"repos/{REPOSITORY}{endpoint}", *args))


def upstream():
    repo = api("")
    require(repo["full_name"] == REPOSITORY and repo["visibility"] == "public",
            "Unexpected repository or visibility. Only the approved public upstream may publish.")
    return repo


def download(asset, dest):
    with dest.open("wb") as file:
        subprocess.run(["gh", "api", "-H", "Accept: application/octet-stream",
                        f"repos/{REPOSITORY}/releases/assets/{asset['id']}"], stdout=file, check=True)


def publish(tag, receipt, temp):
    details = config(tag)
    require(tag == SEED and details["sha256"] == SEED_HASH, "Only the verified beta 2 seed can use the input branch")
    commit = run("git", "rev-parse", f"refs/tags/{tag}^{{commit}}")
    if os.environ["GITHUB_REF_TYPE"] == "tag":
        require(commit == run("git","rev-parse","HEAD"), "Unexpected source revision")
    run("git", "merge-base", "--is-ancestor", details["build_commit"], commit)
    run("git", "diff", "--exit-code", details["build_commit"], commit, "--", "src", "scripts/core.sh",
        "scripts/desktop.ps1", "scripts/firmware.py", "scripts/stage.ps1", "scripts/package.py")
    for suffix in ("json",):
        name = f"releases/{tag}.{suffix}"
        run("git", "diff", "--exit-code", commit, "HEAD", "--", name)
    receipt.update(tag=tag, commit=commit, sha256=details["sha256"])
    filename = f"Polygon-Operations-{tag}-windows-ubuntu-x64.zip"
    archive = temp / filename
    sidecar = temp / (filename+".sha256")
    sidecar.write_bytes((details["sha256"]+"  "+filename+"\n").encode())
    notes = Path(f"releases/{tag}.md").read_text(encoding="utf-8")
    notes += f"\n\nBuild commit \x60{details['build_commit']}\x60\n\nZIP SHA-256 \x60{details['sha256']}\x60\n"
    pages = api("/releases?per_page=100", "--paginate", "--slurp")
    matches = [r for page in pages for r in page if r["tag_name"] == tag]
    require(len(matches) <= 1, "Ambiguous release")
    release = matches[0] if matches else api("/releases", "--method", "POST", "-f", "tag_name="+tag,
        "-f", f"name=Polygon Operations Tool {tag}", "-f", "body="+notes, "-F", "draft=true",
        "-F", "prerelease=true", "-f", "make_latest=false")
    receipt["url"] = release["html_url"]
    endpoint = f"/releases/{release['id']}"
    assets = {asset["name"]: asset for asset in release["assets"]}
    require(set(assets) <= {LAB, filename, sidecar.name} and not (LAB in assets and filename in assets),
            "Unexpected or duplicate release files")
    if release["draft"]:
        if LAB in assets or filename in assets:
            asset = assets.get(LAB) or assets[filename]
            download(asset, archive)
            verify(archive, details)
            if asset["name"] == LAB:
                api(f"/releases/assets/{asset['id']}", "--method", "PATCH", "-f", "name="+filename)
        else:
            ref = "refs/remotes/origin/codex/release-input/"+tag
            if subprocess.run(["git","show-ref","--verify","--quiet",ref]).returncode:
                receipt["state"] = "draft"
                print("Attach the tested ZIP to the draft and run this workflow again with the tag.")
                return
            # Read opaque blobs from the separate input ref. Never execute its contents.
            parts = [p for p in run("git","ls-tree","--name-only",ref).splitlines() if p!=".github"]
            require(parts and parts == [f"part-{i:04d}" for i in range(len(parts))], "Invalid input parts")
            with archive.open("wb") as dest:
                for part in parts:
                    subprocess.run(["git","show",ref+":"+part],stdout=dest,check=True)
            verify(archive, details)
            run("gh","release","upload",tag,str(archive),"--repo",REPOSITORY)
        if sidecar.name not in assets:
            run("gh","release","upload",tag,str(sidecar),"--repo",REPOSITORY)
        check_assets(api(endpoint), archive, sidecar, details)
        upstream()
        release = api(endpoint, "--method", "PATCH", "-F", "draft=false", "-F", "prerelease=true",
                      "-f", "make_latest=false", "-f", "body="+notes)
    require(not release["draft"] and release["prerelease"], "Release state mismatch")
    check_assets(api(endpoint), archive, sidecar, details)
    receipt.update(state="published", url=release["html_url"], assets=[filename,sidecar.name])


def check_assets(release, archive, sidecar, details):
    assets = {a["name"]: a for a in release["assets"]}
    require(set(assets)=={archive.name,sidecar.name}, "Missing or unexpected release assets")
    download(assets[archive.name], archive)
    verify(archive, details)
    checksum = sidecar.with_suffix(".check")
    download(assets[sidecar.name], checksum)
    require(checksum.read_bytes()==sidecar.read_bytes(), "Release checksum mismatch")


def ci():
    receipt = {"state":"failed", "run":os.environ["GITHUB_RUN_ID"], "source":os.environ["GITHUB_SHA"]}
    try:
        require(os.environ["GITHUB_REPOSITORY"]==REPOSITORY, "Wrong repository")
        repo=upstream()
        receipt.update(repository=repo["full_name"],visibility=repo["visibility"])
        tag=os.environ.get("RELEASE_TAG","")
        if os.environ["GITHUB_REF"].startswith("refs/heads/codex/release-input/"):
            tag=os.environ["GITHUB_REF_NAME"].split("/")[-1]
        if tag:
            with tempfile.TemporaryDirectory() as temp:
                publish(tag,receipt,Path(temp))
        else:
            require(os.environ["GITHUB_REF_NAME"]==repo["default_branch"], "Wrong branch")
            details=config(SEED)
            require(details["sha256"]==SEED_HASH,"Unapproved seed ZIP")
            receipt.update(state="ready",tag=SEED,commit=run("git","rev-parse",f"refs/tags/{SEED}^{{commit}}"),
                           sha256=details["sha256"])
    except Exception as error:
        receipt["error"]=str(error)[:400]
        raise
    finally:
        result=json.dumps(receipt,sort_keys=True,indent=2)+"\n"
        print(result)
        (Path(os.environ["RUNNER_TEMP"])/"receipt.json").write_text(result,encoding="utf-8")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    commands=parser.add_subparsers(dest="action",required=True)
    commands.add_parser("ci")
    check=commands.add_parser("verify")
    check.add_argument("tag")
    check.add_argument("zip",type=Path,nargs="?",default=Path(LAB))
    args=parser.parse_args()
    if args.action=="ci":
        ci()
    else:
        verify(args.zip,config(args.tag))
