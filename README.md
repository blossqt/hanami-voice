# HanamiVoice

Noise suppression for [Hanami](https://github.com/blossqt/hanami): the microphone, cleaned of noise
by FastEnhancer, as a microphone other apps can choose (through VB-CABLE).

HanamiVoice has no window of its own. Hanami installs, updates and removes it from Settings > Noise
suppression, and starts and stops the engine.

## What is in it

- `engine\` - HanamiVoice.exe, in C++ (WASAPI, faster-enhancer.c):
  - `--run --memory <name> --parent <pid>`: the engine, controlled by Hanami through 4096 bytes of
    shared memory (`engine\shm.h`).
  - `--install-cable`, `--remove-cable`: run as administrator by Hanami. They check every file of
    VB-CABLE's pack against `engine\cable_files.h`, run VB-Audio's setup from a copy only
    administrators can write to, and (installing) name the endpoints Hanami Microphone and Hanami
    Microphone Feed.
  - `--rename-cable`: names them without administrator permission, as Windows' Sound settings do.
  - `--list`, `--self-test`, `--process`, `--simulate`, `--verify-cable`: for builds and tests.
- `third_party\faster-enhancer\` - the noise model and its sources.
- `app\hanamivoice\__init__.py` - the version (read by build.ps1 and build\release.py).

## Building

```
powershell -ExecutionPolicy Bypass -File build\bootstrap.ps1
powershell -ExecutionPolicy Bypass -File build\build_app.ps1
```

`dist\HanamiVoice\` then holds HanamiVoice.exe, fe.q8, the faster-enhancer licences, the training
data credits, `vbcable\` and the notices. A Hanami on the same PC uses that build.

## Releasing

Raise the version in `app\hanamivoice\__init__.py`, commit, push, then
`powershell -ExecutionPolicy Bypass -File build\release.ps1 --notes "..."`. The release kit
(`build\release.py`, `release.ps1`, `ed25519.py`) is Hanami's; the signing key is in
`~\.hanamivoice\release\`.

## Tests

```
python tests\test_engine.py     (a venv with numpy, scipy and soundfile; HV_FULL=1 adds the
                                 timing simulations, for capture, queue or resampler changes)
python tests\test_cable.py
```

No test opens a microphone, runs VB-CABLE's setup or renames a real endpoint.
