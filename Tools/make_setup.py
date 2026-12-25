"""Make the one-file installer: Installer/Prism Keep Setup.exe.

0. reads the version from ProjectVersion in Config/DefaultGame.ini (the one place it is set);
1. compiles Installer/Setup/Setup.cs with the C# compiler that ships with Windows (.NET Framework 4.x),
   using the game's icon (Resources/PrismKeep.ico);
2. zips the packaged game (Build/Windows, without saved games or build manifests) together with
   Installer/Install.ps1, Installer/Uninstall.ps1 and Version.txt;
3. appends the zip to the program, followed by its offset and the marker "PKSETUP1".

Run after packaging the game:  python Tools/make_setup.py
"""
import os
import re
import struct
import subprocess
import sys
import zipfile

APP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(APP, 'Build', 'Windows')
INST = os.path.join(APP, 'Installer')
SRC = os.path.join(INST, 'Setup')
OUT = os.path.join(INST, 'Prism Keep Setup.exe')
STUB = os.path.join(SRC, 'obj', 'Setup.exe')
PAYLOAD = os.path.join(SRC, 'obj', 'game.zip')
CSC = os.path.join(os.environ.get('WINDIR', r'C:\Windows'), r'Microsoft.NET\Framework64\v4.0.30319\csc.exe')
SKIP_DIRS = {'Saved', 'FileOpenOrder'}          # the owner's saves and build-time file lists stay out
VERSION_CS = os.path.join(SRC, 'obj', 'Version.g.cs')


def project_version():
    with open(os.path.join(APP, 'Config', 'DefaultGame.ini'), encoding='utf-8') as f:
        m = re.search(r'^\s*ProjectVersion\s*=\s*(\S+)', f.read(), re.M)
    if not m:
        sys.exit('Config/DefaultGame.ini has no ProjectVersion line.')
    return m.group(1)


def build_stub(version):
    os.makedirs(os.path.dirname(STUB), exist_ok=True)
    with open(VERSION_CS, 'w', encoding='utf-8') as f:
        f.write('static class SetupVersion { public const string Value = "%s"; }\n' % version)
    cmd = [CSC, '/nologo', '/target:exe', '/optimize+', '/platform:anycpu',
           '/out:' + STUB,
           '/win32icon:' + os.path.join(APP, 'Resources', 'PrismKeep.ico'),
           '/win32manifest:' + os.path.join(SRC, 'Setup.manifest'),
           '/r:System.IO.Compression.dll', '/r:System.IO.Compression.FileSystem.dll',
           os.path.join(SRC, 'Setup.cs'), VERSION_CS]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('csc failed:\n' + r.stdout + r.stderr)


def build_payload(version):
    if not os.path.isfile(os.path.join(GAME, 'Game.exe')):
        sys.exit('Build/Windows/Game.exe is missing: package the game first.')
    n = 0
    with zipfile.ZipFile(PAYLOAD, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name in ('Install.ps1', 'Uninstall.ps1'):
            z.write(os.path.join(INST, name), name)
        z.writestr('Version.txt', version + '\n')
        for root, dirs, files in os.walk(GAME):
            dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
            for f in files:
                if root == GAME and f.startswith('Manifest_'):
                    continue
                full = os.path.join(root, f)
                z.write(full, 'Windows/' + os.path.relpath(full, GAME).replace(os.sep, '/'))
                n += 1
    return n


def join():
    with open(OUT, 'wb') as out:
        with open(STUB, 'rb') as s:
            out.write(s.read())
        start = out.tell()
        with open(PAYLOAD, 'rb') as p:
            while True:
                b = p.read(1 << 22)
                if not b:
                    break
                out.write(b)
        out.write(struct.pack('<q', start) + b'PKSETUP1')
    os.remove(PAYLOAD)


if __name__ == '__main__':
    version = project_version()
    build_stub(version)
    files = build_payload(version)
    join()
    print('%s: version %s, %d game files, %.0f MB' % (OUT, version, files, os.path.getsize(OUT) / 1048576))
