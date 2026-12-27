"""Build the optional project-local ARMv7 JPEG decoder. No SDK writes."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = 'https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.2.0'
DIGEST = '980dd81f425082aa6d7c9e47fef27554ce7a9ffc8e2f6e863b97d263c5c50858'

def build(archive, cmake):
    if hashlib.sha256(archive.read_bytes()).hexdigest() != DIGEST:
        raise SystemExit('Use the unmodified tag archive from ' + SOURCE)
    sdk = Path(os.getenv('VITASDK', ROOT.parent/'.tools/vitasdk')).resolve()
    tc = sdk/'share/vita.toolchain.cmake'
    if not tc.is_file():
        raise SystemExit('Set VITASDK to the VitaSDK root.')
    env = dict(os.environ, VITASDK=str(sdk), PATH=str(sdk/'bin') + os.pathsep + os.environ['PATH'])
    dest = ROOT/'build/deps/jpeg-neon'
    dest.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=dest) as wd:
        src = Path(wd)/'libjpeg-turbo-3.2.0'
        out = Path(wd)/'obj'
        with tarfile.open(archive, 'r:gz') as tar:
            for f in tar:
                if not (f.isdir() or f.isfile()) or not (Path(wd)/f.name).resolve().is_relative_to(src):
                    raise ValueError('Unexpected archive member ' + f.name)
            tar.extractall(wd, filter='data')
        flags = ('-O3 -DNDEBUG -ffunction-sections -fdata-sections -march=armv7-a '
                 '-mtune=cortex-a9 -mfpu=neon -mfloat-abi=hard')
        subprocess.run([cmake, '-S', src, '-B', out, '-G', 'Ninja',
                        '-DCMAKE_TOOLCHAIN_FILE='+tc.as_posix(), '-DCMAKE_BUILD_TYPE=Release',
                        '-DCMAKE_C_FLAGS_RELEASE='+flags, '-DENABLE_SHARED=OFF',
                        '-DENABLE_STATIC=ON', '-DWITH_TURBOJPEG=OFF', '-DWITH_TOOLS=OFF',
                        '-DWITH_TESTS=OFF', '-DWITH_JAVA=OFF', '-DWITH_SIMD=ON',
                        '-DREQUIRE_SIMD=ON', '-DWITH_CRT_DLL=OFF'], env=env, check=True)
        subprocess.run([cmake, '--build', out, '--target', 'jpeg-static', '--parallel', '3'],
                       env=env, check=True)
        lib = out/'libjpeg.a'
        syms = subprocess.check_output([sdk/'bin/arm-vita-eabi-nm.exe', lib], text=True)
        for name in ('jsimd_idct_ifast_neon', 'jsimd_set_idct_4x4'):
            if ' T '+name+'\n' not in syms:
                raise SystemExit('Missing decoder function ' + name)
        lib.replace(dest/'libjpeg.a')
    print('Installed project-local JPEG library at', dest)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path, help='Local archive from ' + SOURCE)
    parser.add_argument('--cmake', default=shutil.which('cmake') or 'cmake')
    args = parser.parse_args()
    build(args.archive.resolve(), args.cmake)
