# Private portable beta releases

A beta uses a tested lab ZIP produced by the [local build](build.md). Hosted runners lack the private firmware archive, fonts and sibling tool builds. CI checks the release candidate and publishes it without rebuilding those dependencies.

1. Build and test the complete lab kit in a fresh staging folder. Keep the tested ZIP outside source control. Create releases/vMAJOR.MINOR.PATCH-beta.N.md and the matching JSON using the first beta as an example. Pin the tested build commit, exact archive length and SHA-256.
2. Run `python scripts/release.py verify <tag>` from the checkout. Commit and push the notes and JSON. Create an annotated tag on the release commit and push that tag. The source and build inputs checked by the publisher must match the pinned build commit.
3. The [release workflow](https://github.com/JohnnySn0w/polygon-operations-tool/actions/workflows/release.yml) checks private visibility and creates a draft. Attach Polygon-Operations-Lab.zip to that draft under [Releases](https://github.com/JohnnySn0w/polygon-operations-tool/releases). Save the draft. Run the workflow from the default branch with the same tag to verify and publish. Alternatively rerun the original tag job after attaching the ZIP.
4. The workflow verifies the pinned digest, internal file manifest, executable bits and key payload paths. It publishes the versioned portable ZIP and its .sha256 file as a prerelease, then downloads both again to check them. The codex/release-status branch records the run, source revision, status and release URL for SSH clients. A draft is incomplete. Look for a published receipt on success.

### Optional SSH upload

Use this option only when the repository may store the kit in Git. It splits the ZIP into opaque parts on an isolated temporary branch. No parts go into the source branch or tag. Deleting the temporary branch does not guarantee garbage collection on GitHub.

Once the tag workflow has returned a matching private draft receipt, run `python scripts/stage_release.py <tag> --approve-private-git-storage`. Pushing the staging branch starts publication. Fetch the status branch and inspect receipt.json. After verifying the published digest, remove only the temporary input branch, using a lease on its recorded input commit to protect concurrent changes.

Never move a published tag or replace an existing beta. Use the next beta number for a changed build. A ZIP hash is a copy check. Verify the source and redistribution scope before every release.
