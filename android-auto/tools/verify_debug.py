"""Verify an Android debug pair. Sign only an unsigned local debug AAB on request."""
import argparse
import os
from pathlib import Path
import re
from subprocess import run, PIPE, STDOUT
from tempfile import TemporaryDirectory
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1] / 'app/build/outputs'
APK = ROOT / 'apk/debug/app-debug.apk'
AAB = ROOT / 'bundle/debug/app-debug.aab'
ENGLISH = ('-J-Duser.language=en', '-J-Duser.country=US')


def checked(*args, env=None):
    result = run(args, stdout=PIPE, stderr=STDOUT, text=True, errors='replace', env=env)
    if result.returncode:
        raise SystemExit(result.stdout)
    return result.stdout


def verify_bundle(path, expected):
    result = checked('jarsigner', *ENGLISH, '-verify', path)
    if 'jar verified.' not in result or 'unsigned entries' in result:
        raise SystemExit(result)
    cert = checked('keytool', *ENGLISH, '-printcert', '-jarfile', path)
    sha = re.search(r'SHA256:\s*([A-F0-9:]{95})', cert)
    if not sha or sha[1].lower().replace(':', '') != expected:
        raise SystemExit('Bundle certificate differs from the debug APK')
    with ZipFile(path) as z:
        if z.testzip() or 'base/manifest/AndroidManifest.xml' not in z.namelist():
            raise SystemExit('Incomplete app bundle')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--apksigner', default='apksigner.bat' if os.name == 'nt' else 'apksigner')
    parser.add_argument('--sign-bundle', action='store_true',
                        help='Use the standard Android debug keystore for an unsigned debug bundle')
    args = parser.parse_args()
    signer = checked(args.apksigner, 'verify', '--print-certs', APK)
    fingerprints = re.findall(r'certificate SHA-256 digest:\s*([a-fA-F0-9]{64})', signer)
    if len(fingerprints) != 1:
        raise SystemExit('Expected one debug APK signer')
    expected = fingerprints[0].lower()
    with ZipFile(AAB) as z:
        signed = any(name.upper().endswith(('.RSA', '.SF', '.EC', '.DSA')) and
                     name.upper().startswith('META-INF/') for name in z.namelist())
    if not signed and args.sign_bundle:
        home = Path(os.environ.get('ANDROID_USER_HOME', str(Path.home() / '.android')))
        keystore = home / 'debug.keystore'
        if not keystore.is_file():
            raise SystemExit('Set ANDROID_USER_HOME to the Gradle debug keystore directory')
        # The SDK default for the disposable debug key. Never use release keys.
        with TemporaryDirectory(dir=AAB.parent) as d:
            candidate = Path(d) / 'test.aab'
            checked('jarsigner', *ENGLISH, '-keystore', keystore, '-storepass:env', 'ANDROID_DEBUG_DEFAULT',
                    '-signedjar', candidate, AAB, 'androiddebugkey',
                    env=dict(os.environ, ANDROID_DEBUG_DEFAULT='android'))
            verify_bundle(candidate, expected)
            candidate.replace(AAB)
    verify_bundle(AAB, expected)
    print('PASS debug APK and AAB verified with matching SHA-256 certificate', expected)


if __name__ == '__main__':
    main()
