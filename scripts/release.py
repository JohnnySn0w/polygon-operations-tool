"""Check a pinned portable kit, create a draft and publish only verified assets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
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
            "ZIP does not match the tested build")
    with zipfile.ZipFile(path) as z:
        names = set(z.namelist())
        require(len(names) == len(z.infolist()) == len({n.casefold() for n in names}) and REQUIRED <= names, "Missing or duplicate members")
        lines = z.read("SHA256SUMS").decode("ascii").splitlines()
        require(lines[0] == f"# Polygon kit v1 {len(names)-1}" and len(lines) == len(names),
                "Invalid manifest length")
        for name, line in zip(sorted(names-{"SHA256SUMS"}), lines[1:]):
            require(re.fullmatch(r"[A-Za-z0-9 ._+/()-]+", name) and ".." not in name
                    and not name.startswith("/") and all(part not in ("", ".") for part in name.split("/")), "Unsupported ZIP path")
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


def pinned_candidate(path, sha, commit):
    require(re.fullmatch("[a-f0-9]{40}", commit) and re.fullmatch("[a-f0-9]{64}", sha),
            "Missing or invalid build outputs")
    details = {"bytes": path.stat().st_size, "sha256": sha, "build_commit": commit}
    verify(path, details)
    return details


def notes_for(tag, filename, details):
    path = f"releases/{tag}.md"
    commit = details["build_commit"]
    listing = run("git", "ls-tree", "--name-only", commit, "--", path)
    if listing:
        text = run("git", "show", f"{commit}:{path}")
    else:
        text = (f"## Polygon Operations Tool {tag}\n\n"
                f"Download **{filename}** from **Assets** and extract the entire folder. "
                "Run `Polygon.com` on Windows x64 or `sh polygon.sh` on Ubuntu x86-64. "
                "Choose **Kit → Verify files** after copying to USB.\n\n"
                "This unsigned beta includes the bundled tools and reviewed firmware. "
                "Live ports and external utilities can change hardware.")
    return (f"{text}\n\nBuild commit `{commit}`\n\n"
            f"ZIP SHA-256 `{details['sha256']}`\n")


def existing_pin(release, commit):
    # On a retry, a previous successful build of this tag can have different linker bytes.
    # Never replace it. Its original build and asset must still agree with the saved receipt.
    body = release["body"] or ""
    hashes = re.findall(r"^ZIP SHA-256 `([0-9a-f]{64})`$", body, re.M)
    commits = re.findall(r"^Build commit `([0-9a-f]{40})`$", body, re.M)
    require(commits == [commit] and len(hashes) == 1, "Existing release has a different source or no unique checksum")
    return hashes[0]


def asset_map(release, archive, sidecar):
    assets = {a["name"]: a for a in release["assets"]}
    require(len(assets) == len(release["assets"]) and set(assets) <= {archive.name, sidecar.name},
            "Unexpected or duplicate release assets")
    require(not assets or archive.name in assets, "Release has a checksum without its ZIP")
    return assets


def check_assets(release, archive, sidecar, details):
    assets = asset_map(release, archive, sidecar)
    require(len(assets) == 2, "Missing release assets")
    download(assets[archive.name], archive)
    verify(archive, details)
    checksum = sidecar.with_suffix(".check")
    download(assets[sidecar.name], checksum)
    require(checksum.read_bytes() == sidecar.read_bytes(), "Release checksum mismatch")


def publish(tag, receipt, temp, candidate, details):
    require(re.fullmatch(TAG, tag), "Malformed beta tag")
    commit = details["build_commit"]
    require(run("git", "rev-parse", f"refs/tags/{tag}^{{commit}}") == commit, "Tag moved during build")
    run("git", "merge-base", "--is-ancestor", f"refs/tags/{SEED}", commit)
    require(tag != SEED, "The bootstrap release is pinned and cannot be rebuilt")
    receipt.update(tag=tag, commit=commit)
    archive = temp / f"Polygon-Operations-{tag}-windows-ubuntu-x64.zip"
    sidecar = temp / (archive.name + ".sha256")
    pages = api("/releases?per_page=100", "--paginate", "--slurp")
    matches = [r for page in pages for r in page if r["tag_name"] == tag]
    require(len(matches) <= 1, "Ambiguous release")
    notes = notes_for(tag, archive.name, details)
    release = matches[0] if matches else api(
        "/releases", "--method", "POST", "-f", "tag_name="+tag,
        "-f", f"name=Polygon Operations Tool {tag}", "-f", "body="+notes,
        "-F", "draft=true", "-F", "prerelease=true", "-f", "make_latest=false")
    receipt["url"] = release["html_url"]
    endpoint = f"/releases/{release['id']}"
    assets = asset_map(release, archive, sidecar)
    if assets:
        sha = existing_pin(release, commit)
        details = dict(details, sha256=sha, bytes=assets[archive.name]["size"])
        notes = notes_for(tag, archive.name, details)
        download(assets[archive.name], archive)
        verify(archive, details)
    elif release["draft"]:
        if release.get("body") != notes:
            existing_pin(release, commit)
            api(endpoint, "--method", "PATCH", "-f", "body="+notes)
        shutil.copyfile(candidate, archive)
        run("gh", "release", "upload", tag, str(archive), "--repo", REPOSITORY)
    receipt.update(sha256=details["sha256"], bytes=details["bytes"])
    sidecar.write_bytes((details["sha256"]+"  "+archive.name+"\n").encode())
    if release["draft"]:
        if sidecar.name not in assets:
            run("gh", "release", "upload", tag, str(sidecar), "--repo", REPOSITORY)
        check_assets(api(endpoint), archive, sidecar, details)
        upstream()
        remote = run("git", "ls-remote", "origin", f"refs/tags/{tag}", f"refs/tags/{tag}^{{}}")
        require(remote and remote.splitlines()[-1].split()[0] == commit, "Tag changed before publication")
        release = api(endpoint, "--method", "PATCH", "-F", "draft=false", "-F", "prerelease=true",
                      "-f", "make_latest=false", "-f", "body="+notes)
    require(not release["draft"] and release["prerelease"], "Release state mismatch")
    check_assets(api(endpoint), archive, sidecar, details)
    receipt.update(state="published", url=release["html_url"], assets=[archive.name, sidecar.name])


def ci():
    receipt = {"state": "failed", "run": os.environ["GITHUB_RUN_ID"], "source": os.environ["GITHUB_SHA"]}
    try:
        require(os.environ["GITHUB_REPOSITORY"] == REPOSITORY, "Wrong repository")
        repo = upstream()
        tag = os.environ.get("RELEASE_TAG", "")
        receipt.update(repository=repo["full_name"], visibility=repo["visibility"], tag=tag,
                       linux=os.environ["LINUX_RESULT"], windows=os.environ["WINDOWS_RESULT"])
        require(receipt["linux"] == receipt["windows"] == "success", "Both platform jobs must pass")
        candidate = Path("candidate.zip")
        details = pinned_candidate(candidate, os.environ["CANDIDATE_SHA256"], os.environ["BUILD_COMMIT"])
        receipt.update(commit=details["build_commit"], sha256=details["sha256"], bytes=details["bytes"])
        if tag:
            with tempfile.TemporaryDirectory() as temp:
                publish(tag, receipt, Path(temp), candidate, details)
        else:
            require(os.environ["GITHUB_REF_NAME"] == repo["default_branch"], "Wrong branch")
            receipt["state"] = "tested"
    except Exception as error:
        receipt["error"] = str(error)[:400]
        raise
    finally:
        result = json.dumps(receipt, sort_keys=True, indent=2)+"\n"
        print(result)
        (Path(os.environ["RUNNER_TEMP"])/"receipt.json").write_text(result, encoding="utf-8")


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
