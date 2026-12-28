"""Create separate, checked developer-install and desktop/source kits."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import subprocess

version = next(line.split()[-1] for line in Path('Makefile').read_text().splitlines()
               if line.startswith('VER := '))
package = Path(f'release/wayline-{version}.nbt')
key = Path('release/wayline-public.pem')
instructions = Path('release/INSTALL.txt')
notes = instructions.read_text()
der = subprocess.check_output(['openssl','pkey','-pubin','-in',str(key),'-outform','DER'])
for data in (package.read_bytes(), der):
    if hashlib.sha256(data).hexdigest() not in notes:
        raise ValueError('Refresh INSTALL.txt for this package and key')
subprocess.run(['make','verify'],check=True,stdout=subprocess.DEVNULL)
tool = Path.home()/'.cache/wayline/nbt-toolchain-1.6.0/share/licenses'
licences = [(p,'licences/toolchain/'+p.relative_to(tool).as_posix())
            for p in sorted(tool.rglob('*')) if p.is_file()]
if not licences:
    raise RuntimeError('Missing toolchain licences')
assets = [Path('assets')/s for s in ('Lato.txt','MPL-2.0.txt','NBTFoundry-NOTICE.txt')]

def bundle(name, entries, root=''):
    with ZipFile(name,'w',compression=ZIP_DEFLATED) as z:
        for p, arc in entries:
            if p.is_symlink() or (p.suffix=='.pem' and p!=key) or b'PRIVATE KEY' + b'-----' in p.read_bytes():
                raise ValueError(p)
            z.write(p,root+arc)
    with ZipFile(name) as z:
        assert z.testzip() is None
        assert len(set(z.namelist())) == len(entries)
        for p, arc in entries:
            assert z.read(root+arc)==p.read_bytes()
        print(name, len(entries), 'files verified')

bundle(f'Wayline-EVO-{version}.zip',[(p,p.name) for p in (instructions,package,key)]
       +[(p,'licences/'+p.name) for p in assets]+licences
       +[(Path('build/m40.wlmap'),'optional/m40.wlmap'),
         (Path('tools/traffic.html'),'optional/traffic.html')])
screens=[Path('previews')/s for s in ('index.html','vehicle.png','overview.png',
         'journey.png','battery.png','charging.png','plan.png','options.png')]
bundle(f'Wayline-{version}-Screens.zip',[(p,p.name) for p in screens])
files=[Path(s) for s in ('Makefile','README.md','Launch Wayline.cmd','run.sh','previews/index.html',
       'build/wayline','build/resources/wayline.bin','release/results.txt','build/m40.wlmap','build/icon.png',
       'release/package.args','assets/example.js','assets/i3.png','assets/base.png',
       'assets/studio.png','assets/road.png','assets/symbols.png')]+assets+[key,instructions]
for pat in ('src/*.cpp','src/*.hpp','previews/*.png','tests/*.py','tests/*.cpp',
            'tests/*.java','tests/*.cjs','tools/*.html','tools/*.py','tools/*.sh','tools/*.cjs'):
    files.extend(sorted(Path('.').glob(pat)))
bundle(f'Wayline-{version}-Desktop-Source.zip',[(p,p.as_posix()) for p in files]+licences,'Wayline-i3/')
