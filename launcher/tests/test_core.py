"""Тесты логики лаунчера (unittest, без сторонних зависимостей).

Запуск:  python -m unittest discover -s launcher/tests -v
"""

import os
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from hnmp_launcher.core import (  # noqa: E402
    DEFAULT_MAP,
    GameProcess,
    LauncherError,
    Profile,
    address_host,
    build_command_preview,
    build_host_args,
    build_join_args,
    clamp_max_players,
    clamp_port,
    find_game_exe,
    is_editor_exe,
    load_profile,
    normalize_address,
    remember_address,
    sanitize_name,
    save_profile,
    validate_exe,
)


class NormalizeAddressTests(unittest.TestCase):
    def test_adds_default_port(self):
        self.assertEqual(normalize_address("192.168.1.5", 7777), "192.168.1.5:7777")

    def test_keeps_explicit_port(self):
        self.assertEqual(normalize_address("10.0.0.2:7800"), "10.0.0.2:7800")

    def test_strips_scheme_and_path(self):
        self.assertEqual(normalize_address("http://1.2.3.4:7000/join"), "1.2.3.4:7000")

    def test_ipv6_with_brackets(self):
        self.assertEqual(normalize_address("[::1]:7777"), "[::1]:7777")

    def test_empty_raises(self):
        with self.assertRaises(LauncherError):
            normalize_address("   ")

    def test_bad_port_raises(self):
        with self.assertRaises(LauncherError):
            normalize_address("1.2.3.4:abc")

    def test_address_host(self):
        self.assertEqual(address_host("1.2.3.4:7777"), "1.2.3.4")
        self.assertEqual(address_host("[::1]:7777"), "::1")


class ClampPortTests(unittest.TestCase):
    def test_ok(self):
        self.assertEqual(clamp_port("7800"), 7800)

    def test_range(self):
        for bad in ("0", "65536", "-1"):
            with self.assertRaises(LauncherError):
                clamp_port(bad)

    def test_not_a_number(self):
        with self.assertRaises(LauncherError):
            clamp_port("порт")


