r"""Tests for HanamiVoice.exe's VB-CABLE helper (engine\cable.cpp) and its version stamp.

    python tests\test_cable.py

The standard library is enough. HANAMI_VOICE_TEST_EXE names a HanamiVoice.exe to test; otherwise
dist\HanamiVoice's is used if there is one, else build.ps1 builds one into a temporary folder.

No test runs VB-CABLE's setup or names a real endpoint:
  - HANAMI_VOICE_NO_SETUP=1 is set for every run: the helper then never starts the setup (code 28);
  - the tests refuse to run elevated, where --install-cable would get past the administrator check;
  - naming is tested only against --fake files standing in for the endpoints;
  - the real endpoints are only listed (--list, read only).
"""

import ctypes
import os
import re
import shutil
import subprocess
import tempfile
import unittest
import zipfile
from ctypes import wintypes
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
WORK = Path(tempfile.gettempdir()) / f'hvcable-{os.getpid()}'          # short: Python here has no long paths
FLAGS = 0x00004000 | 0x08000000                                         # BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW
CABLE_ZIP = Path(os.environ.get('LOCALAPPDATA', '')) / 'HanamiVoiceBuild' / 'downloads' / 'VBCABLE_Driver_Pack46.zip'
VERSION = re.search(r"__version__ = '([^']+)'", (ROOT / 'app' / 'hanamivoice' / '__init__.py').read_text()).group(1)

DONE, NOT_ADMIN, CHANGED, NOT_NAMED, DENIED, BLOCKED = 0, 21, 22, 25, 26, 28
CABLE = 'VB-Audio Virtual Cable'
EXE = None


def elevated() -> bool:
    return bool(ctypes.windll.shell32.IsUserAnAdmin())


def setUpModule():
    global EXE
    if elevated():
        raise unittest.SkipTest('run elevated: --install-cable would get past its administrator check')
    WORK.mkdir(parents=True, exist_ok=True)
    chosen = os.environ.get('HANAMI_VOICE_TEST_EXE')
    built = ROOT / 'dist' / 'HanamiVoice' / 'HanamiVoice.exe'
    if chosen:
        EXE = Path(chosen)
    elif built.is_file():
        EXE = built
    else:
        out = WORK / 'out'
        r = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ROOT / 'build.ps1'),
                            '-Out', str(out), '-Obj', str(WORK / 'obj')],
                           capture_output=True, text=True, creationflags=FLAGS, timeout=1500)
        if r.returncode != 0:
            raise RuntimeError('the engine did not build:\n' + r.stdout + r.stderr)
        EXE = out / 'HanamiVoice.exe'


def tearDownModule():
    shutil.rmtree(WORK, ignore_errors=True)


def run(*args):
    env = dict(os.environ, HANAMI_VOICE_NO_SETUP='1')
    return subprocess.run([str(EXE), *map(str, args)], capture_output=True, text=True, encoding='utf-8',
                          creationflags=FLAGS, env=env, timeout=120)


class _FakeEndpoints:
    """A file standing in for Windows' endpoints: capture|render, state, id, adapter, pin, description."""

    def __init__(self, rows):
        self.path = WORK / f'fake-{id(self)}.txt'
        self.path.write_text(''.join('\t'.join(map(str, row)) + '\n' for row in rows), encoding='utf-8')

    def rows(self):
        return [line.split('\t') for line in self.path.read_text(encoding='utf-8').splitlines() if line]

    def descs(self):
        return {row[2]: row[5] for row in self.rows()}


def vb_cable(mic_desc='CABLE Output', feed_desc='CABLE Input', pins=True, state=1):
    return [('capture', state, 'mic', CABLE, 'CABLE Output' if pins else '', mic_desc),
            ('render', state, 'feed', CABLE, 'CABLE Input' if pins else '', feed_desc),
            ('render', state, 'sixteen', CABLE, 'CABLE In 16 Ch' if pins else '', 'CABLE In 16 Ch'),
            ('render', 1, 'speakers', 'Realtek(R) Audio', 'Speakers', 'Speakers'),
            ('capture', 1, 'vaio', 'VB-Audio VoiceMeeter VAIO', 'VoiceMeeter Output', 'VoiceMeeter Output'),
            ('capture', 1, 'at2020', 'AT2020USB+', 'Microphone', 'Microphone')]


