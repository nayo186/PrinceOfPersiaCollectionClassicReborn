"""Builds the portable package for players into release/, made to unpack and
play:
  Windows x64: PrinceOfPersiaCollectionClassicReborn-<version>-windows-x64.zip
  Linux x64:   PrinceOfPersiaCollectionClassicReborn-<version>-linux-x64.tar.gz
               (run on Linux, or in WSL; a .tar.gz keeps the programs'
               "executable" mark, which a .zip loses)
  macOS:       PrinceOfPersiaCollectionClassicReborn-<version>-macos.tar.gz
               (run on a Mac: one program for Apple Silicon and Intel,
               macOS 11 or newer)
  Android:     PrinceOfPersiaCollectionClassicReborn-<version>-android.apk
               (--android: Gradle's release build of android/, for 64-bit
               ARM phones, Android 7 or newer, signed with the project's key:
               CLASSIC_REBORN_KEYSTORE, CLASSIC_REBORN_KEYSTORE_PASSWORD,
               CLASSIC_REBORN_KEY_ALIAS and CLASSIC_REBORN_KEY_PASSWORD)

It configures its own build folder (build/release, build/release-linux,
build/release-macos or $BUILD_DIR) without the development tools (POP1_DEV_TOOLS=OFF) and with the
version (which the launcher uses to look for updates), builds Release and
puts together:
  Launcher, PrinceOfPersia (DOS), PrinceOfPersiaSNES (Super Nintendo),
  PrinceOfPersiaFMTowns (FM Towns) and PrinceOfPersia2 (Prince of Persia 2,
  DOS), a program for each version (.exe on Windows); the C++ runtime inside them
  (/MT on Windows, -static-libstdc++ on Linux): nothing else to install
  Languages/, the translations
  README.md, LICENSE and the licences of the libraries and the fonts
  (licenses/)
  Game/Prince of Persia/MS-DOS/, .../Super Nintendo/ and .../FM Towns/, where the game's
  files may be copied (optional: else the launcher asks for the folder)
No file of the games goes into it: each player uses their own copy.

Usage:
  python tools/makeRelease.py <version> [--cmake <cmake.exe>]
  python tools/makeRelease.py <version> --android
  In WSL, a build folder on Linux's own disk is much faster:
  BUILD_DIR=~/build/pop-release python3 tools/makeRelease.py <version>
"""
import os
import shutil
import subprocess
import sys
import tarfile
import zipfile

LINUX = sys.platform.startswith('linux')
MACOS = sys.platform == 'darwin'
# Linux and macOS: Ninja and a .tar.gz
UNIX = LINUX or MACOS
PROGRAMS = ('Launcher', 'PrinceOfPersia', 'PrinceOfPersiaSNES', 'PrinceOfPersiaFMTowns', 'PrinceOfPersia2')

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
VS2026_CMAKE = r'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
NAME = 'PrinceOfPersiaCollectionClassicReborn'

LICENSES = [
    ('ThirdParty/SDL/LICENSE.txt', 'SDL3.txt'),
    ('ThirdParty/imgui/LICENSE.txt', 'Dear-ImGui.txt'),
    ('ThirdParty/NukedOPL3/LICENSE', 'Nuked-OPL3-LGPL-2.1.txt'),
    ('ThirdParty/NukedOPN2/LICENSE', 'Nuked-OPN2-LGPL-2.1.txt'),
    ('ThirdParty/xBRZ/License.txt', 'xBRZ-GPL-3.txt'),
    ('src/launcher/assets/fonts/Inter-OFL.txt', 'Inter-OFL.txt'),
    ('src/launcher/assets/fonts/Cinzel-OFL.txt', 'Cinzel-OFL.txt'),
    ('assets/fonts/Shinonome-license.txt', 'Shinonome.txt'),
    ('assets/fonts/PTSerif-OFL.txt', 'PT-Serif-OFL.txt'),
    ('assets/fonts/Kurale-OFL.txt', 'Kurale-OFL.txt'),
]