class MaxPlayersTests(unittest.TestCase):
    def test_two_and_four_allowed(self):
        self.assertEqual(clamp_max_players(2), 2)
        self.assertEqual(clamp_max_players("4"), 4)

    def test_out_of_range_rejected(self):
        for bad in (1, 5, 32, "много"):
            with self.assertRaises(LauncherError):
                clamp_max_players(bad)

    def test_profile_roundtrip_keeps_max_players(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            save_profile(Profile(max_players=2), base)
            self.assertEqual(load_profile(base).max_players, 2)

    def test_profile_ignores_bad_max_players(self):
        self.assertEqual(Profile.from_dict({"max_players": 99}).max_players, 4)


class NameTests(unittest.TestCase):
    def test_sanitize_matches_mod_rules(self):
        self.assertEqual(sanitize_name("Вася Пупкин"), "Вася_Пупкин")
        self.assertEqual(len(sanitize_name("x" * 80)), 20)

    def test_empty_falls_back(self):
        self.assertEqual(sanitize_name("  "), "Player")


class ArgsTests(unittest.TestCase):
    def setUp(self):
        self.profile = Profile(port=7800, player_name="Тест Игрок", lobby_map=DEFAULT_MAP)

    def test_host_args_start_listen_server(self):
        args = build_host_args(self.profile)
        self.assertEqual(args[0], f"{DEFAULT_MAP}?listen?port=7800?MaxPlayers=4")
        self.assertIn("-hnmp_host", args)
        self.assertIn("-hnmp_port=7800", args)
        self.assertIn("-hnmp_name=Тест_Игрок", args)

    def test_join_args_use_autoconnect(self):
        args = build_join_args(self.profile, "192.168.0.7")
        self.assertIn("-hnmp_autoconnect", args)
        self.assertIn("-hnmp_join=192.168.0.7:7800", args)
        self.assertNotIn("-hnmp_host", args)

    def test_max_players_passed_to_host_and_client(self):
        self.profile.max_players = 3
        self.assertIn("-hnmp_maxplayers=3", build_host_args(self.profile))
        self.assertIn("-hnmp_maxplayers=3", build_join_args(self.profile, "1.1.1.1"))
        self.assertIn("MaxPlayers=3", build_host_args(self.profile)[0])

    def test_extra_args_appended(self):
        self.profile.extra_args = ["-nosound"]
        self.assertIn("-nosound", build_host_args(self.profile))

    def test_blueprint_mode_join_uses_direct_url(self):
        self.profile.blueprint_mode = True
        args = build_join_args(self.profile, "192.168.0.7")
        self.assertEqual(args[0], "192.168.0.7:7800")
        self.assertNotIn("-hnmp_autoconnect", args)
        self.assertFalse(any(arg.startswith("-hnmp_") for arg in args))

    def test_blueprint_mode_host_keeps_listen_url(self):
        self.profile.blueprint_mode = True
        args = build_host_args(self.profile)
        self.assertEqual(args[0], f"{DEFAULT_MAP}?listen?port=7800?MaxPlayers=4")
        self.assertNotIn("-hnmp_host", args)

    def test_preview_quotes_spaces(self):
        preview = build_command_preview("C:/Games/HN/HelloNeighbor.exe", ["-hnmp_name=a b"])
        self.assertIn("HelloNeighbor.exe", preview)


class RetailModeTests(unittest.TestCase):
    """Retail (Steam-игра + мод в Mods): никаких аргументов карты и мода."""

    def setUp(self):
        self.profile = Profile(port=7800, retail_mode=True, player_name="Тест")

    def test_host_args_plain_start(self):
        args = build_host_args(self.profile)
        self.assertFalse(any("?listen" in arg for arg in args))
        self.assertFalse(any(arg.startswith("-hnmp_") for arg in args))
        self.assertIn("-log", args)

    def test_join_args_plain_start(self):
        args = build_join_args(self.profile, "192.168.0.7")
        self.assertFalse(any("192.168.0.7" in arg for arg in args))
        self.assertFalse(any(arg.startswith("-hnmp_") for arg in args))

    def test_retail_keeps_extra_args_and_resolution(self):
        self.profile.extra_args = ["-nosound"]
        args = build_host_args(self.profile)
        self.assertIn("-nosound", args)
        self.assertIn("-windowed", args)


class EditorModeTests(unittest.TestCase):
    def test_detect_editor_like_exe(self):
        self.assertTrue(is_editor_exe("C:/Epic/UE4Editor.exe"))
        self.assertTrue(is_editor_exe("C:/Games/HelloNeighborModKit.exe"))
        self.assertFalse(is_editor_exe("C:/Games/HelloNeighbor.exe"))

    def test_editor_requires_uproject(self):
        profile = Profile(game_exe="C:/Epic/UE4Editor.exe")
        with self.assertRaises(LauncherError):
            build_host_args(profile)

    def test_editor_prepends_project_and_game_mode(self):
        with tempfile.TemporaryDirectory() as tmp:
            uproject = Path(tmp) / "HNMPProto.uproject"
            uproject.write_text("{}", encoding="utf-8")
            profile = Profile(game_exe="C:/Epic/UE4Editor.exe", editor_project=str(uproject))
            args = build_host_args(profile)
            self.assertEqual(args[0], str(uproject))
            self.assertIn("-game", args)
            self.assertTrue(any("?listen" in arg for arg in args))


class ProfileStorageTests(unittest.TestCase):
    def test_roundtrip(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            profile = Profile(game_exe="C:/HN/HelloNeighbor.exe", port=7801, player_name="Игрок")
            save_profile(profile, base)
            loaded = load_profile(base)
            self.assertEqual(loaded.port, 7801)
            self.assertEqual(loaded.game_exe, profile.game_exe)
            self.assertEqual(loaded.player_name, "Игрок")

    def test_missing_file_gives_defaults(self):
        with tempfile.TemporaryDirectory() as tmp:
            loaded = load_profile(Path(tmp))
            self.assertEqual(loaded.port, 7777)

    def test_broken_json_gives_defaults(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "profile.json"
            path.write_text("{ это не json", encoding="utf-8")
            self.assertEqual(load_profile(Path(tmp)).port, 7777)

    def test_unknown_keys_ignored(self):
        profile = Profile.from_dict({"port": "7802", "hacker": True})
        self.assertEqual(profile.port, 7802)
        self.assertFalse(hasattr(profile, "hacker"))

    def test_remember_address_dedupes(self):
        profile = Profile(port=7777)
        remember_address(profile, "1.1.1.1:7777")
        remember_address(profile, "2.2.2.2:7777")
        remember_address(profile, "1.1.1.1:7777")
        self.assertEqual(profile.recent_addresses, ["1.1.1.1:7777", "2.2.2.2:7777"])
        self.assertEqual(profile.last_address, "1.1.1.1:7777")


class ExeTests(unittest.TestCase):
    def test_validate_missing(self):
        self.assertIsNotNone(validate_exe(""))
        self.assertIsNotNone(validate_exe("/nonexistent/game.exe"))

    def test_validate_ok(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "HelloNeighbor.exe"
            exe.write_text("", encoding="utf-8")
            self.assertIsNone(validate_exe(str(exe)))

    def test_find_game_exe(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "HelloNeighbor.exe").write_text("", encoding="utf-8")
            found = find_game_exe(tmp)
            self.assertIsNotNone(found)
            self.assertEqual(found.name, "HelloNeighbor.exe")


class GameProcessTests(unittest.TestCase):
    def test_start_requires_real_exe(self):
        self.assertRaises(LauncherError, GameProcess().start, "/nope/game.exe", [])

    @unittest.skipIf(os.name == "nt", "тест использует POSIX-скрипт")
    def test_captures_log_lines(self):
        with tempfile.TemporaryDirectory() as tmp:
            script = Path(tmp) / "fake_game"
            script.write_text("#!/bin/sh\necho 'LogInit: HNMP test'\nsleep 0.2\necho done\n")
            script.chmod(0o755)

            lines = []
            proc = GameProcess()
            proc.start(str(script), [], on_line=lines.append)
            deadline = time.time() + 5
            while time.time() < deadline and proc.is_running:
                time.sleep(0.05)
            time.sleep(0.3)

            text = "\n".join(lines)
            self.assertIn("HNMP test", text)
            self.assertFalse(proc.is_running)
            self.assertTrue(proc.stop())


if __name__ == "__main__":
    unittest.main()