class RenameTests(unittest.TestCase):
    def test_names_the_microphone_and_its_feed(self):
        fake = _FakeEndpoints(vb_cable())
        r = run('--rename-cable', '--fake', fake.path)
        self.assertEqual(r.returncode, DONE, r.stdout + r.stderr)
        self.assertEqual(fake.descs(), {'mic': 'Hanami Microphone', 'feed': 'Hanami Microphone Feed',
                                        'sixteen': 'CABLE In 16 Ch', 'speakers': 'Speakers',
                                        'vaio': 'VoiceMeeter Output', 'at2020': 'Microphone'},
                         'only VB-CABLE\'s two; never its 16-channel input, or other devices')
        again = run('--rename-cable', '--fake', fake.path)
        self.assertEqual(again.returncode, DONE)
        self.assertIn('already Hanami Microphone', again.stdout)

    def test_found_by_adapter_and_pin_not_by_name(self):
        # Named something else by the user: still VB-CABLE's, by its adapter and the driver's pin.
        fake = _FakeEndpoints(vb_cable(mic_desc='Discord mic', feed_desc='Feed'))
        self.assertEqual(run('--rename-cable', '--fake', fake.path).returncode, DONE)
        self.assertEqual((fake.descs()['mic'], fake.descs()['feed']), ('Hanami Microphone', 'Hanami Microphone Feed'))

    def test_pin_unknown(self):
        # Endpoints not active have no topology to ask: the capture one is VB-CABLE's only one, the feed
        # the render one as VB-CABLE (or Hanami) names it - never the 16-channel one.
        fake = _FakeEndpoints(vb_cable(pins=False, state=4))
        self.assertEqual(run('--rename-cable', '--fake', fake.path).returncode, DONE)
        self.assertEqual(fake.descs()['sixteen'], 'CABLE In 16 Ch')
        self.assertEqual(fake.descs()['feed'], 'Hanami Microphone Feed')

    def test_not_there_yet(self):
        fake = _FakeEndpoints([row for row in vb_cable() if row[2] != 'feed'])
        r = run('--rename-cable', '--fake', fake.path)
        self.assertEqual(r.returncode, NOT_NAMED)
        self.assertEqual(fake.descs()['mic'], 'CABLE Output', 'nothing named until both are there')
        self.assertEqual(run('--rename-cable', '--fake', _FakeEndpoints([]).path).returncode, NOT_NAMED)

    def test_refused_without_permission(self):
        fake = _FakeEndpoints(vb_cable())
        self.assertEqual(run('--rename-cable', '--fake', fake.path, '--deny').returncode, DENIED)
        self.assertEqual(fake.descs()['mic'], 'CABLE Output')

    def test_a_damaged_stand_in(self):
        path = WORK / 'bad.txt'
        path.write_text('capture\t1\tonly three\n', encoding='utf-8')
        self.assertEqual(run('--rename-cable', '--fake', path).returncode, 27)


class PackTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not CABLE_ZIP.is_file():
            raise unittest.SkipTest('the VB-CABLE pack has not been fetched (build\\bootstrap.ps1)')
        cls.pack = WORK / 'pack'
        with zipfile.ZipFile(CABLE_ZIP) as zf:
            zf.extractall(cls.pack)

    def copy(self) -> Path:
        folder = WORK / f'pack-{self._testMethodName}'
        shutil.rmtree(folder, ignore_errors=True)
        shutil.copytree(self.pack, folder)
        return folder

    def test_the_pinned_pack(self):
        self.assertEqual(run('--verify-cable', '--cable-folder', self.pack).returncode, DONE)
        pinned = (ROOT / 'engine' / 'cable_files.h').read_text(encoding='utf-8')
        with zipfile.ZipFile(CABLE_ZIP) as zf:
            names = sorted(zf.namelist(), key=str.lower)
        self.assertEqual(sorted(re.findall(r'\{L"([^"]+)", "[0-9a-f]{64}"\}', pinned), key=str.lower), names,
                         'every file of the pack is pinned')
        build = (ROOT / 'build' / 'build_app.ps1').read_text(encoding='utf-8')
        import hashlib
        self.assertIn(hashlib.sha256(CABLE_ZIP.read_bytes()).hexdigest(), build, 'the zip build_app.ps1 pins')

    def test_a_changed_file_is_refused(self):
        folder = self.copy()
        target = folder / 'vbaudio_cable64_win10.sys'
        data = bytearray(target.read_bytes())
        data[100] ^= 1
        target.write_bytes(bytes(data))
        for mode in ('--verify-cable', '--install-cable', '--remove-cable'):
            self.assertEqual(run(mode, '--cable-folder', folder).returncode, CHANGED, mode)

    def test_a_missing_file_is_refused(self):
        folder = self.copy()
        (folder / 'VBCABLE_Setup_x64.exe').unlink()
        self.assertEqual(run('--install-cable', '--cable-folder', folder).returncode, CHANGED)
        self.assertEqual(run('--verify-cable', '--cable-folder', WORK / 'nowhere').returncode, CHANGED)

    def test_the_setup_needs_an_administrator(self):
        # The pack checks out; unelevated, the helper stops there, before the setup.
        for mode in ('--install-cable', '--remove-cable'):
            r = run(mode, '--cable-folder', self.pack)
            self.assertEqual(r.returncode, NOT_ADMIN, mode)


class ArgumentTests(unittest.TestCase):
    def test_usage(self):
        self.assertEqual(run('--cable').returncode, 2)
        self.assertEqual(run().returncode, 2)

    def test_the_default_folder_is_beside_the_exe(self):
        expected = DONE if (EXE.parent / 'vbcable' / 'VBCABLE_Setup_x64.exe').is_file() else CHANGED
        self.assertEqual(run('--verify-cable').returncode, expected)

    def test_version_stamp(self):
        api = ctypes.windll.version
        api.GetFileVersionInfoSizeW.argtypes = [wintypes.LPCWSTR, wintypes.LPDWORD]
        size = api.GetFileVersionInfoSizeW(str(EXE), None)
        buffer = ctypes.create_string_buffer(size)
        api.GetFileVersionInfoW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p]
        api.GetFileVersionInfoW(str(EXE), 0, size, buffer)
        pointer, length = ctypes.c_void_p(), wintypes.UINT()
        api.VerQueryValueW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR, ctypes.POINTER(ctypes.c_void_p),
                                       ctypes.POINTER(wintypes.UINT)]
        self.assertTrue(api.VerQueryValueW(buffer, '\\', ctypes.byref(pointer), ctypes.byref(length)))
        ms, ls = ctypes.cast(pointer, ctypes.POINTER(wintypes.DWORD * 13)).contents[2:4]
        self.assertEqual(f'{ms >> 16}.{ms & 0xFFFF}.{ls >> 16}', VERSION, 'what Hanami\'s installer checks')
        self.assertEqual(run('--version').stdout.strip(), VERSION)


class RealListTests(unittest.TestCase):
    """Windows' own endpoints, only listed."""

    def test_list(self):
        r = run('--list')
        self.assertEqual(r.returncode, 0, r.stderr)
        rows = [line.split('\t') for line in r.stdout.splitlines() if line.strip()]
        self.assertTrue(rows)
        for row in rows:
            self.assertEqual(len(row), 6, row)
            if CABLE in row[3]:
                self.assertIn(row[5], ('microphone', 'feed', 'other'))
                if row[5] == 'feed':
                    self.assertNotIn('16', row[4], 'the 16-channel input is never the feed')
            else:
                self.assertEqual(row[5], '')
        self.assertTrue(any(row[4] for row in rows), 'the drivers\' pin names are read')


if __name__ == '__main__':
    try:
        k = ctypes.windll.kernel32
        k.SetPriorityClass(k.GetCurrentProcess(), 0x00004000)
    except OSError:
        pass
    unittest.main(verbosity=2)