GAME_FOLDERS = [
    (os.path.join('Game', 'Prince of Persia', 'MS-DOS'),
     '''Optional: copy here the files of your Prince of Persia for DOS (1.3, in
English: PRINCE.EXE, LEVELS.DAT, the other .DAT files...), and the launcher
finds the game by itself the first time it starts, wherever the package is
carried.

Without it, choose the game's folder in the launcher with Browse...
'''),
    (os.path.join('Game', 'Prince of Persia', 'Super Nintendo'),
     '''Optional: copy here the ROM of your Prince of Persia for the Super
Nintendo (the American one, a .sfc or .smc file), and the launcher finds the
game by itself the first time it starts, wherever the package is carried.

Without it, choose the ROM's folder in the launcher with Browse...
'''),
    (os.path.join('Game', 'Prince of Persia', 'FM Towns'),
     '''Optional: copy here the image of your Prince of Persia CD for the FM
Towns (a .cue with its .bin files, a .ccd with its .img, or an .iso, which
has no CD music), and the launcher finds the game by itself the first time it starts, wherever the package is carried.

Without it, choose the image's folder in the launcher with Browse...
'''),
    (os.path.join('Game', 'Prince of Persia 2', 'MS-DOS'),
     '''Optional: copy here the files of your Prince of Persia 2 for DOS (1.1, in
English: PRINCE.EXE and its .DAT files), or the image of its CD (.cue, .ccd
or .iso), and the launcher finds the game by itself the first time it
starts, wherever the package is carried.

Without it, choose the game's folder in the launcher with Browse...
'''),
]


def visual_studio(cmake):
    """The newest Visual Studio here (vswhere): its own CMake (it knows it) and
    its generator; the CMake given and Visual Studio 2026 when none is found"""
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                           'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    if os.path.isfile(vswhere):
        def ask(prop):
            return subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                                   'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', prop],
                                  capture_output=True, text=True).stdout.strip()
        found, version = ask('installationPath'), ask('installationVersion')
        if found and version:
            own = os.path.join(found, 'Common7', 'IDE', 'CommonExtensions', 'Microsoft', 'CMake', 'CMake', 'bin',
                               'cmake.exe')
            major = version.split('.')[0]
            year = {'18': '2026', '17': '2022', '16': '2019'}.get(major, '2026')
            return (own if os.path.isfile(own) else cmake), 'Visual Studio %s %s' % (major, year)
    return cmake, 'Visual Studio 18 2026'


def run(*args):
    print('>', ' '.join(args))
    subprocess.run(args, check=True)


