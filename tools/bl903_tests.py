"""Synthetic unit tests for tools/bl903.py."""

import tempfile
import unittest
from pathlib import Path

import bl903


class Bl903Tests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        for name in ("hello", "demo"):
            app_dir = self.root / "src" / "apps" / name
            app_dir.mkdir(parents=True)
            (app_dir / "CMakeLists.txt").write_text(f"bl903_add_app({name} main.c)\n", encoding="utf-8")
        (self.root / "src" / "apps" / "not_an_app").mkdir(parents=True)

    def tearDown(self):
        self._tmp.cleanup()

    def test_list_and_detect_app(self):
        self.assertEqual(bl903.list_apps(self.root), ["demo", "hello"])
        self.assertIsNone(bl903.detect_app(self.root, self.root))
        self.assertEqual(bl903.detect_app(self.root, self.root / "src" / "apps" / "hello"), "hello")
        nested = self.root / "src" / "apps" / "hello" / "sub"
        nested.mkdir()
        self.assertEqual(bl903.detect_app(self.root, nested), "hello")
        self.assertIsNone(bl903.detect_app(self.root, self.root / "src" / "apps" / "not_an_app"))

    def test_resolve_app(self):
        hello_dir = self.root / "src" / "apps" / "hello"
        self.assertEqual(bl903.resolve_app(self.root, hello_dir, None, required=True), "hello")
        self.assertEqual(bl903.resolve_app(self.root, self.root, "demo", required=True), "demo")
        self.assertIsNone(bl903.resolve_app(self.root, self.root, None, required=False))
        with self.assertRaises(ValueError):
            bl903.resolve_app(self.root, self.root, None, required=True)
        with self.assertRaises(ValueError):
            bl903.resolve_app(self.root, self.root, "missing", required=False)

    def test_plan_build_and_configured_skip(self):
        cmds, exe = bl903.plan_commands(self.root, "build", "hello")
        self.assertIsNone(exe)
        self.assertEqual(
            cmds,
            [
                ["cmake", "--preset", "txw818"],
                ["cmake", "--build", "--preset", "txw818", "--target", "hello_dfxz"],
            ],
        )
        cache = self.root / "build" / "txw818" / "CMakeCache.txt"
        cache.parent.mkdir(parents=True)
        cache.write_text("# configured\n", encoding="utf-8")
        cmds, _ = bl903.plan_commands(self.root, "build", None)
        self.assertEqual(cmds, [["cmake", "--build", "--preset", "txw818"]])

    def test_plan_debug_build(self):
        cmds, _ = bl903.plan_commands(self.root, "build", "hello", debug=True)
        self.assertEqual(bl903.plan_commands(self.root, "upload", "hello"), (cmds, None))
        self.assertEqual(
            cmds,
            [
                ["cmake", "--preset", "txw818-debug"],
                ["cmake", "--build", "--preset", "txw818-debug", "--target", "hello_dfxz"],
            ],
        )

    def test_plan_run_and_test(self):
        cmds, exe = bl903.plan_commands(self.root, "run", "hello", ["--scale", "2"])
        self.assertEqual(
            cmds,
            [
                ["cmake", "--preset", "host-sdl2"],
                ["cmake", "--build", "--preset", "host-sdl2", "--target", "hello"],
            ],
        )
        self.assertEqual(
            exe,
            [str(self.root / "build" / "host-sdl2" / "bin" / "hello"), "--scale", "2"],
        )
        tcmds, texe = bl903.plan_commands(self.root, "test")
        self.assertIsNone(texe)
        self.assertEqual(
            tcmds,
            [
                ["cmake", "--preset", "test"],
                ["cmake", "--build", "--preset", "test"],
                ["ctest", "--preset", "test", "--output-on-failure"],
            ],
        )


if __name__ == "__main__":
    unittest.main()
