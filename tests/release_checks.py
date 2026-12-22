"""Exercise release safety and retry behavior offline, with no GitHub credentials."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import release
from package import pack


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.kit = self.root / "kit"
        self.candidate = self.root / "candidate.zip"
        self.tag = "v1.2.3-beta.4"
        self.commit = "a" * 40
        for name in release.REQUIRED | {"runtime/linux/libSDL3.so.0", "runtime/linux/libiconv.so.2",
                                        "assets/Brandon_txt_bld.otf", "assets/Brandon_txt_reg.otf",
                                        "assets/bridge.png", "assets/iaq_plus.png", "assets/polygon.png"}:
            path = self.kit / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(name)
        pack(self.kit, self.candidate)
        self.details = release.pinned_candidate(self.candidate, release.digest(self.candidate), self.commit)

    def test_bad_digest_and_missing_executable(self):
        with self.assertRaises(ValueError):
            release.pinned_candidate(self.candidate, "0" * 64, self.commit)
        (self.kit / "tools/windows/putty/putty.exe").unlink()
        pack(self.kit, self.candidate)
        with self.assertRaises(ValueError):
            release.pinned_candidate(self.candidate, release.digest(self.candidate), self.commit)

    def test_invalid_targets(self):
        with patch.object(release, "api", return_value={"full_name": "fork/test", "visibility": "public"}):
            with self.assertRaises(ValueError):
                release.upstream()
        for tag in ("v1", "../beta.3", "v1.2.3-beta.4/extra"):
            with self.assertRaises(ValueError):
                release.publish(tag, {}, self.root, self.candidate, self.details)

    def test_publish_resume_and_verify_only(self):
        r = {"id": 1, "draft": True, "prerelease": True, "tag_name": self.tag,
             "html_url": "https://example.invalid", "assets": []}
        data = {}
        writes = []

        def api(path, *args):
            if not path:
                return {"full_name": release.REPOSITORY, "visibility": "public"}
            if "per_page" in path:
                return [[r]] if "body" in r else [[]]
            if "POST" in args:
                r["body"] = next(a[5:] for a in args if a.startswith("body="))
            if "draft=false" in args:
                self.assertEqual(len(data), 2)
                r["draft"] = False
                writes.append("publish")
            return r

        def run(*args):
            if args[:2] == ("git", "rev-parse"):
                return self.commit
            if args[:2] == ("git", "ls-remote"):
                return self.commit + "\trefs/tags/" + self.tag
            if args[0] == "gh":
                self.assertTrue(r["draft"])
                path = Path(args[4])
                self.assertNotIn(path.name, data)
                data[path.name] = path.read_bytes()
                r["assets"].append({"name": path.name, "size": len(data[path.name])})
                writes.append(path.name)
                if len(data) == 1:
                    raise ConnectionError("Interrupted after ZIP")
            return ""

        def download(asset, path):
            path.write_bytes(data[asset["name"]])

        with patch.object(release, "api", api), patch.object(release, "run", run), \
                patch.object(release, "download", download):
            receipt = {}
            def publish():
                release.publish(self.tag, receipt, self.root, self.candidate, self.details)
            with self.assertRaises(ConnectionError):
                publish()
            self.assertTrue(r["draft"])
            publish()
            self.assertEqual(receipt["state"], "published")
            publish()
            self.assertEqual(len(writes), 3)
            data[writes[1]] = b"bad checksum"
            with self.assertRaisesRegex(ValueError, "checksum mismatch"):
                publish()
            r["body"] = r["body"].replace(self.commit, "b" * 40)
            with self.assertRaisesRegex(ValueError, "different source"):
                publish()


if __name__ == "__main__":
    unittest.main()