def make_android(version):
    """The app for Android, signed, into release/"""
    if not os.path.isfile(os.environ.get('CLASSIC_REBORN_KEYSTORE', '')):
        print("The project's signing key is missing (CLASSIC_REBORN_KEYSTORE)")
        return 1
    project = os.path.join(ROOT, 'android')
    # The licences and the translations inside the app (its assets), as in
    # the other packages
    assets = os.path.join(project, 'app', 'build', 'packageAssets')
    shutil.rmtree(assets, ignore_errors=True)
    os.makedirs(os.path.join(assets, 'licenses'))
    shutil.copy2(os.path.join(ROOT, 'LICENSE'), os.path.join(assets, 'licenses', 'LICENSE.txt'))
    for source, target in LICENSES:
        shutil.copy2(os.path.join(ROOT, source), os.path.join(assets, 'licenses', target))
    gradle = os.path.join(project, 'gradlew.bat' if os.name == 'nt' else 'gradlew')
    subprocess.run([gradle, 'assembleRelease', '--no-daemon', '-PpopVersion=' + version],
                   cwd=project, check=True)
    apk = os.path.join(project, 'app', 'build', 'outputs', 'apk', 'release', 'app-release.apk')
    if not os.path.isfile(apk):
        print('No signed app was made (' + apk + ')')
        return 1
    out = os.path.join(ROOT, 'release')
    os.makedirs(out, exist_ok=True)
    package = os.path.join(out, '%s-%s-android.apk' % (NAME, version))
    shutil.copy2(apk, package)
    print(package, os.path.getsize(package) // 1024, 'KB')
    return 0


def main():
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        print(__doc__)
        return 1
    version = sys.argv[1]
    if '--android' in sys.argv:
        return make_android(version)
    if not UNIX and not sys.platform.startswith('win'):
        print('The package is made on Windows, Linux or macOS.')
        return 1
    cmake = sys.argv[sys.argv.index('--cmake') + 1] if '--cmake' in sys.argv else (
        VS2026_CMAKE if os.path.exists(VS2026_CMAKE) else 'cmake')
    build = os.path.expanduser(os.environ.get('BUILD_DIR') or
                               os.path.join(ROOT, 'build', 'release-linux' if LINUX else
                                            'release-macos' if MACOS else 'release'))
    if MACOS:
        # Both kinds of Mac in each program; the C++ runtime is macOS's own
        run(cmake, '-G', 'Ninja', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
            '-DPOP1_DEV_TOOLS=OFF', '-DPOP_VERSION=' + version, '-DPOP1_GAME_FOLDER=',
            '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64', '-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0')
        run(cmake, '--build', build, '--target', 'Launcher')
    elif LINUX:
        run(cmake, '-G', 'Ninja', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
            '-DPOP1_DEV_TOOLS=OFF', '-DPOP_VERSION=' + version, '-DPOP1_GAME_FOLDER=',
            '-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc')
        run(cmake, '--build', build, '--target', 'Launcher')
    else:
        cmake, generator = visual_studio(cmake)
        run(cmake, '-G', generator, '-A', 'x64', '-S', ROOT, '-B', build,
            '-DPOP1_DEV_TOOLS=OFF', '-DPOP_VERSION=' + version, '-DPOP1_GAME_FOLDER=')
        run(cmake, '--build', build, '--config', 'Release', '--target', 'Launcher')

    name = '%s-%s-%s' % (NAME, version, 'linux-x64' if LINUX else 'macos' if MACOS else 'windows-x64')
    newline = '\n' if UNIX else '\r\n'
    staging = os.path.join(build, 'package', name)
    shutil.rmtree(staging, ignore_errors=True)
    os.makedirs(os.path.join(staging, 'licenses'))
    for folder, note in GAME_FOLDERS:
        os.makedirs(os.path.join(staging, folder))
        with open(os.path.join(staging, folder, 'Put the game here (optional).txt'), 'w', newline=newline) as f:
            f.write(note)
    binaries = os.path.join(build, 'src') if UNIX else os.path.join(build, 'src', 'Release')
    for program in PROGRAMS:
        shutil.copy2(os.path.join(binaries, program if UNIX else program + '.exe'), staging)
    shutil.copytree(os.path.join(ROOT, 'languages'), os.path.join(staging, 'Languages'))
    shutil.copy2(os.path.join(ROOT, 'README.md'), staging)
    shutil.copy2(os.path.join(ROOT, 'LICENSE'), staging)
    for source, target in LICENSES:
        shutil.copy2(os.path.join(ROOT, source), os.path.join(staging, 'licenses', target))

    out = os.path.join(ROOT, 'release')
    os.makedirs(out, exist_ok=True)
    if UNIX:
        # In a folder of its name; the programs executable, owned by nobody
        package = os.path.join(out, name + '.tar.gz')

        def owned_by_root(info):
            info.uid = info.gid = 0
            info.uname = info.gname = ''
            if info.isdir() or os.path.basename(info.name) in PROGRAMS:
                info.mode = 0o755
            else:
                info.mode = 0o644
            return info

        with tarfile.open(package, 'w:gz', compresslevel=9) as t:
            t.add(staging, arcname=name, filter=owned_by_root)
    else:
        package = os.path.join(out, name + '.zip')
        with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for folder, _, files in os.walk(staging):
                for file in files:
                    path = os.path.join(folder, file)
                    z.write(path, os.path.relpath(path, staging))
    print(package, os.path.getsize(package) // 1024, 'KB')
    return 0


if __name__ == '__main__':
    sys.exit(main())
