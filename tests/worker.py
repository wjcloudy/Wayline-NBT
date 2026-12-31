"""Use only the SDK project's disposable localhost worker, never a head unit."""
from pathlib import Path
import hashlib,os,subprocess as sp,sys,zipfile
sys.path.insert(0,os.environ.get('WAYLINE_MANAGER','deps/manager')+'/tests')
from test_files import PhoneFilesTests
t=PhoneFilesTests()
try:
    t.setUp()
    assert t.host.startswith("127.0.0.1:")
    t.install('wayline','bridge=1.5\nbridge-uses=show,files\nbridge-optional=\nbridge-files=wlmap,wltraf,wlr,wlf,wlv,wlc,wlp,wlx,wlg,wlh|1024|1536\n')
    (t.root/'trust/apps/wayline.conf').chmod(0o600)
    (t.root/'state/wayline/installed').chmod(0o600)
    assert t.command('PHONE OPEN')=='OK'
    graph=Path(os.environ.get('WAYLINE_GRAPH','build/pack/uk.wlg'))
    extra=[str(graph)] if graph.is_file() else []
    with sp.Popen([sys.argv[1],'-cp','build/bridge','-Xmx64m','dev.wayline.NbtWorker',t.host,sys.argv[2],*extra],
                  stdin=sp.PIPE,stdout=sp.PIPE,text=True) as phone:
        pin=phone.stdout.readline().strip()
        request=t.command('PHONE STATUS').split('\t')
        if not(pin.isdigit() and len(pin)==6 and request[:2]==['PHONE','pair']
                and request[3]=='Wayline Auto' and request[4]==pin):
            phone.kill()
            raise ValueError('Local fixture pairing code not confirmed')
        assert t.command('PHONE YES '+request[2])=='OK paired'
        out=phone.communicate("y",timeout=480)[0]
        assert phone.returncode==0
        print(out.strip())
    with zipfile.ZipFile(sys.argv[2]) as pack:
        heights=["uk.wlh"] if "uk.wlh" in pack.namelist() else []
        assert bool(heights)==(t.files/"files/wayline/uk.wlh").exists()
    for name in ['route0.wlr','updates.wlf','places.wlp','preview.wlr','preview.wlf','uk.wlc','gb.wlx','uk.wlv']+heights+(['uk.wlg'] if extra else []):
        origin=Path('build/pack' if name.startswith(('uk.','gb.')) else 'build/link')/name
        if name=='uk.wlg':origin=graph
        with (t.files/'files/wayline'/name).open('rb') as actual,origin.open('rb') as expected:
            assert hashlib.file_digest(actual,'sha256').digest()==hashlib.file_digest(expected,'sha256').digest()
    print('PASS real managerd-test worker on loopback stored exact Android bytes')
finally:
    t.doCleanups()
