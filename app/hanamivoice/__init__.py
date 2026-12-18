"""HanamiVoice's version - the one file it is kept in.

HanamiVoice is C++ (engine\), not Python: this file exists because build\release.py, the suite's
release kit, reads an app's version from app\<app>\__init__.py. build.ps1 reads it from here too,
and stamps it into HanamiVoice.exe (its version resource and --version / --self-test).
"""

__version__ = '1.1.1'
