"""One-time SSH transport for the approved public beta 2 ZIP."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from release import LAB, REPOSITORY, SEED, SEED_HASH, config, require, run, verify


def prepare(folder, archive, workflow, tag):
    def git(*argv, data=None):
        return subprocess.check_output(["git", *argv], cwd=folder, input=data).decode().strip()

    def blob(data):
        return git("hash-object", "-w", "--stdin", data=data)

    def tree(entries):
        return git("mktree", data="".join(entries).encode())

    git("init","--bare","--quiet")
    workflows=tree([f"100644 blob {blob(workflow)}\trelease.yml\n"])
    gh=tree([f"040000 tree {workflows}\tworkflows\n"])
    entries=[f"040000 tree {gh}\t.github\n"]
    with archive.open("rb") as f:
        for i,part in enumerate(iter(lambda:f.read(32*1024*1024),b"")):
            entries.append(f"100644 blob {blob(part)}\tpart-{i:04d}\n")
    return git("commit-tree",tree(entries),"-m",f"Temporary public release input for {tag}")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("--zip",type=Path,default=Path(LAB))
    parser.add_argument("--approve-public-git-storage",action="store_true",required=True)
    args=parser.parse_args()
    tag=args.tag
    details=config(tag)
    require(tag==SEED and details["sha256"]==SEED_HASH,"Only the approved beta 2 seed can be staged")
    verify(args.zip,details)
    remote=f"git@github.com:{REPOSITORY}.git"
    require(run("git","remote","get-url","origin")==remote,"Unexpected upstream")
    run("git","fetch","--no-tags","origin","refs/heads/codex/release-status")
    receipt=json.loads(run("git","show","FETCH_HEAD:receipt.json"))
    require(receipt.get("repository")==REPOSITORY and receipt.get("visibility")=="public"
            and receipt.get("tag")==tag and receipt.get("state")=="ready" and receipt.get("source")==run("git","rev-parse","HEAD")
            and receipt.get("sha256")==details["sha256"],"Expected a matching public workflow receipt")
    require(run("git","rev-parse",f"refs/tags/{tag}^{{commit}}")==receipt["commit"],"Tag changed")
    workflow=subprocess.check_output(["git","show","HEAD:.github/workflows/release.yml"])
    branch=f"refs/heads/codex/release-input/{tag}"
    with tempfile.TemporaryDirectory(prefix="upload-",dir=".cache") as tmp:
        commit=prepare(tmp,args.zip,workflow,tag)
        subprocess.run(["git","push",f"--force-with-lease={branch}:",remote,f"{commit}:{branch}"],
                       cwd=tmp,check=True)
        print(f"Input commit {commit}. Check the published receipt before deleting {branch}.")


if __name__=="__main__":
    main()
